import 'dart:async';

import 'package:flutter/gestures.dart';

import 'package:material_ui/material_ui.dart';
import 'package:litearc_binding/litearc_binding.dart';

import '../controllers/browser_controller.dart';
import '../l10n/app_localizations.dart';
import '../platform/desktop_adapter.dart';
import '../widgets/archive_list.dart';
import '../widgets/folder_tree.dart';
import '../widgets/operation_panel.dart';
import '../widgets/create_archive_dialog.dart';
import '../controllers/settings_controller.dart';
import '../controllers/desktop_controller.dart';
import '../controllers/entry_open_controller.dart';
import '../controllers/local_file_open_controller.dart';
import '../platform/settings_store.dart';
import '../widgets/desktop_transfer.dart';
import '../widgets/browser_toolbar.dart';
import '../widgets/browser_menu.dart';
import '../widgets/browser_navigation.dart';
import '../widgets/browser_status_bar.dart';
import '../widgets/browser_home.dart';
import '../widgets/browser_notices.dart';
import '../widgets/browser_dialogs.dart';
import '../widgets/browser_shortcuts.dart';
import '../widgets/rename_entry_dialog.dart';

import 'package:path/path.dart' as path;

class BrowserPageView extends StatefulWidget {
  const BrowserPageView({
    super.key,
    required this.controller,
    required this.platform,
    required this.onLocale,
    required this.onTheme,
    this.settings,
  });
  final BrowserController controller;
  final DesktopAdapter platform;
  final ValueChanged<Locale?> onLocale;
  final ValueChanged<ThemeMode> onTheme;
  final SettingsController? settings;
  @override
  State<BrowserPageView> createState() => _BrowserPageViewState();
}

class _BrowserPageViewState extends State<BrowserPageView> {
  ExportController? export;
  late final EntryOpenController entryOpen;
  late final LocalFileOpenController localOpen;
  bool dropping = false;
  bool showFolders = true;

  void openSelected() {
    final selection = widget.controller.selection;
    if (selection.count == 1) {
      unawaited(openRow(selection.ranges.single.$1));
    }
  }

  Future<void> openRow(int index) async {
    final c = widget.controller;
    final row = c.rowAt(index);
    if (row == null || c.busy) return;
    if (!c.isLocal) {
      await entryOpen.open(index);
    } else if (row.folder) {
      await c.openDirectory(row.path);
    } else if (row.type == 1) {
      await localOpen.openPath(row.path);
    } else {
      c.operations.reportFailure(
        const BrowserFailure(8, 5, 'Only regular local files can be opened'),
      );
    }
  }

  Future<void> chooseFolder() async {
    try {
      final directory = await widget.platform.chooseDirectory();
      if (mounted && directory != null) {
        await widget.controller.openDirectory(directory);
      }
    } catch (error) {
      if (mounted) widget.controller.operations.reportFailure(error);
    }
  }

  @override
  void initState() {
    super.initState();
    localOpen = LocalFileOpenController(widget.controller, widget.platform);
    entryOpen = EntryOpenController(
      widget.controller,
      widget.platform,
      path.join(
        widget.settings?.store.directory ?? SettingsStore.system().directory,
        'exports',
      ),
    );
    if (widget.settings case final settings?) {
      export = ExportController(
        widget.controller,
        path.join(settings.store.directory, 'exports'),
      );
    }
  }

  String? windowTitle;
  @override
  void didChangeDependencies() {
    super.didChangeDependencies();
    final title = AppLocalizations.of(context)!.appTitle;
    if (windowTitle != title) {
      windowTitle = title;
      unawaited(widget.platform.setTitle(title));
    }
  }

  final search = TextEditingController();
  final searchFocus = FocusNode();
  Future<void> extract(bool all) async {
    final c = widget.controller;
    final generation = c.generation;
    try {
      final destination = await widget.platform.chooseDirectory();
      if (!mounted || destination == null) return;
      if (generation != c.generation) {
        throw const BrowserFailure(
          9,
          5,
          'Archive view changed while choosing destination',
        );
      }
      final selected = await showExtractionOptions(
        context,
        all: all,
        destination: destination,
      );
      if (!mounted || selected == null) return;
      if (generation != c.generation) {
        throw const BrowserFailure(
          9,
          5,
          'Archive view changed while choosing options',
        );
      }
      await c.extract(destination, all: all, overwrite: selected);
    } catch (e) {
      if (mounted) c.operations.reportFailure(e);
    }
  }

  Future<void> create([List<String> inputs = const []]) async {
    final c = widget.controller;
    try {
      final capabilities = (await c.transport.request('capabilities'))
          .capabilities;
      if (!mounted) return;
      if (capabilities.isEmpty) {
        throw const BrowserFailure(8, 5, 'No native creation capabilities');
      }
      final options = await showDialog<Map<String, Object?>>(
        context: context,
        builder: (context) => CreateArchiveDialog(
          capabilities: capabilities,
          platform: widget.platform,
          initialPaths: inputs,
        ),
      );
      if (mounted && options != null) {
        await c.operations.run('compress', options);
      }
    } catch (e) {
      if (mounted) c.operations.reportFailure(e);
    }
  }

  Future<void> delete() async {
    final c = widget.controller;
    if (!c.canDeleteSelected) return;
    final generation = c.generation;
    final selection = c.selectionHandle;
    final l = AppLocalizations.of(context)!;
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.deleteEntries),
        content: Text(l.deleteConfirmation(c.selection.count)),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context, false),
            child: Text(l.cancel),
          ),
          FilledButton(
            onPressed: () => Navigator.pop(context, true),
            child: Text(l.deleteEntries),
          ),
        ],
      ),
    );
    if (!mounted || confirmed != true) return;
    if (generation != c.generation || selection != c.selectionHandle) {
      c.operations.reportFailure(
        const BrowserFailure(9, 5, 'Selection changed before deletion'),
      );
      return;
    }
    await c.deleteSelected();
  }

  Future<void> rename() async {
    final c = widget.controller;
    if (!c.canRenameSelected) return;
    final generation = c.generation;
    final selection = c.selectionHandle;
    final row = c.selectedRow!;
    final name = await showDialog<String>(
      context: context,
      builder: (context) =>
          RenameEntryDialog(name: row.name, folder: row.folder),
    );
    if (!mounted || name == null) return;
    if (generation != c.generation || selection != c.selectionHandle) {
      c.operations.reportFailure(
        const BrowserFailure(9, 5, 'Selection changed before renaming'),
        operation: 'rename',
      );
      return;
    }
    await c.renameSelected(name);
  }

  Future<void> drop(List<String> paths) async {
    if (paths.isEmpty || dropping || widget.controller.operations.busy) return;
    setState(() => dropping = true);
    try {
      if (paths.length == 1) {
        final result = await widget.controller.transport.request('probe', {
          'path': paths.single,
        });
        if (!mounted) return;
        if (result.classification == 'archive') {
          await widget.controller.open(paths.single);
          return;
        }
      }
      if (mounted) await create(paths);
    } finally {
      if (mounted) setState(() => dropping = false);
    }
  }

  Future<void> retainedExports() async {
    final e = export;
    if (e != null) {
      await showRetainedExports(
        context,
        e,
        widget.controller,
        onReleased: entryOpen.forgetReleased,
      );
    }
  }

  Future<void> open() async {
    try {
      final path = await widget.platform.chooseArchive();
      if (mounted && path != null) await widget.controller.open(path);
    } catch (e) {
      if (mounted) {
        final l = AppLocalizations.of(context)!;
        ScaffoldMessenger.of(context)
            .showSnackBar(SnackBar(content: Text('${l.errorTitle}: $e')));
      }
    }
  }

  @override
  void dispose() {
    search.dispose();
    searchFocus.dispose();
    export?.dispose();
    entryOpen.dispose();
    localOpen.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final c = widget.controller;
    return BrowserShortcuts(
      controller: c,
      searchFocus: searchFocus,
      open: open,
      create: create,
      extract: extract,
      delete: delete,
      rename: rename,
      child: Listener(
        onPointerDown: (event) {
          if (ModalRoute.of(context)?.isCurrent != true) return;
          if (event.buttons & kBackMouseButton != 0) {
            unawaited(c.back());
          } else if (event.buttons & kForwardMouseButton != 0) {
            unawaited(c.forward());
          }
        },
        child: Focus(
          autofocus: true,
          child: AnimatedBuilder(
            animation: Listenable.merge([
              c,
              c.operations,
              ?widget.settings,
              ?export,
              entryOpen,
              localOpen,
            ]),
            builder: (context, _) {
              if (search.text != c.search) {
                search.value = TextEditingValue(
                  text: c.search,
                  selection: TextSelection.collapsed(offset: c.search.length),
                );
              }
              final colors = Theme.of(context).colorScheme;
              final content = Scaffold(
                body: SafeArea(
                  child: Column(
                    children: [
                      BrowserMenu(
                        delete: delete,
                        rename: rename,
                        controller: c,
                        hasExports: export != null,
                        settings: widget.settings,
                        browseLocal: () => c.openDirectory(''),
                        chooseFolder: chooseFolder,
                        showFolders: showFolders,
                        toggleFolders: () =>
                            setState(() => showFolders = !showFolders),
                        create: create,
                        extract: extract,
                        openSelected: openSelected,
                        find: searchFocus.requestFocus,
                        open: open,
                        retainedExports: retainedExports,
                        onLocale: widget.onLocale,
                        onTheme: widget.onTheme,
                      ),
                      BrowserOperationBar(
                        delete: delete,
                        controller: c,
                        export: export,
                        browseLocal: () => c.openDirectory(''),
                        open: open,
                        openSelected: openSelected,
                        find: searchFocus.requestFocus,
                        create: create,
                        extract: extract,
                      ),
                      BrowserNavigation(
                        controller: c,
                        search: search,
                        searchFocus: searchFocus,
                        onLocation: localOpen.openPath,
                      ),
                      if (c.error case final failure?)
                        BrowserErrorBanner(failure: failure),
                      if (c.busy) const LinearProgressIndicator(minHeight: 2),
                      if (widget.settings?.error case final error?)
                        BrowserSettingsBanner(error: error),
                      Expanded(
                        child: c.isHome
                            ? BrowserHome(
                                controller: c,
                                preferences: widget.settings,
                                open: open,
                                browseLocal: () => c.openDirectory(''),
                              )
                            : Row(
                                children: [
                                  if (showFolders && !c.isLocal)
                                    SizedBox(
                                      width:
                                          MediaQuery.sizeOf(context).width < 900
                                          ? 176
                                          : 208,
                                      child: FolderTree(c),
                                    ),
                                  if (showFolders && !c.isLocal)
                                    VerticalDivider(
                                      width: 1,
                                      color: colors.outlineVariant,
                                    ),
                                  Expanded(
                                    child: ArchiveList(c, onOpen: openRow),
                                  ),
                                ],
                              ),
                      ),
                      ConstrainedBox(
                        constraints: BoxConstraints(
                          maxHeight: MediaQuery.sizeOf(context).height * 0.45,
                        ),
                        child: SingleChildScrollView(
                          child: OperationPanel(
                            c.operations,
                            manageExports: export == null
                                ? null
                                : retainedExports,
                          ),
                        ),
                      ),
                      BrowserStatusBar(
                        controller: c,
                        retainedExports: export == null
                            ? null
                            : retainedExports,
                      ),
                    ],
                  ),
                ),
              );
              return widget.platform is DesktopEvents
                  ? SystemFileDrop(
                      enabled:
                          !dropping &&
                          !c.operations.busy &&
                          !c.operations.waitingForPassword,
                      onFiles: drop,
                      onError: c.operations.reportFailure,
                      child: content,
                    )
                  : content;
            },
          ),
        ),
      ),
    );
  }
}

import 'package:material_ui/material_ui.dart';

import '../controllers/browser_controller.dart';
import '../controllers/settings_controller.dart';
import '../l10n/app_localizations.dart';
import 'build_details.dart';
import 'desktop_command_strip.dart';
import 'task_center.dart';

class BrowserMenu extends StatelessWidget {
  const BrowserMenu({
    super.key,
    required this.controller,
    required this.settings,
    required this.hasExports,
    required this.open,
    required this.browseLocal,
    required this.chooseFolder,
    required this.create,
    required this.extract,
    required this.openSelected,
    required this.find,
    required this.delete,
    required this.rename,
    required this.retainedExports,
    required this.onLocale,
    required this.onTheme,
    required this.showFolders,
    required this.toggleFolders,
  });
  final BrowserController controller;
  final SettingsController? settings;
  final bool hasExports, showFolders;
  final VoidCallback browseLocal, chooseFolder;
  final VoidCallback open,
      create,
      openSelected,
      find,
      retainedExports,
      toggleFolders;
  final ValueChanged<bool> extract;
  final VoidCallback delete;
  final VoidCallback rename;
  final ValueChanged<Locale?> onLocale;
  final ValueChanged<ThemeMode> onTheme;

  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final c = controller;
    final colors = Theme.of(context).colorScheme;
    final available = !c.operations.busy && !c.operations.waitingForPassword;
    final archiveReady = c.archive != 0 && !c.busy && available;
    Widget item(String text, VoidCallback? action, {IconData? icon}) =>
        MenuItemButton(
          onPressed: action,
          leadingIcon: icon == null ? null : Icon(icon, size: 18),
          child: Text(text),
        );
    Widget planned(String text) => MenuItemButton(
      trailingIcon: Text(
        l.notImplemented,
        style: Theme.of(context).textTheme.labelSmall,
      ),
      child: Text(text),
    );
    return DecoratedBox(
      decoration: BoxDecoration(
        color: colors.surfaceContainerLow,
        border: Border(bottom: BorderSide(color: colors.outlineVariant)),
      ),
      child: Row(
        children: [
          Expanded(
            child: DesktopCommandStrip(
              child: MenuBar(
                style: const MenuStyle(
                  elevation: WidgetStatePropertyAll(0),
                  backgroundColor: WidgetStatePropertyAll(Colors.transparent),
                  padding: WidgetStatePropertyAll(
                    EdgeInsets.symmetric(horizontal: 4),
                  ),
                ),
                children: [
                  SubmenuButton(
                    menuChildren: [
                      item(
                        l.thisPC,
                        browseLocal,
                        icon: Icons.computer_outlined,
                      ),
                      item(
                        l.openFolder,
                        chooseFolder,
                        icon: Icons.folder_open_outlined,
                      ),
                      item(
                        l.openArchive,
                        open,
                        icon: Icons.folder_open_outlined,
                      ),
                      item(
                        l.createArchive,
                        available ? create : null,
                        icon: Icons.archive_outlined,
                      ),
                      item(l.closeArchive, c.isHome ? null : c.closeArchive),
                      const Divider(),
                      SubmenuButton(
                        menuChildren: [
                          if (settings == null ||
                              settings!.value.recent.isEmpty)
                            item(l.noRecentArchives, null),
                          for (final recent
                              in settings?.value.recent ?? <String>[])
                            item(recent, () => c.open(recent)),
                        ],
                        child: Text(l.recentArchives),
                      ),
                    ],
                    child: Text(l.menuFile),
                  ),
                  SubmenuButton(
                    menuChildren: [
                      item(
                        l.extractAll,
                        archiveReady ? () => extract(true) : null,
                      ),
                      item(
                        l.extractSelected,
                        archiveReady && c.canExtractSelected
                            ? () => extract(false)
                            : null,
                      ),
                      item(
                        l.viewFile,
                        available &&
                                !c.busy &&
                                (c.isLocal || c.canExtractSelected) &&
                                c.selection.count == 1
                            ? openSelected
                            : null,
                      ),
                      const Divider(),
                      item(
                        l.selectAll,
                        c.isHome || c.busy ? null : c.selectAll,
                      ),
                      item(l.findFiles, c.isHome ? null : find),
                      const Divider(),
                      item(l.testArchive, archiveReady ? c.testArchive : null),
                      item(
                        l.deleteEntries,
                        c.canDeleteSelected ? delete : null,
                      ),
                      item(
                        l.renameEntry,
                        c.canRenameSelected ? rename : null,
                        icon: Icons.drive_file_rename_outline,
                      ),
                    ],
                    child: Text(l.menuCommands),
                  ),
                  SubmenuButton(
                    menuChildren: [
                      item(
                        l.taskCenter,
                        () => showTaskCenter(context, c),
                        icon: Icons.list_alt,
                      ),
                      item(
                        l.exportFiles,
                        hasExports ? retainedExports : null,
                        icon: Icons.folder_copy_outlined,
                      ),
                      const Divider(),
                      planned(l.wizard),
                      planned(l.repairArchive),
                      planned(l.convertArchive),
                    ],
                    child: Text(l.menuTools),
                  ),
                  SubmenuButton(
                    menuChildren: [
                      planned(l.addFavorite),
                      planned(l.organizeFavorites),
                    ],
                    child: Text(l.menuFavorites),
                  ),
                  SubmenuButton(
                    menuChildren: [
                      SubmenuButton(
                        leadingIcon: const Icon(Icons.language, size: 18),
                        menuChildren: [
                          item(l.system, () => onLocale(null)),
                          item(
                            '简体中文',
                            () => onLocale(const Locale('zh', 'CN')),
                          ),
                          item('English', () => onLocale(const Locale('en'))),
                        ],
                        child: Text(l.language),
                      ),
                      SubmenuButton(
                        leadingIcon: const Icon(
                          Icons.palette_outlined,
                          size: 18,
                        ),
                        menuChildren: [
                          item(l.system, () => onTheme(ThemeMode.system)),
                          item(l.light, () => onTheme(ThemeMode.light)),
                          item(l.dark, () => onTheme(ThemeMode.dark)),
                        ],
                        child: Text(l.theme),
                      ),
                      const Divider(),
                      item(
                        l.folders,
                        toggleFolders,
                        icon: showFolders
                            ? Icons.check
                            : Icons.account_tree_outlined,
                      ),
                      planned(l.fileAssociations),
                    ],
                    child: Text(l.settings),
                  ),
                  SubmenuButton(
                    menuChildren: [
                      planned(l.helpContents),
                      item(
                        l.components,
                        () => showBuildDetails(context),
                        icon: Icons.info_outline,
                      ),
                    ],
                    child: Text(l.menuHelp),
                  ),
                ],
              ),
            ),
          ),
          Padding(
            padding: const EdgeInsets.symmetric(horizontal: 12),
            child: Text(
              l.appTitle,
              style: TextStyle(fontSize: 12, color: colors.onSurfaceVariant),
            ),
          ),
        ],
      ),
    );
  }
}

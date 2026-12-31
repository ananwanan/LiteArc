import 'package:material_ui/material_ui.dart';

import '../controllers/browser_controller.dart';
import '../l10n/app_localizations.dart';
import '../controllers/desktop_controller.dart';
import 'app_icon.dart';
import 'build_details.dart';
import 'task_center.dart';
import 'desktop_transfer.dart';

class BrowserHeader extends StatelessWidget {
  const BrowserHeader({
    super.key,
    required this.controller,
    required this.hasExports,
    required this.open,
    required this.retainedExports,
    required this.onLocale,
    required this.onTheme,
  });
  final BrowserController controller;
  final bool hasExports;
  final VoidCallback open;
  final VoidCallback retainedExports;
  final ValueChanged<Locale?> onLocale;
  final ValueChanged<ThemeMode> onTheme;
  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final c = controller;
    final colors = Theme.of(context).colorScheme;
    return Container(
      height: 64,
      padding: const EdgeInsets.symmetric(horizontal: 18),
      color: colors.surfaceContainerLow,
      child: Row(
        children: [
          Image.asset(
            'assets/branding/ananarchiver.png',
            width: 34,
            height: 34,
          ),
          const SizedBox(width: 10),
          Text(l.appTitle, style: Theme.of(context).textTheme.titleLarge),
          const SizedBox(width: 28),
          FilledButton.tonalIcon(
            onPressed: open,
            icon: const AppIcon('open'),
            label: Text(l.openArchive),
          ),
          if (!c.isHome)
            IconButton(
              tooltip: l.closeArchive,
              onPressed: c.closeArchive,
              icon: const AppIcon('close'),
            ),
          const Spacer(),
          IconButton(
            tooltip: l.taskCenter,
            onPressed: () => showTaskCenter(context, c),
            icon: const Icon(Icons.list_alt, size: 21),
          ),
          if (hasExports)
            IconButton(
              tooltip: l.exportFiles,
              onPressed: retainedExports,
              icon: const Icon(Icons.folder_copy_outlined, size: 21),
            ),
          IconButton(
            tooltip: l.components,
            onPressed: () => showBuildDetails(context),
            icon: const Icon(Icons.info_outline, size: 21),
          ),
          PopupMenuButton<Locale>(
            tooltip: l.language,
            onSelected: (v) => onLocale(v.languageCode == 'system' ? null : v),
            icon: const Icon(Icons.language, size: 21),
            itemBuilder: (_) => [
              PopupMenuItem(
                value: const Locale('system'),
                child: Text(l.system),
              ),
              const PopupMenuItem(
                value: Locale('zh', 'CN'),
                child: Text('简体中文'),
              ),
              const PopupMenuItem(value: Locale('en'), child: Text('English')),
            ],
          ),
          PopupMenuButton<ThemeMode>(
            tooltip: l.theme,
            onSelected: onTheme,
            icon: const Icon(Icons.brightness_6_outlined, size: 21),
            itemBuilder: (_) => [
              PopupMenuItem(value: ThemeMode.system, child: Text(l.system)),
              PopupMenuItem(value: ThemeMode.light, child: Text(l.light)),
              PopupMenuItem(value: ThemeMode.dark, child: Text(l.dark)),
            ],
          ),
        ],
      ),
    );
  }
}

class BrowserOperationBar extends StatelessWidget {
  const BrowserOperationBar({
    super.key,
    required this.controller,
    required this.export,
    required this.create,
    required this.extract,
  });
  final BrowserController controller;
  final ExportController? export;
  final VoidCallback create;
  final ValueChanged<bool> extract;
  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final c = controller;
    return Padding(
      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 4),
      child: Wrap(
        spacing: 8,
        children: [
          if (export case final e?) ...[
            TextButton.icon(
              onPressed:
                  c.canExtractSelected && !c.operations.busy && !e.preparing
                  ? e.prepare
                  : null,
              icon: const Icon(Icons.drive_folder_upload_outlined, size: 20),
              label: Text(l.prepareDrag),
            ),
            if (e.paths.isNotEmpty) ExportDragHandle(e),
          ],
          TextButton.icon(
            onPressed: c.operations.busy || c.operations.waitingForPassword
                ? null
                : create,
            icon: const Icon(Icons.archive_outlined, size: 20),
            label: Text(l.createArchive),
          ),
          TextButton.icon(
            onPressed:
                c.archive == 0 ||
                    c.busy ||
                    c.operations.busy ||
                    c.operations.waitingForPassword
                ? null
                : () => extract(true),
            icon: const Icon(Icons.unarchive_outlined, size: 20),
            label: Text(l.extractAll),
          ),
          TextButton(
            onPressed:
                !c.canExtractSelected ||
                    c.operations.busy ||
                    c.operations.waitingForPassword
                ? null
                : () => extract(false),
            child: Text(l.extractSelected),
          ),
        ],
      ),
    );
  }
}

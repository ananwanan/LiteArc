import 'package:material_ui/material_ui.dart';

import '../controllers/browser_controller.dart';
import '../controllers/desktop_controller.dart';
import '../l10n/app_localizations.dart';
import 'archive_information.dart';
import 'desktop_command_strip.dart';
import 'desktop_transfer.dart';

/// Familiar desktop commands, with independent LiteArc artwork and styling.
class BrowserOperationBar extends StatelessWidget {
  const BrowserOperationBar({
    super.key,
    required this.controller,
    required this.export,
    required this.open,
    required this.browseLocal,
    required this.create,
    required this.extract,
    required this.openSelected,
    required this.find,
    required this.delete,
  });
  final BrowserController controller;
  final ExportController? export;
  final VoidCallback open, create, openSelected, find, browseLocal;
  final ValueChanged<bool> extract;
  final VoidCallback delete;

  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final c = controller;
    final available = !c.operations.busy && !c.operations.waitingForPassword;
    final archiveReady = available && c.archive != 0 && !c.busy;
    final colors = Theme.of(context).colorScheme;
    Widget command(
      String label,
      IconData icon,
      Color color,
      VoidCallback? action, {
      String? tooltip,
    }) => _ToolbarCommand(
      label: label,
      icon: icon,
      color: color,
      onPressed: action,
      tooltip: tooltip ?? label,
    );
    Widget divider() => Container(
      width: 1,
      height: 46,
      margin: const EdgeInsets.symmetric(horizontal: 7),
      color: colors.outlineVariant,
    );
    return DecoratedBox(
      decoration: BoxDecoration(
        color: colors.surfaceContainerLow,
        border: Border(bottom: BorderSide(color: colors.outlineVariant)),
      ),
      child: SizedBox(
        width: double.infinity,
        child: DesktopCommandStrip(
          padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 5),
          child: Row(
            children: [
              command(
                l.thisPC,
                Icons.computer_outlined,
                const Color(0xff5b9bd5),
                browseLocal,
              ),
              command(
                l.openArchive,
                Icons.folder_open_outlined,
                const Color(0xffce9638),
                open,
              ),
              command(
                l.createArchive,
                Icons.archive_outlined,
                const Color(0xff5b9bd5),
                available ? create : null,
              ),
              command(
                l.extractAll,
                Icons.drive_folder_upload_outlined,
                const Color(0xff57a795),
                archiveReady ? () => extract(true) : null,
              ),
              divider(),
              command(
                l.testArchive,
                Icons.fact_check_outlined,
                const Color(0xff72a477),
                archiveReady ? c.testArchive : null,
              ),
              command(
                l.viewFile,
                Icons.description_outlined,
                const Color(0xff7f9ab7),
                available &&
                        !c.busy &&
                        c.selection.count == 1 &&
                        (c.isLocal || c.canExtractSelected)
                    ? openSelected
                    : null,
              ),
              command(
                l.deleteEntries,
                Icons.delete_outline,
                const Color(0xffbf7774),
                c.canDeleteSelected ? delete : null,
                tooltip: c.canDeleteSelected
                    ? l.deleteEntries
                    : l.deleteUnavailable,
              ),
              divider(),
              command(
                l.findFiles,
                Icons.search,
                const Color(0xff5b9bd5),
                c.isHome ? null : find,
              ),
              command(
                l.wizard,
                Icons.auto_fix_high_outlined,
                const Color(0xffa58ac3),
                null,
                tooltip: '${l.wizard} · ${l.notImplemented}',
              ),
              command(
                l.information,
                Icons.info_outline,
                const Color(0xff5b9bd5),
                archiveReady ? () => showArchiveInformation(context, c) : null,
              ),
              command(
                l.repairArchive,
                Icons.build_outlined,
                const Color(0xff6da78b),
                null,
                tooltip: '${l.repairArchive} · ${l.notImplemented}',
              ),
              if (export case final e?) ...[
                divider(),
                command(
                  l.dragOut,
                  Icons.ios_share_outlined,
                  const Color(0xff5b9bd5),
                  c.canExtractSelected && available && !e.preparing
                      ? e.prepare
                      : null,
                  tooltip: l.prepareDrag,
                ),
                if (e.paths.isNotEmpty) ExportDragHandle(e),
              ],
            ],
          ),
        ),
      ),
    );
  }
}

class _ToolbarCommand extends StatelessWidget {
  const _ToolbarCommand({
    required this.label,
    required this.icon,
    required this.color,
    required this.onPressed,
    required this.tooltip,
  });
  final String label, tooltip;
  final IconData icon;
  final Color color;
  final VoidCallback? onPressed;

  @override
  Widget build(BuildContext context) => Tooltip(
    message: tooltip,
    child: TextButton(
      onPressed: onPressed,
      style: TextButton.styleFrom(
        foregroundColor: Theme.of(context).colorScheme.onSurface,
        padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 6),
        minimumSize: const Size(64, 64),
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(4)),
      ),
      child: Column(
        mainAxisSize: MainAxisSize.min,
        children: [
          Icon(
            icon,
            size: 30,
            color: onPressed == null
                ? Theme.of(context).colorScheme.onSurface
                      .withValues(alpha: 0.28)
                : color,
          ),
          const SizedBox(height: 5),
          Text(label, style: const TextStyle(fontSize: 12)),
        ],
      ),
    ),
  );
}

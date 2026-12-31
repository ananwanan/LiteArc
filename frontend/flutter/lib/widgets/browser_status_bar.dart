import 'package:material_ui/material_ui.dart';

import '../controllers/browser_controller.dart';
import '../l10n/app_localizations.dart';
import 'task_center.dart';

class BrowserStatusBar extends StatelessWidget {
  const BrowserStatusBar({
    super.key,
    required this.controller,
    this.retainedExports,
  });
  final BrowserController controller;
  final VoidCallback? retainedExports;
  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final c = controller;
    final colors = Theme.of(context).colorScheme;
    return Container(
      constraints: const BoxConstraints(minHeight: 30),
      padding: const EdgeInsets.symmetric(horizontal: 8),
      decoration: BoxDecoration(
        color: colors.surfaceContainerLow,
        border: Border(top: BorderSide(color: colors.outlineVariant)),
      ),
      child: Row(
        children: [
          Icon(
            c.busy ? Icons.hourglass_top : Icons.check_circle_outline,
            size: 14,
            color: colors.onSurfaceVariant,
          ),
          const SizedBox(width: 6),
          Expanded(
            child: Text(
              c.isHome ? l.ready : l.status(c.total, c.selection.count),
              maxLines: 1,
              overflow: TextOverflow.ellipsis,
              style: const TextStyle(fontSize: 12),
            ),
          ),
          if ((c.busy ? c.progress : null) case final p?)
            Flexible(
              child: Text(
                l.task(
                  l.operation(
                    p.operation == 'select' ? 'selection' : p.operation,
                  ),
                  l.taskState('s${p.state}'),
                  p.entries,
                  p.elapsedMs,
                ),
                overflow: TextOverflow.ellipsis,
                maxLines: 1,
                style: const TextStyle(fontSize: 12),
              ),
            ),
          if (c.busy)
            TextButton(onPressed: c.cancelBrowsing, child: Text(l.cancel)),
          if (retainedExports != null)
            IconButton(
              tooltip: l.exportFiles,
              onPressed: retainedExports,
              constraints: const BoxConstraints(minWidth: 28, minHeight: 28),
              padding: const EdgeInsets.all(4),
              icon: const Icon(Icons.folder_copy_outlined, size: 16),
            ),
          IconButton(
            tooltip: l.taskCenter,
            onPressed: () => showTaskCenter(context, c),
            constraints: const BoxConstraints(minWidth: 28, minHeight: 28),
            padding: const EdgeInsets.all(4),
            icon: const Icon(Icons.list_alt, size: 17),
          ),
        ],
      ),
    );
  }
}

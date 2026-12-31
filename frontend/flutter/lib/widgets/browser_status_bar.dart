import 'package:material_ui/material_ui.dart';

import '../controllers/browser_controller.dart';
import '../l10n/app_localizations.dart';

class BrowserStatusBar extends StatelessWidget {
  const BrowserStatusBar({super.key, required this.controller});
  final BrowserController controller;
  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final c = controller;
    final colors = Theme.of(context).colorScheme;
    return Container(
      height: 36,
      padding: const EdgeInsets.symmetric(horizontal: 16),
      color: colors.surfaceContainerLow,
      child: Row(
        children: [
          Text(c.isHome ? l.home : l.status(c.total, c.selection.count)),
          const Spacer(),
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
              ),
            ),
          if (c.busy)
            TextButton(onPressed: c.cancelBrowsing, child: Text(l.cancel)),
        ],
      ),
    );
  }
}

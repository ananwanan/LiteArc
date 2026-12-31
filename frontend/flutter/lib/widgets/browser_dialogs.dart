import 'package:material_ui/material_ui.dart';

import '../l10n/app_localizations.dart';
import '../controllers/browser_controller.dart';
import '../controllers/desktop_controller.dart';

Future<int?> showExtractionOptions(
  BuildContext context, {
  required bool all,
  required String destination,
}) {
  final l = AppLocalizations.of(context)!;
  var policy = 0;
  return showDialog<int>(
    context: context,
    builder: (context) => StatefulBuilder(
      builder: (context, set) => AlertDialog(
        title: Text(all ? l.extractAll : l.extractSelected),
        content: SizedBox(
          width: 420,
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(destination),
              const SizedBox(height: 12),
              DropdownButtonFormField<int>(
                initialValue: policy,
                isExpanded: true,
                decoration: InputDecoration(labelText: l.overwrite),
                items: [
                  for (var i = 0; i <= 4; i++)
                    DropdownMenuItem(
                      value: i,
                      child: Text(l.overwritePolicy('p$i')),
                    ),
                ],
                onChanged: (v) => set(() => policy = v!),
              ),
            ],
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context),
            child: Text(l.cancel),
          ),
          FilledButton(
            onPressed: () => Navigator.pop(context, policy),
            child: Text(l.extract),
          ),
        ],
      ),
    ),
  );
}

Future<void> showRetainedExports(
  BuildContext context,
  ExportController e,
  BrowserController controller, {
  void Function(String)? onReleased,
}) async {
  try {
    final result = await e.retained();
    if (!context.mounted) return;
    final l = AppLocalizations.of(context)!;
    await showDialog<void>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(l.exportFiles),
        content: SizedBox(
          width: 650,
          child: SingleChildScrollView(
            child: Column(
              mainAxisSize: MainAxisSize.min,
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(l.exportRetention),
                for (final root in result.paths) SelectableText(root),
              ],
            ),
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context),
            child: Text(l.close),
          ),
          if (result.paths.isNotEmpty)
            TextButton(
              onPressed: () async {
                Navigator.pop(context);
                try {
                  for (final root in result.paths) {
                    await e.release(root);
                    onReleased?.call(root);
                  }
                } catch (error) {
                  controller.operations.reportFailure(error);
                }
              },
              child: Text(l.releaseExports),
            ),
        ],
      ),
    );
  } catch (e) {
    controller.operations.reportFailure(e);
  }
}

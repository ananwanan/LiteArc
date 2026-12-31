import 'package:material_ui/material_ui.dart';
import 'package:litearc_binding/litearc_binding.dart';

import '../l10n/app_localizations.dart';
import 'app_icon.dart';

class BrowserErrorBanner extends StatelessWidget {
  const BrowserErrorBanner({super.key, required this.failure});
  final BrowserFailure failure;
  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final colors = Theme.of(context).colorScheme;
    return Material(
      color: colors.errorContainer,
      child: Padding(
        padding: const EdgeInsets.all(10),
        child: Row(
          children: [
            const AppIcon('warning'),
            const SizedBox(width: 10),
            Expanded(child: Text(l.errorMessage('e${failure.code}'))),
            TextButton(
              onPressed: () => showDialog<void>(
                context: context,
                builder: (context) => AlertDialog(
                  title: Text(l.errorTitle),
                  content: SizedBox(
                    width: 600,
                    child: SingleChildScrollView(
                      child: SelectableText(
                        '${l.errorMessage('e${failure.code}')}\n\n${failure.message}\n${failure.backend}\n${failure.path}\n'
                        'AA status: ${failure.status}; code: ${failure.code}',
                      ),
                    ),
                  ),
                  actions: [
                    TextButton(
                      onPressed: () => Navigator.pop(context),
                      child: Text(l.close),
                    ),
                  ],
                ),
              ),
              child: Text(l.details),
            ),
          ],
        ),
      ),
    );
  }
}

class BrowserSettingsBanner extends StatelessWidget {
  const BrowserSettingsBanner({super.key, required this.error});
  final Object error;
  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;

    return MaterialBanner(
      content: Text(l.settingsProblem),
      actions: [
        TextButton(
          onPressed: () => showDialog<void>(
            context: context,
            builder: (_) => AlertDialog(
              title: Text(l.details),
              content: SelectableText('$error'),
              actions: [
                TextButton(
                  onPressed: () => Navigator.pop(context),
                  child: Text(l.close),
                ),
              ],
            ),
          ),
          child: Text(l.details),
        ),
      ],
    );
  }
}

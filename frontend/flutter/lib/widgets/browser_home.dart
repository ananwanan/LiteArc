import 'package:material_ui/material_ui.dart';

import '../controllers/browser_controller.dart';
import '../l10n/app_localizations.dart';

import 'package:path/path.dart' as path;

import '../controllers/settings_controller.dart';
import 'app_icon.dart';

class BrowserHome extends StatelessWidget {
  const BrowserHome({
    super.key,
    required this.controller,
    required this.preferences,
    required this.open,
    required this.browseLocal,
  });
  final BrowserController controller;
  final SettingsController? preferences;
  final VoidCallback open, browseLocal;
  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final c = controller;
    return Center(
      child: SingleChildScrollView(
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            Image.asset(
              'assets/branding/ananarchiver.png',
              width: 96,
              height: 96,
            ),
            const SizedBox(height: 24),
            Text(l.homeTitle, style: Theme.of(context).textTheme.headlineSmall),
            const SizedBox(height: 10),
            Text(l.homeBody),
            const SizedBox(height: 24),
            FilledButton.icon(
              onPressed: open,
              icon: const AppIcon('open'),
              label: Text(l.openArchive),
            ),
            const SizedBox(height: 8),
            OutlinedButton.icon(
              onPressed: browseLocal,
              icon: const Icon(Icons.computer_outlined, size: 19),
              label: Text(l.browseLocal),
            ),
            if (preferences case final settings?) ...[
              const SizedBox(height: 12),
              Text(l.recentArchives),
              TextButton(
                onPressed: settings.value.recent.isEmpty
                    ? null
                    : settings.clear,
                child: Text(l.clearHistory),
              ),
              ConstrainedBox(
                constraints: const BoxConstraints(
                  maxHeight: 200,
                  maxWidth: 650,
                ),
                child: ListView(
                  shrinkWrap: true,
                  children: [
                    for (final recent in settings.value.recent)
                      ListTile(
                        dense: true,
                        title: Text(path.basename(recent)),
                        subtitle: Text(
                          recent,
                          maxLines: 1,
                          overflow: TextOverflow.ellipsis,
                        ),
                        onTap: () => c.open(recent),
                        trailing: IconButton(
                          tooltip: l.removeRecent,
                          onPressed: () => settings.remove(recent),
                          icon: const Icon(Icons.close, size: 18),
                        ),
                      ),
                  ],
                ),
              ),
            ],
          ],
        ),
      ),
    );
  }
}

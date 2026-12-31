import 'package:material_ui/material_ui.dart';

import '../controllers/browser_controller.dart';
import '../l10n/app_localizations.dart';
import 'app_icon.dart';

class BrowserNavigation extends StatelessWidget {
  const BrowserNavigation({
    super.key,
    required this.controller,
    required this.search,
    required this.searchFocus,
  });
  final BrowserController controller;
  final TextEditingController search;
  final FocusNode searchFocus;
  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final c = controller;
    return Padding(
      padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 8),
      child: Row(
        children: [
          IconButton(
            tooltip: l.back,
            onPressed: c.canBack ? c.back : null,
            icon: const Icon(Icons.arrow_back, size: 19),
          ),
          IconButton(
            tooltip: l.forward,
            onPressed: c.canForward ? c.forward : null,
            icon: const Icon(Icons.arrow_forward, size: 19),
          ),
          IconButton(
            tooltip: l.archiveRoot,
            onPressed: c.busy || c.folder.isEmpty ? null : () => c.navigate(''),
            icon: const AppIcon('home'),
          ),
          IconButton(
            tooltip: l.up,
            onPressed: c.busy || c.folder.isEmpty ? null : c.up,
            icon: const Icon(Icons.arrow_upward, size: 19),
          ),
          Expanded(
            child: Container(
              padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
              decoration: BoxDecoration(
                color: Theme.of(context).colorScheme.surfaceContainerLow,
                borderRadius: BorderRadius.circular(6),
                border: Border.all(
                  color: Theme.of(context).colorScheme.outlineVariant,
                ),
              ),
              child: Text(
                '${c.archiveLabel}${c.folder.isEmpty ? '' : ' / ${c.folder}'}',
                maxLines: 1,
                overflow: TextOverflow.ellipsis,
              ),
            ),
          ),
          const SizedBox(width: 16),
          SizedBox(
            width: MediaQuery.sizeOf(context).width < 900 ? 160 : 240,
            child: TextField(
              controller: search,
              focusNode: searchFocus,
              key: const Key('archive-search'),
              onChanged: c.setSearch,
              decoration: InputDecoration(
                isDense: true,
                hintText: l.search,
                prefixIcon: const Padding(
                  padding: EdgeInsets.all(12),
                  child: AppIcon('search', size: 16),
                ),
                border: const OutlineInputBorder(),
              ),
            ),
          ),
        ],
      ),
    );
  }
}

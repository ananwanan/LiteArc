import 'package:material_ui/material_ui.dart';

import '../controllers/browser_controller.dart';
import '../l10n/app_localizations.dart';
import 'browser_location_field.dart';

class BrowserNavigation extends StatelessWidget {
  const BrowserNavigation({
    super.key,
    required this.controller,
    required this.search,
    required this.searchFocus,
    required this.onLocation,
  });
  final BrowserController controller;
  final TextEditingController search;
  final FocusNode searchFocus;
  final ValueChanged<String> onLocation;

  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    final c = controller;
    final colors = Theme.of(context).colorScheme;
    final location = c.isHome
        ? l.home
        : c.isLocal
        ? (c.path!.isEmpty ? l.thisPC : c.path!)
        : '${c.archiveLabel}${c.folder.isEmpty ? '' : ' / ${c.folder}'}';
    Widget navigation(String tooltip, IconData icon, VoidCallback? action) =>
        IconButton(
          tooltip: tooltip,
          onPressed: action,
          constraints: const BoxConstraints(minWidth: 30, minHeight: 30),
          padding: const EdgeInsets.all(5),
          icon: Icon(icon, size: 18),
        );
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 5),
      decoration: BoxDecoration(
        border: Border(bottom: BorderSide(color: colors.outlineVariant)),
      ),
      child: Row(
        children: [
          navigation(l.back, Icons.arrow_back, c.canBack ? c.back : null),
          navigation(
            l.forward,
            Icons.arrow_forward,
            c.canForward ? c.forward : null,
          ),
          navigation(l.up, Icons.arrow_upward, c.canUp ? c.up : null),
          navigation(
            c.isLocal ? l.thisPC : l.archiveRoot,
            Icons.home_outlined,
            c.isHome || c.busy || c.folder.isEmpty
                ? null
                : () => c.navigate(''),
          ),
          navigation(
            l.refresh,
            Icons.refresh,
            c.isHome || c.busy ? null : c.refresh,
          ),
          const SizedBox(width: 4),
          Expanded(
            child: BrowserLocationField(
              location: location,
              label: l.location,
              icon: c.isLocal
                  ? Icons.computer_outlined
                  : c.isHome
                  ? Icons.home_outlined
                  : Icons.folder_zip_outlined,
              onSubmitted: onLocation,
            ),
          ),
          if (!c.isHome)
            navigation(
              c.isLocal ? l.home : l.closeArchive,
              Icons.close,
              c.closeArchive,
            ),
          const SizedBox(width: 6),
          SizedBox(
            width: MediaQuery.sizeOf(context).width < 900 ? 150 : 230,
            child: TextField(
              enabled: !c.isHome,
              controller: search,
              focusNode: searchFocus,
              key: const Key('archive-search'),
              onChanged: c.setSearch,
              decoration: InputDecoration(
                isDense: true,
                hintText: l.search,
                contentPadding: const EdgeInsets.symmetric(
                  horizontal: 8,
                  vertical: 8,
                ),
                prefixIconConstraints: const BoxConstraints(minWidth: 32),
                prefixIcon: const Icon(Icons.search, size: 17),
                border: OutlineInputBorder(
                  borderRadius: BorderRadius.circular(3),
                ),
              ),
            ),
          ),
        ],
      ),
    );
  }
}

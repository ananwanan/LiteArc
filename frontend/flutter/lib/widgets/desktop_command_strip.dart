import 'package:material_ui/material_ui.dart';

/// Keeps desktop commands reachable at narrow widths and large text scales.
class DesktopCommandStrip extends StatefulWidget {
  const DesktopCommandStrip({super.key, required this.child, this.padding});
  final Widget child;
  final EdgeInsets? padding;

  @override
  State<DesktopCommandStrip> createState() => _DesktopCommandStripState();
}

class _DesktopCommandStripState extends State<DesktopCommandStrip> {
  final scroll = ScrollController();

  @override
  void dispose() {
    scroll.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => Scrollbar(
    controller: scroll,
    thumbVisibility: true,
    thickness: 3,
    scrollbarOrientation: ScrollbarOrientation.bottom,
    child: SingleChildScrollView(
      controller: scroll,
      scrollDirection: Axis.horizontal,
      padding: widget.padding ?? const EdgeInsets.only(bottom: 3),
      child: widget.child,
    ),
  );
}

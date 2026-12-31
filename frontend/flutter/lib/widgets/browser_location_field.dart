import 'package:material_ui/material_ui.dart';

/// An editable address with selection/caret lifetime independent of task updates.
class BrowserLocationField extends StatefulWidget {
  const BrowserLocationField({
    super.key,
    required this.location,
    required this.onSubmitted,
    required this.label,
    required this.icon,
  });
  final String location, label;
  final ValueChanged<String> onSubmitted;
  final IconData icon;
  @override
  State<BrowserLocationField> createState() => _BrowserLocationFieldState();
}

class _BrowserLocationFieldState extends State<BrowserLocationField> {
  late final text = TextEditingController(text: widget.location);
  final focus = FocusNode();
  @override
  void didUpdateWidget(BrowserLocationField oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (widget.location != oldWidget.location) text.text = widget.location;
  }

  @override
  void dispose() {
    text.dispose();
    focus.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => TextField(
    key: const Key('browser-location'),
    controller: text,
    focusNode: focus,
    onSubmitted: (value) {
      focus.unfocus();
      if (value != widget.location) widget.onSubmitted(value.trim());
    },
    decoration: InputDecoration(
      isDense: true,
      hintText: widget.label,
      contentPadding: const EdgeInsets.symmetric(horizontal: 8, vertical: 8),
      prefixIconConstraints: const BoxConstraints(minWidth: 32),
      prefixIcon: Icon(widget.icon, size: 17),
      border: OutlineInputBorder(borderRadius: BorderRadius.circular(3)),
    ),
  );
}

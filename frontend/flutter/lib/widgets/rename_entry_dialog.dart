import 'package:material_ui/material_ui.dart';

import '../l10n/app_localizations.dart';

class RenameEntryDialog extends StatefulWidget {
  const RenameEntryDialog({
    super.key,
    required this.name,
    required this.folder,
  });
  final String name;
  final bool folder;

  @override
  State<RenameEntryDialog> createState() => _RenameEntryDialogState();
}

class _RenameEntryDialogState extends State<RenameEntryDialog> {
  late final TextEditingController name;

  @override
  void initState() {
    super.initState();
    final dot = widget.name.lastIndexOf('.');
    name = TextEditingController(text: widget.name)
      ..selection = TextSelection(
        baseOffset: 0,
        extentOffset: !widget.folder && dot > 0 ? dot : widget.name.length,
      );
  }

  @override
  void dispose() {
    name.dispose();
    super.dispose();
  }

  bool get valid =>
      name.text.isNotEmpty &&
      name.text != '.' &&
      name.text != '..' &&
      !name.text.contains(RegExp(r'[/\\\x00-\x1f]'));

  void submit() {
    if (valid && name.text != widget.name) Navigator.pop(context, name.text);
  }

  @override
  Widget build(BuildContext context) {
    final l = AppLocalizations.of(context)!;
    return AlertDialog(
      title: Text(l.renameEntry),
      content: SizedBox(
        width: 440,
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            TextField(
              key: const Key('rename-entry-name'),
              controller: name,
              autofocus: true,
              onChanged: (_) => setState(() {}),
              onSubmitted: (_) => submit(),
              decoration: InputDecoration(
                labelText: l.renameNewName,
                errorText: valid ? null : l.renameInvalidName,
              ),
            ),
            const SizedBox(height: 16),
            Text(l.renameHint),
          ],
        ),
      ),
      actions: [
        TextButton(
          onPressed: () => Navigator.pop(context),
          child: Text(l.cancel),
        ),
        FilledButton(
          onPressed: valid && name.text != widget.name ? submit : null,
          child: Text(l.renameEntry),
        ),
      ],
    );
  }
}

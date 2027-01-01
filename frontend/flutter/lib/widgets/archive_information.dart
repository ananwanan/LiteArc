import 'package:intl/intl.dart';
import 'package:material_ui/material_ui.dart';

import '../controllers/browser_controller.dart';
import '../l10n/app_localizations.dart';
import 'file_size.dart';

Future<void> showArchiveInformation(
  BuildContext context,
  BrowserController controller,
) async {
  if (controller.archive == 0 || controller.isLocal || controller.busy) return;
  final l = AppLocalizations.of(context)!;
  final info = controller.archiveInfo;
  final number = NumberFormat.decimalPattern(l.localeName);
  String bytes(int? value) => value == null
      ? l.unavailable
      : '${formatFileSize(value, l.localeName)} (${number.format(value)} B)';
  final fields = <(String, String)>[
    (l.archiveInfoPath, controller.path ?? l.unavailable),
    (l.archiveInfoFormat, info?.formatName ?? l.unavailable),
    (l.archiveInfoArchiveSize, bytes(info?.archiveBytes)),
    (l.archiveInfoUnpackedSize, bytes(info?.unpackedBytes)),
    (l.archiveInfoEntryCount, number.format(controller.entries)),
    (
      l.archiveInfoFileCount,
      info == null ? l.unavailable : number.format(info.fileCount),
    ),
    (l.archiveInfoFolderCount, number.format(controller.archiveFolderCount)),
    (
      l.archiveInfoEncrypted,
      info == null
          ? l.unavailable
          : info.encrypted
          ? l.archiveInfoYes
          : l.archiveInfoNo,
    ),
    (
      l.archiveInfoEditing,
      controller.archiveCanDelete && !controller.temporaryArchive
          ? l.archiveInfoEditable
          : l.archiveInfoReadOnly,
    ),
  ];
  await showDialog<void>(
    context: context,
    builder: (context) => AlertDialog(
      title: Text(l.archiveInfoTitle),
      content: SizedBox(
        width: 580,
        child: SingleChildScrollView(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            mainAxisSize: MainAxisSize.min,
            children: [
              for (final field in fields)
                Padding(
                  padding: const EdgeInsets.only(bottom: 12),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(field.$1, style: Theme.of(context).textTheme.labelMedium),
                      SelectableText(field.$2),
                    ],
                  ),
                ),
              Text(
                l.archiveInfoSnapshot,
                style: Theme.of(context).textTheme.bodySmall,
              ),
            ],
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
  );
}

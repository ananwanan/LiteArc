// Flutter 3.50 gen-l10n still emits legacy design delegates in its convenience
// list. The app supplies the material_ui delegates explicitly instead.
// ignore_for_file: deprecated_member_use

// ignore: unused_import
import 'package:intl/intl.dart' as intl;

import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for English (`en`).
class AppLocalizationsEn extends AppLocalizations {
  AppLocalizationsEn([String locale = 'en']) : super(locale);

  @override
  String get appTitle => 'LiteArc';

  @override
  String get home => 'Home';

  @override
  String get openArchive => 'Open archive';

  @override
  String get closeArchive => 'Close archive';

  @override
  String get homeTitle => 'Open an archive';

  @override
  String get homeBody => 'Browse, extract, or create archives.';

  @override
  String get archiveRoot => 'Archive root';

  @override
  String get up => 'Up one level';

  @override
  String get name => 'Name';

  @override
  String get size => 'Size';

  @override
  String get type => 'Type';

  @override
  String get modified => 'Modified';

  @override
  String get search => 'Search this folder';

  @override
  String get empty => 'No items in this folder';

  @override
  String get selectAll => 'Select all';

  @override
  String get cancel => 'Cancel';

  @override
  String get folders => 'Folders';

  @override
  String get more => 'Next folders';

  @override
  String get previous => 'Previous folders';

  @override
  String get language => 'Language';

  @override
  String get theme => 'Theme';

  @override
  String get system => 'Follow system';

  @override
  String get light => 'Light';

  @override
  String get dark => 'Dark';

  @override
  String get errorTitle => 'Unable to complete the request';

  @override
  String get details => 'Details';

  @override
  String get retry => 'Retry';

  @override
  String get loading => 'Loading';

  @override
  String get file => 'File';

  @override
  String get folder => 'Folder';

  @override
  String get link => 'Link';

  @override
  String get other => 'Other';

  @override
  String get close => 'Close';

  @override
  String get selectionLimit =>
      'Too many selection ranges. Use a contiguous range or Select all.';

  @override
  String status(int count, int selected) {
    return '$count items · $selected selected';
  }

  @override
  String task(String operation, String state, int entries, int ms) {
    return '$operation · $state · $entries entries · $ms ms';
  }

  @override
  String operation(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'open': 'Opening archive',
      'query': 'Loading folder',
      'page': 'Loading files',
      'folders': 'Loading folders',
      'selection': 'Selecting files',
      'extractAll': 'Extracting all',
      'extractSelected': 'Extracting selection',
      'compress': 'Creating archive',
      'export': 'Preparing files',
      'probe': 'Checking file type',
      'directory': 'Loading local folder',
      'directoryPage': 'Loading local files',
      'test': 'Testing archive',
      'delete': 'Deleting entries',
      'rename': 'Renaming entry',
      'other': 'Archive task',
    });
    return '$_temp0';
  }

  @override
  String taskState(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      's1': 'Pending',
      's2': 'Running',
      's3': 'Cancelling',
      's4': 'Cancelled',
      's5': 'Succeeded',
      's6': 'Failed',
      'other': 'Unknown',
    });
    return '$_temp0';
  }

  @override
  String errorMessage(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'e1': 'File not found.',
      'e2': 'Permission denied.',
      'e3': 'Unsupported archive format.',
      'e4': 'Unsupported compression method.',
      'e5': 'Operation is not supported.',
      'e6': 'Invalid archive.',
      'e7': 'The archive is corrupted.',
      'e8': 'Incorrect password.',
      'e9': 'A password is required.',
      'e10': 'The disk is full.',
      'e11': 'The output already exists.',
      'e12': 'The operation was cancelled.',
      'e13': 'Cleanup failed.',
      'e14': 'A resource limit was reached.',
      'e15': 'Invalid path encoding.',
      'e16': 'Unsafe archive path.',
      'e17': 'An input/output error occurred.',
      'e18': 'The archive backend reported a warning.',
      'e19': 'The archive backend reported an error.',
      'other': 'The request failed. See details.',
    });
    return '$_temp0';
  }

  @override
  String get components => 'Open-source components and licenses';

  @override
  String get licenses => 'Licenses';

  @override
  String get unavailable => 'Unavailable';

  @override
  String get modifiedBuild => 'modified build';

  @override
  String get createArchive => 'Create archive';

  @override
  String get extractAll => 'Extract all';

  @override
  String get extractSelected => 'Extract selected';

  @override
  String get extract => 'Extract';

  @override
  String get password => 'Password';

  @override
  String get overwrite => 'Existing files';

  @override
  String get applyToAll => 'Apply to all in this task';

  @override
  String get conflictTitle => 'The destination already exists';

  @override
  String get staleAnswer => 'This conflict is no longer waiting for an answer.';

  @override
  String get cleanupNotice =>
      'The operation did not complete. Extraction rolls back new output; inspect the destination and cleanup error details. Existing files may already have been replaced.';

  @override
  String get addFiles => 'Add files';

  @override
  String get addFolder => 'Add folder';

  @override
  String get clearInputs => 'Clear inputs';

  @override
  String get inputLimit => 'At most 4,096 input paths are allowed.';

  @override
  String inputCount(int count) {
    return '$count input paths';
  }

  @override
  String get formatMethod => 'Format / method';

  @override
  String get level => 'Compression level';

  @override
  String get preservePermissions => 'Preserve permissions';

  @override
  String get preserveTimestamps => 'Preserve timestamps';

  @override
  String get chooseOutput => 'Choose output';

  @override
  String get replaceArchive =>
      'Replace existing archive after successful creation';

  @override
  String overwritePolicy(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'p0': 'Ask',
      'p1': 'Overwrite',
      'p2': 'Skip',
      'p3': 'Rename',
      'p4': 'Overwrite if newer',
      'other': 'Unknown',
    });
    return '$_temp0';
  }

  @override
  String operationStats(String entries, String bytes, String speed, int ms) {
    return '$entries entries · $bytes B · $speed B/s · $ms ms';
  }

  @override
  String compressionPhase(String value) {
    String _temp0 = intl.Intl.selectLogic(value, {
      'p1': 'Scanning inputs',
      'p2': 'Writing archive',
      'p3': 'Finalizing output',
      'other': 'Working',
    });
    return '$_temp0';
  }

  @override
  String get taskCenter => 'Task center';

  @override
  String get noTasks => 'No tasks in this session.';

  @override
  String get clearHistory => 'Clear history';

  @override
  String get recentArchives => 'Recent archives';

  @override
  String get removeRecent => 'Remove from history';

  @override
  String get settingsProblem =>
      'Preferences could not be loaded or saved. Original data was preserved. See details.';

  @override
  String get prepareDrag => 'Prepare selected files for dragging';

  @override
  String get dragReady => 'Drag prepared files';

  @override
  String get exportCapacityReached =>
      'Temporary storage has reached its 2 GB total limit. Unused files are cleaned automatically. Close files in other applications and try again after cleanup.';

  @override
  String get exportFiles => 'Temporary exports';

  @override
  String get exportRetention =>
      'Temporary files share a 2 GB total budget. Files opened or dragged out are kept for 10 minutes after their last use, then cleaned automatically. Busy files are retried; nested archives in navigation history stay available. Manual cleanup is optional.';

  @override
  String get releaseExports => 'Release files after use';

  @override
  String get settings => 'Settings';

  @override
  String get back => 'Back (Alt+Left)';

  @override
  String get forward => 'Forward (Alt+Right)';

  @override
  String get menuFile => 'File';

  @override
  String get menuCommands => 'Commands';

  @override
  String get menuTools => 'Tools';

  @override
  String get menuFavorites => 'Favorites';

  @override
  String get menuHelp => 'Help';

  @override
  String get notImplemented => 'Not implemented';

  @override
  String get noRecentArchives => 'No recent archives';

  @override
  String get testArchive => 'Test';

  @override
  String get viewFile => 'View';

  @override
  String get deleteEntries => 'Delete';

  @override
  String get findFiles => 'Find';

  @override
  String get wizard => 'Wizard';

  @override
  String get information => 'Information';

  @override
  String get repairArchive => 'Repair';

  @override
  String get convertArchive => 'Convert archive';

  @override
  String get renameEntry => 'Rename';

  @override
  String get addFavorite => 'Add to favorites';

  @override
  String get organizeFavorites => 'Organize favorites';

  @override
  String get fileAssociations => 'File associations';

  @override
  String get helpContents => 'Help contents';

  @override
  String get dragOut => 'Drag out';

  @override
  String get ready => 'Ready';

  @override
  String get thisPC => 'This PC';

  @override
  String get browseLocal => 'Browse local files';

  @override
  String get openFolder => 'Open folder';

  @override
  String get location => 'Enter a folder or archive path';

  @override
  String get refresh => 'Refresh (F5)';

  @override
  String get deleteUnavailable =>
      'Select entries in a writable, unencrypted ZIP, 7z or TAR archive. Temporary nested archives cannot be edited.';

  @override
  String deleteConfirmation(int count) {
    return 'Delete $count selected items and all contents of selected folders? This rewrites the archive and cannot be undone after completion.';
  }

  @override
  String get renameNewName => 'New name';

  @override
  String get renameHint =>
      'The archive will be rewritten. Renaming a folder also updates the paths of all items inside it.';

  @override
  String get renameInvalidName =>
      'Enter one name without path separators, control characters, “.” or “..”.';

  @override
  String get archiveInfoTitle => 'Archive information';

  @override
  String get archiveInfoPath => 'Archive path';

  @override
  String get archiveInfoFormat => 'Detected format';

  @override
  String get archiveInfoArchiveSize => 'Archive size';

  @override
  String get archiveInfoUnpackedSize => 'Total regular file size';

  @override
  String get archiveInfoEntryCount => 'Archive entries';

  @override
  String get archiveInfoFileCount => 'Regular file entries';

  @override
  String get archiveInfoFolderCount => 'Folders (including implicit folders)';

  @override
  String get archiveInfoEncrypted => 'Encrypted entries';

  @override
  String get archiveInfoEditing => 'Archive editing';

  @override
  String get archiveInfoEditable => 'Supported';

  @override
  String get archiveInfoReadOnly => 'Unavailable';

  @override
  String get archiveInfoYes => 'Yes';

  @override
  String get archiveInfoNo => 'No';

  @override
  String get archiveInfoSnapshot =>
      'Information from the complete archive metadata read when opened. Duplicate entries count separately. Listing metadata does not verify file integrity.';
}

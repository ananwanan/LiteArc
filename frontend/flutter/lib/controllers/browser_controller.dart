import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:path/path.dart' as fs_path;
import 'package:litearc_binding/litearc_binding.dart';

import 'operation_controller.dart';
import 'task_history_controller.dart';

typedef BrowserLocation = ({
  String path,
  String label,
  String folder,
  bool temporary,
  bool local,
});

class RowSelection {
  final List<(int, int)> ranges = []; // half-open query positions, at most 4096
  int get count => ranges.fold(0, (n, r) => n + r.$2 - r.$1);
  bool contains(int index) => ranges.any((r) => index >= r.$1 && index < r.$2);
  void clear() => ranges.clear();
  void replace(int first, int end) {
    ranges.clear();
    if (end > first) ranges.add((first, end));
  }

  bool toggle(int index) {
    final next = List<(int, int)>.of(ranges);
    final at = next.indexWhere((r) => index >= r.$1 && index < r.$2);
    if (at >= 0) {
      final r = next.removeAt(at);
      if (r.$1 < index) next.add((r.$1, index));
      if (index + 1 < r.$2) next.add((index + 1, r.$2));
    } else {
      next.add((index, index + 1));
    }
    next.sort((a, b) => a.$1.compareTo(b.$1));
    final merged = <(int, int)>[];
    for (final r in next) {
      if (merged.isNotEmpty && merged.last.$2 == r.$1) {
        final last = merged.removeLast();
        merged.add((last.$1, r.$2));
      } else {
        merged.add(r);
      }
    }
    if (merged.length > 4096) return false;
    ranges
      ..clear()
      ..addAll(merged);
    return true;
  }
}

class BrowserController extends ChangeNotifier {
  BrowserController(this.transport)
    : operations = OperationController(transport),
      history = TaskHistoryController(
        transport is BrowserClient ? transport.taskEvents : transport.progress,
      ) {
    history.destinationFor = (p) =>
        p.isArchiveOperation ? operations.destination : null;
    _subscription = transport.progress.listen((p) {
      if (!_disposed && !isHome && !p.isArchiveOperation) {
        if (p.operation == 'open') {
          archiveCanDelete = p.canDelete;
          archiveCanRename = p.canRename;
        }
        progress = p;
        notifyListeners();
      }
    });
  }
  final BrowserTransport transport;
  final OperationController operations;
  final TaskHistoryController history;
  ValueChanged<String>? onOpened;
  late final StreamSubscription<TaskProgress> _subscription;
  static const maxPages = 8, maxFolderWindows = 8;
  final pages = <int, BrowserPage>{};
  final folderWindows = <String, BrowserPage>{};
  final expanded = <String>{};
  final selection = RowSelection();
  final _folderPending = <String, Future<void>>{};
  int generation = 0,
      query = 0,
      archive = 0,
      total = 0,
      entries = 0,
      indexBytes = 0;
  int sort = 0, selectionHandle = 0, _selectionVersion = 0, _anchor = 0;
  String? path;
  String? archiveLabel;
  bool temporaryArchive = false;
  bool archiveCanDelete = false;
  ArchiveDetails? archiveInfo;
  int archiveFolderCount = 0;
  bool archiveCanRename = false;
  bool isLocal = false;
  final _back = <BrowserLocation>[];
  final _forward = <BrowserLocation>[];
  bool _travelling = false;
  int _openVersion = 0;
  BrowserLocation? get _location => path == null
      ? null
      : (
          path: path!,
          label: archiveLabel ?? path!,
          folder: folder,
          temporary: temporaryArchive,
          local: isLocal,
        );
  bool get canBack => !busy && !_travelling && _back.isNotEmpty;
  bool get canForward => !busy && !_travelling && _forward.isNotEmpty;
  Set<String> get navigationPaths => {
    if (!isLocal && path != null) path!,
    ..._back.where((v) => !v.local).map((v) => v.path),
    ..._forward.where((v) => !v.local).map((v) => v.path),
  };
  void _rememberLocation() {
    if (_travelling) return;
    if (_location case final location?) {
      _back.add(location);
      if (_back.length > 64) _back.removeAt(0);
    }
    _forward.clear();
  }

  Future<void> back() => _travel(_back, _forward);
  Future<void> forward() => _travel(_forward, _back);
  Future<void> _travel(
    List<BrowserLocation> from,
    List<BrowserLocation> to,
  ) async {
    if (busy || _travelling || from.isEmpty) return;
    final next = from.removeLast();
    if (_location case final current?) to.add(current);
    _travelling = true;
    try {
      if (next.local) {
        await openDirectory(next.path);
      } else if (!isLocal && path == next.path) {
        await navigate(next.folder);
      } else {
        await open(
          next.path,
          label: next.label,
          temporary: next.temporary,
          initialFolder: next.folder,
        );
      }
    } finally {
      _travelling = false;
      if (!_disposed) notifyListeners();
    }
  }

  String folder = '', search = '', treeRoot = '';
  bool descending = false, busy = false, _disposed = false, _paging = false;
  BrowserFailure? error;
  TaskProgress? progress;
  Timer? _searchTimer, _selectionTimer;
  int _wanted = 0;
  bool get isHome => path == null;
  int get cachedRows => pages.values.fold(0, (n, p) => n + p.rows.length);
  int get cachedBytes => pages.values.fold(0, (n, p) => n + p.transferBytes);
  bool _valid(int token) => !_disposed && token == generation;
  void _resetView() {
    generation++;
    query = 0;
    total = 0;
    pages.clear();
    selection.clear();
    selectionHandle = 0;
    _selectionVersion++;
    _selectionTimer?.cancel();
    error = null;
    progress = null;
    _wanted = 0;
  }

  void _failure(Object e, int token) {
    if (_valid(token) && (e is! BrowserFailure || e.status != 9)) {
      error = e is BrowserFailure ? e : BrowserFailure(7, 0, '$e');
      notifyListeners();
    }
  }

  Future<void> open(
    String source, {
    String? label,
    bool temporary = false,
    String initialFolder = '',
  }) async {
    if (_disposed) return;
    final opening = ++_openVersion;
    await operations.cancel();
    if (_disposed || opening != _openVersion) return;
    _rememberLocation();
    _searchTimer?.cancel();
    _resetView();
    final token = generation;
    path = source;
    isLocal = false;
    archiveLabel = label ?? source.split(RegExp(r'[/\\]')).last;
    temporaryArchive = temporary;
    folder = initialFolder;
    search = '';
    archive = 0;
    archiveCanDelete = false;
    archiveInfo = null;
    archiveFolderCount = 0;
    archiveCanRename = false;
    entries = 0;
    indexBytes = 0;
    folderWindows.clear();
    treeRoot = '';
    expanded.clear();
    busy = true;
    notifyListeners();
    try {
      BrowserPage r;
      final args = <String, Object?>{'path': source};
      while (true) {
        try {
          final pending = transport.request('open', Map.of(args));
          args.remove('password');
          r = await pending;
          break;
        } on BrowserFailure catch (e) {
          if (!_valid(token)) return;
          if (e.code != 8 && e.code != 9) rethrow;
          String? password = await operations.requestPassword(e);
          if (!_valid(token) || password == null) {
            password = null;
            throw const BrowserFailure(8, 12, 'Password entry cancelled');
          }
          args['password'] = password;
          password = null;
        }
      }
      if (!_valid(token)) return;
      archive = r.archive;
      entries = r.entryCount;
      archiveInfo = r.archiveInfo;
      archiveFolderCount = r.folderCount;
      indexBytes = r.indexBytes;
      if (!temporary) onOpened?.call(source);
      await refresh();
    } catch (e) {
      _failure(e, token);
    } finally {
      if (_valid(token)) {
        busy = false;
        notifyListeners();
      }
    }
  }

  /// Local paths and archive folders share presentation, never native identities.
  Future<void> openDirectory(String directory) async {
    if (_disposed) return;
    final opening = ++_openVersion;
    await operations.cancel();
    if (_disposed || opening != _openVersion) return;
    _rememberLocation();
    _searchTimer?.cancel();
    _resetView();
    isLocal = true;
    archiveInfo = null;
    archiveFolderCount = 0;
    path = directory;
    archiveLabel = directory;
    temporaryArchive = false;
    archive = 0;
    entries = 0;
    indexBytes = 0;
    folder = directory;
    search = '';
    folderWindows.clear();
    treeRoot = '';
    expanded.clear();
    await refresh();
  }

  bool get canUp =>
      !busy &&
      !isHome &&
      (isLocal
          ? path!.isNotEmpty
          : folder.isNotEmpty || !temporaryArchive || canBack);

  Future<void> refresh() async {
    if (operations.busy &&
        (operations.operation == 'delete' ||
            operations.operation == 'rename')) {
      return;
    }
    if ((!isLocal && archive == 0) || _disposed) return;
    _resetView();
    final token = generation;
    busy = true;
    notifyListeners();
    try {
      final r = await transport.request(isLocal ? 'directory' : 'query', {
        'folder': folder,
        'search': search,
        'sort': sort,
        'descending': descending,
      });
      if (!_valid(token)) return;
      query = r.query;
      total = r.total;
      busy = false;
      notifyListeners();
      await ensureWindow(0);
      if (_valid(token) && !isLocal) await _revealFolder(token);
    } catch (e) {
      _failure(e, token);
    } finally {
      if (_valid(token)) {
        busy = false;
        notifyListeners();
      }
    }
  }

  Future<void> navigate(String next) async {
    if (operations.busy &&
        (operations.operation == 'delete' ||
            operations.operation == 'rename')) {
      return;
    }
    if (isLocal) {
      await openDirectory(next);
      return;
    }
    if (_disposed || archive == 0 || (next == folder && search.isEmpty)) return;
    _rememberLocation();
    _searchTimer?.cancel();
    folder = next;
    search = '';
    await refresh();
  }

  Future<void> up() async {
    if (!canUp) return;
    if (isLocal) {
      final parentDirectory = fs_path.dirname(path!);
      await openDirectory(
        parentDirectory == path || fs_path.equals(parentDirectory, path!)
            ? ''
            : parentDirectory,
      );
    } else if (folder.isNotEmpty) {
      await navigate(parent(folder));
    } else if (temporaryArchive) {
      await back();
    } else {
      await openDirectory(fs_path.dirname(path!));
    }
  }

  static String parent(String value) {
    final parts = value.split('/').where((p) => p.isNotEmpty).toList();
    if (parts.isNotEmpty) parts.removeLast();
    return parts.join('/');
  }

  void setSearch(String value) {
    if (operations.busy &&
        (operations.operation == 'delete' ||
            operations.operation == 'rename')) {
      return;
    }
    if (_disposed) return;
    if (search == value) return;
    search = value;
    // Invalidate the visible state immediately, before the debounced native query.
    _resetView();
    busy = true;
    notifyListeners();
    _searchTimer?.cancel();
    _searchTimer = Timer(
      const Duration(milliseconds: 180),
      () => unawaited(refresh()),
    );
  }

  Future<void> setSort(int column) {
    if (operations.busy &&
        (operations.operation == 'delete' ||
            operations.operation == 'rename')) {
      return Future.value();
    }
    if (sort == column) {
      descending = !descending;
    } else {
      sort = column;
      descending = false;
    }
    return refresh();
  }

  BrowserRow? rowAt(int index) {
    for (final p in pages.values) {
      if (index >= p.offset && index < p.offset + p.rows.length) {
        return p.rows[index - p.offset];
      }
    }
    return null;
  }

  Future<void> ensureWindow(int first) async {
    _wanted = first.clamp(0, total > 0 ? total - 1 : 0);
    if (_paging || query == 0 || total == 0 || _disposed) return;
    _paging = true;
    var fetched = 0;
    try {
      while (!_disposed && query != 0 && total > 0 && fetched < maxPages) {
        final token = generation;
        final start = _wanted;
        // Fill a viewport plus a small prefetch. Variable byte-limited native
        // pages are supported: the next request starts after actual rows.
        int? missing;
        for (var i = start; i < total && i < start + 96; i++) {
          if (rowAt(i) == null) {
            missing = i;
            break;
          }
        }
        if (missing == null) break;
        try {
          final p = await transport.request(
            isLocal ? 'directoryPage' : 'page',
            {'query': query, 'offset': missing},
          );
          if (!_valid(token)) continue;
          if (p.query != query || p.archive != archive) continue;
          if (p.rows.isEmpty) {
            throw const BrowserFailure(7, 0, 'Empty page before EOF');
          }
          fetched++;
          pages.remove(p.offset);
          pages[p.offset] = p;
          while (pages.length > maxPages) {
            pages.remove(pages.keys.first);
          }
          notifyListeners();
        } catch (e) {
          _failure(e, token);
          if (_valid(token)) break;
        }
      }
    } finally {
      _paging = false;
    }
  }

  Future<void> loadFolders(String parentFolder, {int offset = 0}) async {
    if (archive == 0 || _disposed) return;
    final token = generation;
    final key = '$token\u0000$parentFolder\u0000$offset';
    while (_valid(token)) {
      final pending = _folderPending[key];
      if (pending != null) return pending;
      if (_folderPending.length < 2) break;
      await Future.any(_folderPending.values);
    }
    if (!_valid(token)) return;
    final pending = _loadFolders(parentFolder, offset, token);
    _folderPending[key] = pending;
    try {
      await pending;
    } finally {
      _folderPending.remove(key);
    }
  }

  Future<void> _loadFolders(String parentFolder, int offset, int token) async {
    final currentArchive = archive;
    try {
      final p = await transport.request('folders', {
        'folder': parentFolder,
        'offset': offset,
      });
      if (!_valid(token) || currentArchive != archive || p.archive != archive) {
        return;
      }
      folderWindows.remove(parentFolder);
      folderWindows[parentFolder] = p;
      while (folderWindows.length > maxFolderWindows) {
        final old = folderWindows.keys.first;
        folderWindows.remove(old);
        expanded.remove(old);
        if (old == treeRoot) treeRoot = parentFolder;
      }
      notifyListeners();
    } catch (e) {
      if (currentArchive == archive) _failure(e, token);
    }
  }

  Future<void> _revealFolder(int token) async {
    // Keep only a bounded branch of the native hierarchy, never a second index.
    final branch = <String>[folder];
    while (branch.last.isNotEmpty && branch.length < maxFolderWindows) {
      branch.add(parent(branch.last));
    }
    final ancestors = branch.reversed.toList();
    treeRoot = ancestors.first;
    for (var i = 0; i < ancestors.length; i++) {
      final value = ancestors[i];
      final cached = folderWindows.remove(value);
      if (cached != null) {
        // Keep this branch ahead of old siblings.
        folderWindows[value] = cached;
      } else {
        await loadFolders(value);
      }
      if (!_valid(token)) return;
      final page = folderWindows[value];
      if (page == null) return;
      if (i + 1 < ancestors.length &&
          !page.rows.any((row) => row.path == ancestors[i + 1])) {
        // The child can be outside the parent's bounded page. Focus that subtree
        // instead of scanning all siblings or inventing a native row identity.
        treeRoot = ancestors[i + 1];
      }
      expanded.remove(value);
      expanded.add(value);
      while (expanded.length > maxFolderWindows) {
        expanded.remove(expanded.first);
      }
    }
    notifyListeners();
  }

  Future<void> focusTree(String value) async {
    if (_disposed) return;
    treeRoot = value;
    await loadFolders(value);
    if (!_disposed) notifyListeners();
  }

  Future<void> expand(String value) async {
    if (_disposed) return;
    if (expanded.contains(value) && folderWindows.containsKey(value)) {
      expanded.remove(value);
      notifyListeners();
      return;
    }
    if (expanded.length >= maxFolderWindows) expanded.remove(expanded.first);
    expanded.add(value);
    notifyListeners();
    await loadFolders(value);
  }

  void choose(int index, {bool additive = false, bool extend = false}) {
    if (_disposed ||
        query == 0 ||
        busy ||
        index < 0 ||
        index >= total ||
        rowAt(index) == null) {
      return;
    }
    if (extend) {
      selection.replace(
        index < _anchor ? index : _anchor,
        (index > _anchor ? index : _anchor) + 1,
      );
    } else if (additive) {
      if (!selection.toggle(index)) {
        error = const BrowserFailure(6, 14, 'Selection range limit');
      }
      _anchor = index;
    } else {
      selection.replace(index, index + 1);
      _anchor = index;
    }
    _submitSelection();
  }

  void selectAll() {
    if (_disposed || query == 0 || busy) return;
    selection.replace(0, total);
    _submitSelection();
  }

  Future<int> selectForOpen(int index) async {
    if (isLocal) return 0;
    if (_disposed || busy || query == 0 || rowAt(index) == null) return 0;
    _selectionTimer?.cancel();
    final version = ++_selectionVersion;
    final token = generation;
    selection.replace(index, index + 1);
    selectionHandle = 0;
    notifyListeners();
    final result = await transport.request('select', {
      'query': query,
      'all': false,
      'ranges': [
        [index, 1],
      ],
    });
    if (!_valid(token) ||
        version != _selectionVersion ||
        result.query != query) {
      return 0;
    }
    selectionHandle = result.selection;
    notifyListeners();
    return selectionHandle;
  }

  void _submitSelection() {
    selectionHandle = 0;
    final version = ++_selectionVersion;
    final token = generation;
    _selectionTimer?.cancel();
    if (isLocal) {
      notifyListeners();
      return;
    }
    _selectionTimer = Timer(const Duration(milliseconds: 80), () async {
      try {
        final all = selection.count == total && total > 0;
        final p = await transport.request('select', {
          'query': query,
          'all': all,
          'ranges': all
              ? <List<int>>[]
              : selection.ranges.map((r) => [r.$1, r.$2 - r.$1]).toList(),
        });
        if (_valid(token) && version == _selectionVersion && p.query == query) {
          selectionHandle = p.selection;
          notifyListeners();
        }
      } catch (e) {
        if (version == _selectionVersion) _failure(e, token);
      }
    });
    notifyListeners();
  }

  Future<void> cancel() async {
    if (_disposed) return;
    await operations.cancel();
    if (_disposed) return;
    _searchTimer?.cancel();
    _resetView();
    busy = false;
    notifyListeners();
    try {
      await transport.request('cancel');
    } catch (e) {
      _failure(e, generation);
    }
  }

  Future<void> cancelBrowsing() async {
    if (_disposed) return;
    _searchTimer?.cancel();
    _resetView();
    busy = false;
    notifyListeners();
    try {
      await transport.request('cancel');
    } catch (e) {
      _failure(e, generation);
    }
  }

  Future<void> closeArchive() async {
    if (_disposed) return;
    _openVersion++;
    await operations.cancel();
    if (_disposed) return;
    _searchTimer?.cancel();
    _resetView();
    path = null;
    archiveInfo = null;
    archiveFolderCount = 0;
    isLocal = false;
    archiveLabel = null;
    temporaryArchive = false;
    _back.clear();
    _forward.clear();
    archive = 0;
    entries = 0;
    folder = '';
    search = '';
    folderWindows.clear();
    treeRoot = '';
    expanded.clear();
    busy = false;
    notifyListeners();
    try {
      await transport.request('close');
    } catch (e) {
      _failure(e, generation);
    }
  }

  Future<void> shutdown() async {
    if (!_disposed) dispose();
    await transport.close();
  }

  @override
  void dispose() {
    if (_disposed) return;
    _disposed = true;
    operations.dispose();
    history.dispose();
    generation++;
    _searchTimer?.cancel();
    _selectionTimer?.cancel();
    unawaited(_subscription.cancel());
    unawaited(transport.close());
    super.dispose();
  }

  bool get canExtractSelected =>
      !isLocal &&
      archive != 0 &&
      query != 0 &&
      !busy &&
      error == null &&
      selection.count > 0 &&
      selectionHandle != 0;

  bool get canDeleteSelected =>
      canExtractSelected &&
      archiveCanDelete &&
      !temporaryArchive &&
      !operations.busy &&
      !operations.waitingForPassword;

  BrowserRow? get selectedRow =>
      selection.count == 1 ? rowAt(selection.ranges.single.$1) : null;

  bool get canRenameSelected =>
      canExtractSelected &&
      selectedRow != null &&
      archiveCanRename &&
      !temporaryArchive &&
      !operations.busy &&
      !operations.waitingForPassword;

  Future<void> testArchive() async {
    if (_disposed ||
        isLocal ||
        archive == 0 ||
        busy ||
        operations.busy ||
        operations.waitingForPassword) {
      return;
    }
    await operations.run('test', {'path': path});
  }

  Future<void> deleteSelected() async {
    if (_disposed || !canDeleteSelected) return;
    final source = path!;
    final label = archiveLabel;
    final opening = _openVersion;
    busy = true;
    notifyListeners();
    await operations.run('delete', {
      'archive': archive,
      'query': query,
      'selection': selectionHandle,
    });
    // Rebuild after success, cancellation or failure: native ordinals expire.
    if (!_disposed && opening == _openVersion && path == source) {
      busy = false;
      _travelling = true;
      try {
        await open(source, label: label);
      } finally {
        _travelling = false;
      }
    }
  }

  Future<void> renameSelected(String name) async {
    if (_disposed || !canRenameSelected || name == selectedRow!.name) return;
    final source = path!;
    final label = archiveLabel;
    final parentFolder = folder;
    final opening = _openVersion;
    busy = true;
    notifyListeners();
    await operations.run('rename', {
      'archive': archive,
      'query': query,
      'selection': selectionHandle,
      'name': name,
    });
    // Every rewrite expires native identities, including failed/cancelled tasks.
    if (!_disposed && opening == _openVersion && path == source) {
      busy = false;
      _travelling = true;
      try {
        await open(source, label: label, initialFolder: parentFolder);
      } finally {
        _travelling = false;
      }
    }
  }

  Future<void> extract(
    String destination, {
    required bool all,
    int overwrite = 0,
  }) async {
    if (_disposed) return;
    if (archive == 0 || path == null || (!all && !canExtractSelected)) {
      error = const BrowserFailure(9, 5, 'Selection or archive is not ready');
      notifyListeners();
      return;
    }
    await operations.run(all ? 'extractAll' : 'extractSelected', {
      'path': path,
      'archive': archive,
      'query': query,
      'selection': selectionHandle,
      'destination': destination,
      'overwrite': overwrite,
    });
  }
}

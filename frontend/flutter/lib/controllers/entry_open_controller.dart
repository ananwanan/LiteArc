import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:litearc_binding/litearc_binding.dart';

import '../platform/desktop_adapter.dart';
import 'browser_controller.dart';

/// Opens exactly one native query row. All extraction and probing stay in the
/// existing worker; temporary data remains owned by the native TempFileManager.
class EntryOpenController extends ChangeNotifier {
  EntryOpenController(this.browser, this.platform, this.parent) {
    browser.addListener(_changed);
  }
  final BrowserController browser;
  final DesktopAdapter platform;
  final String parent;
  bool busy = false, _disposed = false;
  // Reuse prepared files when revisiting a nested archive. Native storage is
  // bounded by total bytes; handed-off files expire automatically.
  final _nested = <(String, int), ({String file, String root})>{};
  // Reopen an available handed-off file and renew its retention period.
  // Archive handles prevent reuse after the source is closed/reopened/changed.
  final _external = <(int, int), ({String file, String root})>{};
  void forgetReleased(String root) {
    _external.removeWhere((_, value) => value.root == root);
    _nested.removeWhere((_, value) => value.root == root);
  }

  void _changed() {
    if (_disposed || busy) return;
    _external.removeWhere((key, _) => key.$1 != browser.archive);
    final used = browser.navigationPaths;
    for (final entry in _nested.entries.toList()) {
      if (used.contains(entry.value.file)) continue;
      _nested.remove(entry.key);
      unawaited(_release(entry.value.root));
    }
  }

  Future<void> _release(String root) async {
    try {
      await browser.transport.request('exportControl', {
        'action': 4,
        'path': root,
      });
    } catch (e) {
      if (!_disposed) browser.operations.reportFailure(e);
    }
  }

  Future<void> open(int index) async {
    final row = browser.rowAt(index);
    if (_disposed ||
        busy ||
        browser.busy ||
        browser.operations.busy ||
        browser.operations.waitingForPassword ||
        row == null) {
      return;
    }
    if (row.folder) {
      await browser.navigate(row.path);
      return;
    }
    if (row.type != 1) {
      browser.operations.reportFailure(
        const BrowserFailure(8, 5, 'Only regular files can be opened'),
      );
      return;
    }
    busy = true;
    notifyListeners();
    final generation = browser.generation;
    final source = browser.path!;
    final label = '${browser.archiveLabel} / ${row.path}';
    final key = (source, row.index);
    final externalKey = (browser.archive, row.index);
    bool valid() => !_disposed && generation == browser.generation;
    String? root;
    bool allocating = false;
    try {
      if (_external[externalKey] case final cached?) {
        if (await browser.selectForOpen(index) == 0 || !valid()) return;
        // Native resolution revalidates the private output; never open a
        // cached path after explicit cleanup or replacement by a link.
        List<String>? files;
        try {
          files = (await browser.transport.request('exportControl', {
            'action': 8,
            'path': cached.root,
          })).paths;
        } on BrowserFailure catch (e) {
          _external.remove(externalKey);
          // Background cleanup can retire a cached root between opens.
          if (e.status != 3) rethrow;
        }
        if (!valid()) return;
        if (files != null) {
          if (files.length != 1 || files.single != cached.file) {
            _external.remove(externalKey);
            throw const BrowserFailure(
              8,
              5,
              'Prepared file is no longer available',
            );
          }
          await (platform as DesktopFileOpener).openFile(cached.file);
          if (valid()) browser.operations.dismiss();
          return;
        }
      }
      if (_nested[key] case final cached?) {
        await browser.open(cached.file, label: label, temporary: true);
        return;
      }
      final selection = await browser.selectForOpen(index);
      if (!valid() || selection == 0) return;
      final archive = browser.archive, query = browser.query;
      allocating = true;
      root = (await browser.transport.request('exportControl', {
        'action': 1,
        'path': parent,
      })).paths.single;
      allocating = false;
      if (!valid()) return;
      await browser.operations.run('export', {
        'archive': archive,
        'query': query,
        'selection': selection,
        'destination': root,
      });
      if (!valid() || browser.operations.error != null) return;
      final files = (await browser.transport.request('exportControl', {
        'action': 8,
        'path': root,
      })).paths;
      if (!valid()) return;
      if (files.length != 1) {
        throw const BrowserFailure(8, 5, 'Expected one exported regular file');
      }
      final file = files.single;
      final result = await browser.transport.request('probe', {'path': file});
      if (!valid()) return;
      if (result.classification == 'archive') {
        _nested[key] = (file: file, root: root);
        // Unhanded roots live until engine shutdown, including back/forward.
        root = null;
        browser.operations.dismiss();
        await browser.open(file, label: label, temporary: true);
      } else {
        final opener = platform;
        if (opener is! DesktopFileOpener) {
          throw const BrowserFailure(
            8,
            5,
            'System file opening is unavailable',
          );
        }
        // An external app may read later or keep the file open after we exit.
        await browser.transport.request('exportControl', {
          'action': 3,
          'path': root,
        });
        _external[externalKey] = (file: file, root: root);
        root = null;
        if (valid()) {
          await (opener as DesktopFileOpener).openFile(file);
          if (valid()) browser.operations.dismiss();
        }
      }
    } catch (e) {
      if (valid()) {
        browser.operations.reportFailure(
          e,
          operation: 'export',
          temporaryExportLimit:
              allocating && e is BrowserFailure && e.code == 14,
        );
      }
    } finally {
      if (root != null && !_disposed) {
        try {
          await browser.transport.request('exportControl', {
            'action': 4,
            'path': root,
          });
        } catch (e) {
          if (!_disposed) browser.operations.reportFailure(e);
        }
      }
      busy = false;
      _changed();
      if (!_disposed) notifyListeners();
    }
  }

  @override
  void dispose() {
    _disposed = true;
    browser.removeListener(_changed);
    super.dispose();
  }
}

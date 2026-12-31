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
  // bounded to four roots; externally opened files require explicit release.
  final _nested = <(String, int), ({String file, String root})>{};
  void _changed() {
    if (_disposed || busy) return;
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
    bool valid() => !_disposed && generation == browser.generation;
    String? root;
    try {
      if (_nested[key] case final cached?) {
        await browser.open(cached.file, label: label, temporary: true);
        return;
      }
      final selection = await browser.selectForOpen(index);
      if (!valid() || selection == 0) return;
      final archive = browser.archive, query = browser.query;
      root = (await browser.transport.request('exportControl', {
        'action': 1,
        'path': parent,
      })).paths.single;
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
        root = null;
        if (valid()) {
          await (opener as DesktopFileOpener).openFile(file);
          if (valid()) browser.operations.dismiss();
        }
      }
    } catch (e) {
      if (valid()) browser.operations.reportFailure(e);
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

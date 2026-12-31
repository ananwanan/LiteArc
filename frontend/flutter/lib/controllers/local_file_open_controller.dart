import 'package:flutter/foundation.dart';
import 'package:litearc_binding/litearc_binding.dart';

import '../platform/desktop_adapter.dart';
import 'browser_controller.dart';

/// Opens local paths; native content detection decides whether to enter an archive.
/// No directory IO or archive parsing runs on the UI isolate.
class LocalFileOpenController extends ChangeNotifier {
  LocalFileOpenController(this.browser, this.platform);
  final BrowserController browser;
  final DesktopAdapter platform;
  bool busy = false, _disposed = false;

  Future<void> openPath(String source) async {
    if (busy || _disposed) return;
    if (source.isEmpty) {
      await browser.openDirectory('');
      return;
    }
    busy = true;
    notifyListeners();
    final generation = browser.generation;
    try {
      final result = await browser.transport.request('probe', {
        'path': source,
        'classifyDirectory': true,
      });
      if (_disposed || generation != browser.generation) return;
      if (result.classification == 'directory') {
        await browser.openDirectory(source);
      } else if (result.classification == 'archive') {
        await browser.open(source);
      } else if (platform case final DesktopFileOpener opener) {
        await opener.openFile(source);
      } else {
        throw const BrowserFailure(8, 5, 'System file opening is unavailable');
      }
    } catch (error) {
      if (!_disposed && generation == browser.generation) {
        browser.operations.reportFailure(error);
      }
    } finally {
      busy = false;
      if (!_disposed) notifyListeners();
    }
  }

  @override
  void dispose() {
    _disposed = true;
    super.dispose();
  }
}

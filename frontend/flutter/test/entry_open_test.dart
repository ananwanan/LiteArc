import 'dart:async';

import 'package:flutter_test/flutter_test.dart';
import 'package:flutter/gestures.dart';
import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';
import 'package:litearc/controllers/browser_controller.dart';
import 'package:litearc/controllers/entry_open_controller.dart';
import 'package:litearc/platform/desktop_adapter.dart';
import 'package:litearc/widgets/file_size.dart';
import 'package:litearc/main.dart';
import 'package:litearc_binding/litearc_binding.dart';

import 'support/synthetic_transport.dart';
import 'widget_test.dart' show Picker;

class EntryTransport extends SyntheticTransport {
  EntryTransport({this.nested = false});
  final bool nested;
  final calls = <(String, Map<String, Object?>)>[];
  Completer<BrowserPage>? exportGate;
  bool full = false, expired = false;
  @override
  Future<BrowserPage> request(
    String op, [
    Map<String, Object?> args = const {},
  ]) {
    calls.add((op, Map.of(args)));
    if (op == 'exportControl') {
      if (args['action'] == 8 && expired) {
        expired = false;
        return Future.error(const BrowserFailure(3, 0, 'Export expired'));
      }
      if (args['action'] == 1 && full) {
        return Future.error(const BrowserFailure(6, 14, 'Export slots full'));
      }
      return Future.value(
        BrowserPage(
          paths: [
            args['action'] == 8
                ? '/private/export-0/dir/file.xxx'
                : '/private/export-0',
          ],
        ),
      );
    }
    if (op == 'export' && exportGate != null) return exportGate!.future;
    if (op == 'probe') {
      return Future.value(
        BrowserPage(classification: nested ? 'archive' : 'inputs'),
      );
    }
    return super.request(op, args);
  }
}

class FileOpener extends Picker implements DesktopFileOpener {
  final opened = <String>[];
  bool fail = false;
  @override
  Future<void> openFile(String path) async {
    if (fail) throw StateError('No default application');
    opened.add(path);
  }
}

void main() {
  test('reopening a handed-off file reuses its slot, including after launch failure', () async {
    final t = EntryTransport();
    final c = BrowserController(t);
    await c.open('/outer.tar');
    final opener = FileOpener()..fail = true;
    final e = EntryOpenController(c, opener, '/private');
    await e.open(0);
    expect(c.operations.error, isNotNull);
    opener.fail = false;
    for (var i = 0; i < 6; i++) {
      await e.open(0);
      expect(c.operations.error, isNull);
    }
    expect(opener.opened, hasLength(6));
    expect(t.calls.where((v) => v.$1 == 'export'), hasLength(1));
    expect(
      t.calls.where((v) => v.$1 == 'exportControl' && v.$2['action'] == 1),
      hasLength(1),
    );
    e.forgetReleased('/private/export-0');
    await e.open(0);
    expect(t.calls.where((v) => v.$1 == 'export'), hasLength(2));
    await c.closeArchive();
    await c.open('/replacement.tar');
    await e.open(0);
    expect(t.calls.where((v) => v.$1 == 'export'), hasLength(3));
    e.dispose();
    c.dispose();
  });

  test(
    'automatically cleaned cached file is re-exported on the same double-click',
    () async {
      final t = EntryTransport();
      final c = BrowserController(t);
      await c.open('/outer.tar');
      final opener = FileOpener();
      final e = EntryOpenController(c, opener, '/private');
      await e.open(0);
      t.expired = true;
      await e.open(0);
      expect(c.operations.error, isNull);
      expect(opener.opened, hasLength(2));
      expect(t.calls.where((v) => v.$1 == 'export'), hasLength(2));
      e.dispose();
      c.dispose();
    },
  );

  test('full export storage reports actionable preparation failure and retries after release', () async {
    final t = EntryTransport()..full = true;
    final c = BrowserController(t);
    await c.open('/outer.tar');
    final opener = FileOpener();
    final e = EntryOpenController(c, opener, '/private');
    await e.open(0);
    expect(c.operations.temporaryExportLimit, true);
    expect(c.operations.operation, 'export');
    expect(opener.opened, isEmpty);
    expect(t.calls.where((v) => v.$1 == 'export'), isEmpty);
    t.full = false;
    await e.open(0);
    expect(c.operations.error, isNull);
    expect(c.operations.temporaryExportLimit, false);
    expect(opener.opened, hasLength(1));
    e.dispose();
    c.dispose();
  });

  testWidgets(
    'double-click and keyboard back work after reopening the archive view',
    (tester) async {
      tester.view.physicalSize = const Size(1280, 720);
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      final c = BrowserController(EntryTransport(nested: true));
      await c.open('/outer.zip');
      await tester.pumpWidget(
        LiteArcApp(
          controller: c,
          platform: FileOpener(),
          initialLocale: const Locale('en'),
        ),
      );
      await tester.pumpAndSettle();
      await tester.tap(find.text('file-0.txt'));
      await tester.pump(const Duration(milliseconds: 50));
      await tester.tap(find.text('file-0.txt'));
      await tester.pumpAndSettle();
      expect(c.temporaryArchive, true);
      await tester.sendKeyDownEvent(LogicalKeyboardKey.altLeft);
      await tester.sendKeyEvent(LogicalKeyboardKey.arrowLeft);
      await tester.sendKeyUpEvent(LogicalKeyboardKey.altLeft);
      await tester.pumpAndSettle();
      expect(c.path, '/outer.zip');
      await tester.pumpWidget(const SizedBox());
    },
  );
  testWidgets('mouse side buttons traverse history and respect modal dialogs', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1280, 720);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final c = BrowserController(SyntheticTransport());
    await c.open('/outer.zip');
    await c.navigate('child');
    await tester.pumpWidget(
      LiteArcApp(
        controller: c,
        platform: Picker(),
        initialLocale: const Locale('en'),
      ),
    );
    await tester.pumpAndSettle();
    Future<void> side(int buttons) async {
      final gesture = await tester.createGesture(
        kind: PointerDeviceKind.mouse,
        buttons: buttons,
      );
      await gesture.down(const Offset(500, 400));
      await gesture.up();
      await tester.pumpAndSettle();
    }

    await side(kBackMouseButton);
    expect(c.folder, '');
    await side(kForwardMouseButton);
    expect(c.folder, 'child');
    await tester.tap(find.byTooltip('Task center'));
    await tester.pumpAndSettle();
    await side(kBackMouseButton);
    expect(c.folder, 'child');
    await tester.pumpWidget(const SizedBox());
  });
  test('sizes use desktop units and localized decimals', () {
    expect(formatFileSize(0, 'en'), '0 B');
    expect(formatFileSize(1023, 'en'), '1,023 B');
    expect(formatFileSize(1024, 'en'), '1 KB');
    expect(formatFileSize(1536, 'en'), '1.5 KB');
    expect(formatFileSize(1048576, 'zh-CN'), '1 MB');
    expect(formatFileSize(1073741824, 'en'), '1 GB');
    expect(formatFileSize(1536, 'de'), '1,5 KB');
  });
  test(
    'folder and archive history preserves parent and clears forward branch',
    () async {
      final c = BrowserController(SyntheticTransport());
      await c.open('/outer.zip');
      await c.navigate('folder');
      await c.open(
        '/inner.xxx',
        label: 'outer.zip / folder / inner.xxx',
        temporary: true,
      );
      await c.back();
      expect(c.path, '/outer.zip');
      expect(c.folder, 'folder');
      expect(c.canForward, true);
      await c.back();
      expect(c.folder, '');
      await c.forward();
      expect(c.folder, 'folder');
      await c.navigate('different');
      expect(c.canForward, false);
      await c.closeArchive();
      expect(c.canBack, false);
      c.dispose();
    },
  );
  for (final nested in [false, true]) {
    test(
      'double-click target selects one row and ${nested ? 'opens nested content' : 'hands off to default app'}',
      () async {
        final t = EntryTransport(nested: nested);
        final c = BrowserController(t);
        final opener = FileOpener();
        final opened = <String>[];
        c.onOpened = opened.add;
        await c.open('/outer.zip');
        final e = EntryOpenController(c, opener, '/private');
        c.selectAll(); // a pending debounced selection must not replace our row
        await e.open(3);
        await Future<void>.delayed(const Duration(milliseconds: 100));
        final selected = t.calls.where((v) => v.$1 == 'select');
        expect(selected, hasLength(1));
        expect(selected.single.$2['ranges'], [
          [3, 1],
        ]);
        expect(opened, ['/outer.zip']);
        expect(
          opener.opened,
          nested ? isEmpty : ['/private/export-0/dir/file.xxx'],
        );
        if (nested) {
          expect(c.path, '/private/export-0/dir/file.xxx');
          expect(c.archiveLabel, 'outer.zip / file-3.txt');
          await c.back();
          expect(c.path, '/outer.zip');
          await e.open(3);
          expect(t.calls.where((v) => v.$1 == 'export'), hasLength(1));
          await c.closeArchive();
          await Future<void>.delayed(Duration.zero);
        }
        expect(
          t.calls.any(
            (v) =>
                v.$1 == 'exportControl' && v.$2['action'] == (nested ? 4 : 3),
          ),
          true,
        );
        e.dispose();
        c.dispose();
      },
    );
  }
  test(
    'navigation during preparation cleans output without launching stale file',
    () async {
      final t = EntryTransport()..exportGate = Completer<BrowserPage>();
      final c = BrowserController(t);
      await c.open('/outer.zip');
      final opener = FileOpener();
      final e = EntryOpenController(c, opener, '/private');
      final pending = e.open(0);
      await Future<void>.delayed(Duration.zero);
      await c.navigate('different');
      t.exportGate!.complete(const BrowserPage());
      await pending;
      expect(opener.opened, isEmpty);
      expect(
        t.calls.any((v) => v.$1 == 'exportControl' && v.$2['action'] == 4),
        true,
      );
      e.dispose();
      c.dispose();
    },
  );
  test(
    'default application failure is visible and keeps handed-off data',
    () async {
      final t = EntryTransport();
      final c = BrowserController(t);
      await c.open('/outer.zip');
      final e = EntryOpenController(c, FileOpener()..fail = true, '/private');
      await e.open(0);
      expect(c.operations.error, isNotNull);
      expect(
        t.calls.any((v) => v.$1 == 'exportControl' && v.$2['action'] == 4),
        false,
      );
      e.dispose();
      c.dispose();
    },
  );
}

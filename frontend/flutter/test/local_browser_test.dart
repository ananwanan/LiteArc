import 'dart:io';

import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:litearc_binding/litearc_binding.dart';
import 'package:litearc/controllers/browser_controller.dart';
import 'package:litearc/controllers/local_file_open_controller.dart';
import 'package:litearc/main.dart';
import 'package:path/path.dart' as path;

import 'support/synthetic_transport.dart';
import 'widget_test.dart' show Picker;

final root = path.join(
  Directory.systemTemp.path,
  'litearc-synthetic-directory',
);

class DirectoryTransport extends SyntheticTransport {
  bool local = false;
  String current = '';
  String search = '';
  final localCalls = <String>[];
  @override
  Future<BrowserPage> request(
    String op, [
    Map<String, Object?> args = const {},
  ]) async {
    localCalls.add(op);
    if (op == 'directory') {
      local = true;
      current = args['folder'] as String? ?? '';
      search = args['search'] as String? ?? '';
      if (current.endsWith('missing')) {
        throw const BrowserFailure(8, 1, 'Missing directory');
      }
      return BrowserPage(query: ++query, total: rows.length);
    }
    if (op == 'directoryPage') {
      return BrowserPage(query: query, total: rows.length, rows: rows);
    }
    if (op == 'probe') return const BrowserPage(classification: 'archive');
    if (op == 'open') local = false;
    return super.request(op, args);
  }

  List<BrowserRow> get rows {
    final names = current == root
        ? ['sub', 'archive.dat']
        : current.isEmpty
        ? [root]
        : ['child.txt'];
    return [
      for (var i = 0; i < names.length; i++)
        if (names[i].contains(search))
          BrowserRow(
            identity: i + 1,
            index: -1,
            name: names[i],
            path: current.isEmpty ? names[i] : path.join(current, names[i]),
            folder: names[i] == 'sub' || current.isEmpty,
            type: names[i] == 'sub' || current.isEmpty ? 2 : 1,
            flags: 1,
            size: 3,
            modified: 0,
          ),
    ];
  }
}

void main() {
  test('local selection never authorizes archive extraction and errors invalidate rows', () async {
    final transport = DirectoryTransport();
    final c = BrowserController(transport);
    await c.openDirectory(root);
    c.selectAll();
    await Future<void>.delayed(const Duration(milliseconds: 100));
    expect(c.selection.count, 2);
    expect(c.canExtractSelected, isFalse);
    expect(transport.localCalls, isNot(contains('select')));
    await c.openDirectory(path.join(root, 'missing'));
    expect(c.error?.code, 1);
    expect(c.total, 0);
    expect(c.selection.count, 0);
    expect(c.cachedRows, 0);
    await c.shutdown();
  });
  test('local archive opening uses content probe and navigation returns to the directory', () async {
    final transport = DirectoryTransport();
    final c = BrowserController(transport);
    final opener = LocalFileOpenController(c, Picker());
    await c.openDirectory(root);
    await opener.openPath(path.join(root, 'archive.dat'));
    expect(transport.localCalls, contains('probe'));
    expect(c.isLocal, isFalse);
    await c.back();
    expect(c.isLocal, isTrue);
    expect(c.path, root);
    await c.forward();
    expect(c.isLocal, isFalse);
    opener.dispose();
    await c.shutdown();
  });
  testWidgets(
    'local folder double-click, Enter, address entry and archive return',
    (tester) async {
      tester.view.physicalSize = const Size(1280, 720);
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      final c = BrowserController(DirectoryTransport());
      await c.openDirectory(root);
      await tester.pumpWidget(
        LiteArcApp(
          controller: c,
          platform: Picker(),
          initialLocale: const Locale('en'),
        ),
      );
      await tester.pumpAndSettle();
      await tester.tap(find.text('sub'));
      await tester.pump(const Duration(milliseconds: 50));
      await tester.tap(find.text('sub'));
      await tester.pumpAndSettle();
      expect(c.path, path.join(root, 'sub'));
      await tester.tap(find.byTooltip('Up one level'));
      await tester.pumpAndSettle();
      expect(c.path, root);
      await tester.tap(find.text('archive.dat'));
      await tester.pump(const Duration(milliseconds: 350));
      await tester.sendKeyEvent(LogicalKeyboardKey.enter);
      await tester.pumpAndSettle();
      expect(c.isLocal, isFalse);
      await c.back();
      await tester.pumpAndSettle();
      expect(c.isLocal, isTrue);
      expect(c.path, root);
      await tester.enterText(find.byKey(const Key('browser-location')), '');
      await tester.testTextInput.receiveAction(TextInputAction.done);
      await tester.pumpAndSettle();
      expect(c.path, '');
      expect(c.isLocal, isTrue);
      expect(tester.takeException(), isNull);
      await tester.pumpWidget(const SizedBox());
    },
  );
}

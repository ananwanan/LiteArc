import 'dart:async';
import 'dart:io';

import 'package:material_ui/material_ui.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:litearc/controllers/browser_controller.dart';
import 'package:litearc/l10n/app_localizations.dart';
import 'package:litearc/widgets/folder_tree.dart';
import 'package:litearc_binding/litearc_binding.dart';

import 'support/synthetic_transport.dart';

class NestedTransport extends SyntheticTransport {
  final folderCalls = <String>[];
  Completer<BrowserPage>? delayedFolders;
  bool hideRootChild = false;

  @override
  Future<BrowserPage> request(
    String op, [
    Map<String, Object?> args = const {},
  ]) async {
    if (op == 'query') return BrowserPage(archive: 1, query: ++query);
    if (op != 'folders') return super.request(op, args);
    final folder = args['folder'] as String;
    folderCalls.add(folder);
    if (delayedFolders case final gate?) {
      delayedFolders = null;
      return gate.future;
    }
    if (hideRootChild && folder.isEmpty) {
      return const BrowserPage(archive: 1, total: 200);
    }
    final depth = folder.isEmpty ? 0 : folder.split('/').length;
    final name = '${depth + 1}';
    return BrowserPage(
      archive: 1,
      total: 1,
      rows: [
        BrowserRow(
          identity: depth + 1,
          index: -1,
          name: name,
          path: folder.isEmpty ? name : '$folder/$name',
          folder: true,
          type: 2,
          flags: 0,
          size: 0,
          modified: 0,
        ),
      ],
    );
  }
}

void main() {
  final library = Platform.environment['LITEARC_TEST_LIBRARY'];
  final fixture = Platform.environment['LITEARC_TEST_TREE_ARCHIVE'];
  test(
    'real ZIP navigation reveals implicit ancestors through the C ABI',
    () async {
      final c = BrowserController(await BrowserClient.start(library: library));
      addTearDown(c.shutdown);
      await c.open(fixture!);
      for (final path in ['1', '1/2', '1/2/3', '1/2/3/4']) {
        await c.navigate(path);
        expect(c.error, isNull);
        expect(c.treeRoot, '');
        expect(c.expanded, contains(path));
        expect(
          c.folderWindows[BrowserController.parent(path)]!.rows.any(
            (row) => row.path == path,
          ),
          true,
        );
      }
      expect(c.folderWindows[c.folder]!.rows.single.name, '5');
      await c.back();
      await c.forward();
      expect(c.folder, '1/2/3/4');
      expect(c.error, isNull);
    },
    skip: library == null || fixture == null
        ? 'Set LITEARC_TEST_LIBRARY and LITEARC_TEST_TREE_ARCHIVE (1/2/3/4/5)'
        : false,
  );

  testWidgets('navigation reveals and selects the nested folder in the tree', (
    tester,
  ) async {
    final transport = NestedTransport();
    final c = BrowserController(transport);
    addTearDown(c.shutdown);
    await c.open('synthetic');
    await tester.pumpWidget(
      MaterialApp(
        localizationsDelegates: AppLocalizations.localizationsDelegates,
        supportedLocales: AppLocalizations.supportedLocales,
        home: Scaffold(
          body: ListenableBuilder(
            listenable: c,
            builder: (context, _) => FolderTree(c),
          ),
        ),
      ),
    );
    for (final path in ['1', '1/2', '1/2/3', '1/2/3/4']) {
      await c.navigate(path);
      await tester.pumpAndSettle();
    }
    for (final name in ['1', '2', '3', '4', '5']) {
      expect(find.text(name), findsOneWidget);
    }
    expect(
      find.byWidgetPredicate(
        (widget) => widget is Semantics && widget.properties.selected == true,
      ),
      findsOneWidget,
    );
    await c.back();
    expect(c.folder, '1/2/3');
    await c.forward();
    expect(c.folder, '1/2/3/4');
    await c.navigate('');
    expect(c.treeRoot, '');
    expect(c.folderWindows.containsKey(''), true);
  });

  test(
    'restored deep locations keep a bounded connected tree branch',
    () async {
      final c = BrowserController(NestedTransport());
      addTearDown(c.shutdown);
      final deep = List.generate(20, (i) => '${i + 1}').join('/');
      await c.open('synthetic', initialFolder: deep);
      expect(c.folderWindows.length, BrowserController.maxFolderWindows);
      expect(c.expanded.length, lessThanOrEqualTo(8));
      expect(c.treeRoot, List.generate(13, (i) => '${i + 1}').join('/'));
      expect(c.folderWindows.containsKey(deep), true);
      await c.navigate('1/2');
      expect(c.treeRoot, '');
      expect(c.folderWindows.keys, containsAll(['', '1', '1/2']));
    },
  );

  test(
    'child outside a sibling page focuses its subtree without scanning',
    () async {
      final t = NestedTransport()..hideRootChild = true;
      final c = BrowserController(t);
      addTearDown(c.shutdown);
      await c.open('synthetic', initialFolder: '1/2');
      expect(c.treeRoot, '1');
      expect(t.folderCalls, ['', '1', '1/2']);
    },
  );

  test('cancelled expansion is retried during navigation', () async {
    final t = NestedTransport();
    final c = BrowserController(t);
    addTearDown(c.shutdown);
    await c.open('synthetic');
    final gate = Completer<BrowserPage>();
    t.delayedFolders = gate;
    final expanding = c.expand('1');
    final navigating = c.navigate('1/2');
    gate.completeError(const BrowserFailure(9, 12, 'Superseded'));
    await expanding;
    await navigating;
    expect(c.error, isNull);
    expect(c.folderWindows['1']?.rows.single.path, '1/2');
    expect(c.expanded, containsAll(['1', '1/2']));
  });

  test('late tree results cannot replace the next archive tree', () async {
    final t = NestedTransport();
    final c = BrowserController(t);
    addTearDown(c.shutdown);
    await c.open('first');
    final gate = Completer<BrowserPage>();
    t.delayedFolders = gate;
    final expanding = c.expand('obsolete');
    await c.open('second');
    gate.complete(const BrowserPage(archive: 1));
    await expanding;
    expect(c.folderWindows.containsKey('obsolete'), false);
    expect(c.treeRoot, '');
  });
}

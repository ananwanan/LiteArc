import 'dart:async';

import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:litearc/controllers/browser_controller.dart';
import 'package:litearc/main.dart';
import 'package:litearc/widgets/rename_entry_dialog.dart';
import 'package:litearc_binding/litearc_binding.dart';

import 'operation_test.dart' show OperationPicker, OperationTransport;

void selectOne(BrowserController c) {
  c.archiveCanRename = true;
  c.selection.replace(0, 1);
  c.selectionHandle = 7;
}

void main() {
  for (final failure in [null, 11, 12, 9]) {
    test(
      'rename refreshes identities and retains parent on $failure',
      () async {
        final t = OperationTransport();
        final c = BrowserController(t);
        await c.open('archive.zip', initialFolder: 'parent');
        selectOne(c);
        final done = Completer<BrowserPage>();
        t.operation = (_, _) => done.future;
        final running = c.renameSelected('新名称🐈.txt');
        expect(c.busy, isTrue);
        expect(c.canRenameSelected, isFalse);
        final call = t.calls.lastWhere((call) => call.$1 == 'rename');
        expect(call.$2['selection'], 7);
        expect(call.$2['name'], '新名称🐈.txt');
        final query = c.query;
        await c.navigate('elsewhere');
        c.setSearch('elsewhere');
        await c.setSort(2);
        expect(c.folder, 'parent');
        expect(c.search, isEmpty);
        expect(c.query, query);
        if (failure == null) {
          t.events.add(const TaskProgress('rename', 5, 2, 20, taskId: 44));
          done.complete(const BrowserPage());
        } else {
          done.completeError(BrowserFailure(8, failure, 'Rename failed'));
        }
        await running;
        expect(c.folder, 'parent');
        expect(c.selection.count, 0);
        expect(c.selectionHandle, 0);
        expect(c.query, isNot(query));
        expect(c.operations.operation, 'rename');
        expect(c.operations.error?.code, failure);
        expect(c.operations.waitingForPassword, isFalse);
        expect(c.busy, isFalse);
        if (failure == null) expect(c.history.tasks[44]?.operation, 'rename');
        c.dispose();
        await t.events.close();
      },
    );
  }

  test(
    'rename requires one ready row in an editable persistent archive',
    () async {
      final t = OperationTransport();
      final c = BrowserController(t);
      await c.open('archive.zip');
      selectOne(c);
      c.archiveCanRename = false;
      expect(c.canRenameSelected, isFalse);
      c.archiveCanRename = true;
      c.selection.replace(0, 2);
      expect(c.canRenameSelected, isFalse);
      c.selection.replace(0, 1);
      c.selectionHandle = 0;
      expect(c.canRenameSelected, isFalse);
      c.selectionHandle = 7;
      c.temporaryArchive = true;
      await c.renameSelected('new.txt');
      expect(t.calls.where((call) => call.$1 == 'rename'), isEmpty);
      c.temporaryArchive = false;
      await c.renameSelected(c.selectedRow!.name);
      expect(t.calls.where((call) => call.$1 == 'rename'), isEmpty);
      c.dispose();
      await t.events.close();
    },
  );

  for (final keyboard in [true, false]) {
    testWidgets(
      'rename via ${keyboard ? 'F2' : 'menu'} validates and submits',
      (tester) async {
        tester.view.physicalSize = const Size(1280, 800);
        tester.view.devicePixelRatio = 1;
        addTearDown(tester.view.resetPhysicalSize);
        addTearDown(tester.view.resetDevicePixelRatio);
        final t = OperationTransport();
        final c = BrowserController(t);
        await c.open('archive.zip');
        selectOne(c);
        await tester.pumpWidget(
          LiteArcApp(
            controller: c,
            platform: OperationPicker(),
            initialLocale: const Locale('en'),
          ),
        );
        await tester.pumpAndSettle();
        if (keyboard) {
          await tester.sendKeyEvent(LogicalKeyboardKey.f2);
        } else {
          await tester.tap(find.text('Commands'));
          await tester.pumpAndSettle();
          await tester.tap(find.widgetWithText(MenuItemButton, 'Rename'));
        }
        await tester.pumpAndSettle();
        expect(find.byType(RenameEntryDialog), findsOneWidget);
        final field = find.byKey(const Key('rename-entry-name'));
        final editing = tester.widget<TextField>(field).controller!;
        expect(editing.text, 'file-0.txt');
        expect(editing.selection.textInside(editing.text), 'file-0');
        for (final invalid in ['', '.', '..', '../escape', r'folder\child']) {
          await tester.enterText(field, invalid);
          await tester.pump();
          expect(
            tester
                .widget<FilledButton>(
                  find.widgetWithText(FilledButton, 'Rename'),
                )
                .onPressed,
            isNull,
          );
        }
        await tester.enterText(field, '重命名.txt');
        await tester.pump();
        await tester.tap(find.widgetWithText(FilledButton, 'Rename'));
        await tester.pumpAndSettle();
        expect(
          t.calls.where((call) => call.$1 == 'rename').single.$2['name'],
          '重命名.txt',
        );
        expect(c.selection.count, 0);
        expect(find.byType(RenameEntryDialog), findsNothing);
        await tester.pumpWidget(const SizedBox());
        c.dispose();
        await t.events.close();
      },
    );
  }

  testWidgets('renaming rejects a selection changed while the dialog is open', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1280, 800);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final t = OperationTransport();
    final c = BrowserController(t);
    await c.open('archive.zip');
    selectOne(c);
    await tester.pumpWidget(
      LiteArcApp(
        controller: c,
        platform: OperationPicker(),
        initialLocale: const Locale('en'),
      ),
    );
    await tester.pumpAndSettle();
    await tester.sendKeyEvent(LogicalKeyboardKey.f2);
    await tester.pumpAndSettle();
    await tester.enterText(
      find.byKey(const Key('rename-entry-name')),
      'new.txt',
    );
    await c.navigate('parent');
    await tester.pumpAndSettle();
    await tester.tap(find.widgetWithText(FilledButton, 'Rename'));
    await tester.pumpAndSettle();
    expect(t.calls.where((call) => call.$1 == 'rename'), isEmpty);
    expect(c.operations.error?.status, 9);
    await tester.pumpWidget(const SizedBox());
    c.dispose();
    await t.events.close();
  });
}

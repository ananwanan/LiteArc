import 'dart:async';

import 'package:material_ui/material_ui.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:litearc/controllers/browser_controller.dart';
import 'package:litearc/main.dart';

import 'operation_test.dart' show OperationPicker, OperationTransport;

class DelayedDirectoryPicker extends OperationPicker {
  final directory = Completer<String?>();
  @override
  Future<String?> chooseDirectory() => directory.future;
}

void main() {
  testWidgets('page extraction submits the selected overwrite option', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1280, 720);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final transport = OperationTransport();
    final controller = BrowserController(transport);
    await controller.open('synthetic');
    await tester.pumpWidget(
      LiteArcApp(
        controller: controller,
        platform: OperationPicker(),
        initialLocale: const Locale('en'),
      ),
    );
    await tester.pumpAndSettle();
    await tester.tap(find.text('Extract all'));
    await tester.pumpAndSettle();
    await tester.tap(find.byType(DropdownButtonFormField<int>));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Rename').last);
    await tester.pumpAndSettle();
    await tester.tap(find.widgetWithText(FilledButton, 'Extract'));
    await tester.pumpAndSettle();
    final calls = transport.calls.where((call) => call.$1 == 'extractAll');
    expect(calls, hasLength(1));
    expect(calls.single.$2['path'], 'synthetic');
    expect(calls.single.$2['destination'], 'directory-input');
    expect(calls.single.$2['overwrite'], 3);
    await tester.pumpWidget(const SizedBox());
  });

  for (final duringPicker in [true, false]) {
    testWidgets(
      'page refuses stale extraction after ${duringPicker ? 'directory picker' : 'options dialog'}',
      (tester) async {
        tester.view.physicalSize = const Size(1280, 720);
        tester.view.devicePixelRatio = 1;
        addTearDown(tester.view.resetPhysicalSize);
        addTearDown(tester.view.resetDevicePixelRatio);
        final transport = OperationTransport();
        final controller = BrowserController(transport);
        final picker = DelayedDirectoryPicker();
        await controller.open('synthetic');
        await tester.pumpWidget(
          LiteArcApp(
            controller: controller,
            platform: picker,
            initialLocale: const Locale('en'),
          ),
        );
        await tester.pumpAndSettle();
        await tester.tap(find.text('Extract all'));
        await tester.pumpAndSettle();
        if (!duringPicker) {
          picker.directory.complete('directory-input');
          await tester.pumpAndSettle();
          expect(find.byType(AlertDialog), findsOneWidget);
        }
        await controller.navigate('empty');
        await tester.pumpAndSettle();
        if (duringPicker) {
          picker.directory.complete('directory-input');
        } else {
          await tester.tap(find.widgetWithText(FilledButton, 'Extract'));
        }
        await tester.pumpAndSettle();
        expect(
          transport.calls.where(
            (call) => call.$1 == 'extractAll' || call.$1 == 'extractSelected',
          ),
          isEmpty,
        );
        expect(controller.operations.error?.status, 9);
        expect(find.byType(AlertDialog), findsNothing);
        await tester.pumpWidget(const SizedBox());
      },
    );
  }
}

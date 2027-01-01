import 'package:material_ui/material_ui.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:litearc/controllers/browser_controller.dart';
import 'package:litearc/main.dart';
import 'package:litearc/widgets/folder_tree.dart';

import 'support/synthetic_transport.dart';
import 'widget_test.dart' show Picker;

void main() {
  testWidgets('desktop menus preserve selection and disable planned commands', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1280, 720);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final transport = SyntheticTransport(count: 30);
    final controller = BrowserController(transport);
    await controller.open('synthetic');
    await tester.pumpWidget(
      LiteArcApp(
        controller: controller,
        platform: Picker(),
        initialLocale: const Locale('en'),
      ),
    );
    await tester.pumpAndSettle();

    await tester.tap(find.text('Commands'));
    await tester.pumpAndSettle();
    final delete = tester.widget<MenuItemButton>(
      find.widgetWithText(MenuItemButton, 'Delete'),
    );
    expect(delete.onPressed, isNull);
    expect(
      tester
          .widget<MenuItemButton>(find.widgetWithText(MenuItemButton, 'Rename'))
          .onPressed,
      isNull,
    );
    expect(
      tester
          .widget<MenuItemButton>(
            find.widgetWithText(MenuItemButton, 'Extract selected'),
          )
          .onPressed,
      isNull,
    );
    await tester.tap(find.widgetWithText(MenuItemButton, 'Select all'));
    await tester.pumpAndSettle();
    expect(controller.selection.count, 30);
    await tester.tap(find.text('Commands'));
    await tester.pumpAndSettle();
    expect(
      tester
          .widget<MenuItemButton>(
            find.widgetWithText(MenuItemButton, 'Extract selected'),
          )
          .onPressed,
      isNotNull,
    );
    await tester.tap(find.widgetWithText(MenuItemButton, 'Find'));
    await tester.pumpAndSettle();
    expect(
      tester
          .widget<TextField>(find.byKey(const Key('archive-search')))
          .focusNode!
          .hasFocus,
      isTrue,
    );
    expect(transport.requests, isNot(contains('delete')));

    await tester.ensureVisible(find.text('Settings'));
    await tester.pumpAndSettle();
    await tester.tap(find.text('Settings'));
    await tester.pumpAndSettle();
    await tester.tap(find.widgetWithText(MenuItemButton, 'Folders'));
    await tester.pumpAndSettle();
    expect(find.byType(FolderTree), findsNothing);
    expect(controller.selection.count, 30);
    await tester.pumpWidget(const SizedBox());
  });

  for (final scale in [1.0, 1.25, 1.5, 2.0]) {
    testWidgets('compact desktop at 720px and $scale text scale', (
      tester,
    ) async {
      tester.view.physicalSize = const Size(720, 640);
      tester.view.devicePixelRatio = 1;
      tester.platformDispatcher.textScaleFactorTestValue = scale;
      addTearDown(tester.view.resetPhysicalSize);
      addTearDown(tester.view.resetDevicePixelRatio);
      addTearDown(tester.platformDispatcher.clearTextScaleFactorTestValue);
      final controller = BrowserController(SyntheticTransport(count: 30));
      await controller.open('synthetic');
      await tester.pumpWidget(
        LiteArcApp(
          controller: controller,
          platform: Picker(),
          initialLocale: const Locale('en'),
        ),
      );
      await tester.pumpAndSettle();
      expect(tester.takeException(), isNull);
      await tester.ensureVisible(find.text('Settings'));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Settings'));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Theme'));
      await tester.pumpAndSettle();
      await tester.tap(find.text('Dark'));
      await tester.pumpAndSettle();
      expect(
        Theme.of(tester.element(find.byType(FolderTree))).brightness,
        Brightness.dark,
      );
      expect(tester.takeException(), isNull);
      await tester.pumpWidget(const SizedBox());
    });
  }
}

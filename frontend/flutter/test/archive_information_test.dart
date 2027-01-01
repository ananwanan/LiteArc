import 'package:flutter_test/flutter_test.dart';
import 'package:litearc/controllers/browser_controller.dart';
import 'package:litearc/main.dart';
import 'package:litearc_binding/litearc_binding.dart';
import 'package:material_ui/material_ui.dart';

import 'operation_test.dart' show OperationPicker;
import 'support/synthetic_transport.dart';

class InformationTransport extends SyntheticTransport {
  InformationTransport({this.details}) : super(count: 17);
  final ArchiveDetails? details;

  @override
  Future<BrowserPage> request(
    String operation, [
    Map<String, Object?> args = const {},
  ]) async {
    if (operation == 'open') {
      return BrowserPage(
        archive: 1,
        entryCount: 17,
        folderCount: 4,
        archiveInfo: details,
      );
    }
    return super.request(operation, args);
  }
}

void main() {
  testWidgets('Information shows the whole archive, independent of current folder', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1400, 900);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final transport = InformationTransport(
      details: const ArchiveDetails(
        formatName: 'ZIP 2.0',
        encrypted: false,
        fileCount: 15,
        archiveBytes: 2048,
        unpackedBytes: 8192,
      ),
    );
    final controller = BrowserController(transport);
    await controller.open('misleading.bin');
    await controller.navigate('empty');
    expect(controller.total, 0);
    await tester.pumpWidget(
      LiteArcApp(
        controller: controller,
        platform: OperationPicker(),
        initialLocale: const Locale('en'),
      ),
    );
    await tester.pumpAndSettle();
    final requests = transport.requests.length;
    await tester.tap(find.widgetWithText(TextButton, 'Information'));
    await tester.pumpAndSettle();
    expect(find.text('Archive information'), findsOneWidget);
    expect(find.text('Open-source components'), findsNothing);
    expect(find.widgetWithText(SelectableText, 'misleading.bin'), findsOneWidget);
    expect(find.widgetWithText(SelectableText, 'ZIP 2.0'), findsOneWidget);
    expect(find.widgetWithText(SelectableText, '2 KB (2,048 B)'), findsOneWidget);
    expect(find.widgetWithText(SelectableText, '8 KB (8,192 B)'), findsOneWidget);
    expect(find.widgetWithText(SelectableText, '17'), findsOneWidget);
    expect(find.widgetWithText(SelectableText, '15'), findsOneWidget);
    expect(find.widgetWithText(SelectableText, '4'), findsOneWidget);
    expect(find.widgetWithText(SelectableText, 'No'), findsOneWidget);
    expect(transport.requests.length, requests);
    await tester.tap(find.widgetWithText(TextButton, 'Close'));
    await tester.pumpAndSettle();
    await controller.closeArchive();
    await tester.pumpAndSettle();
    expect(controller.archiveInfo, isNull);
    expect(
      tester.widget<TextButton>(find.widgetWithText(TextButton, 'Information')).onPressed,
      isNull,
    );
    await tester.pumpWidget(const SizedBox());
    controller.dispose();
  });

  testWidgets('Information reports unavailable values and is disabled for local browsing', (
    tester,
  ) async {
    tester.view.physicalSize = const Size(1400, 900);
    tester.view.devicePixelRatio = 1;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);
    final controller = BrowserController(InformationTransport());
    await controller.open('legacy.bin');
    await tester.pumpWidget(
      LiteArcApp(
        controller: controller,
        platform: OperationPicker(),
        initialLocale: const Locale('en'),
      ),
    );
    await tester.pumpAndSettle();
    await tester.tap(find.widgetWithText(TextButton, 'Information'));
    await tester.pumpAndSettle();
    expect(find.widgetWithText(SelectableText, 'Unavailable'), findsWidgets);
    expect(find.widgetWithText(SelectableText, 'No'), findsNothing);
    await tester.tap(find.widgetWithText(TextButton, 'Close'));
    await tester.pumpAndSettle();
    await controller.openDirectory('local');
    await tester.pumpAndSettle();
    expect(
      tester.widget<TextButton>(find.widgetWithText(TextButton, 'Information')).onPressed,
      isNull,
    );
    await tester.pumpWidget(const SizedBox());
    controller.dispose();
  });
}

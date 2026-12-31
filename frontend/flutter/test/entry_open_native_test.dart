import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:litearc/controllers/browser_controller.dart';
import 'package:litearc/controllers/entry_open_controller.dart';
import 'package:litearc_binding/litearc_binding.dart';

import 'entry_open_test.dart' show FileOpener;

void main() {
  final library = Platform.environment['LITEARC_TEST_LIBRARY'];
  final fixture = Platform.environment['LITEARC_TEST_NESTED_ARCHIVE'];
  test(
    'real C ABI opens renamed nested ZIP and resolves deep Unicode text file',
    () async {
      final temp = await Directory.systemTemp.createTemp('litearc-entry-open-');
      final client = await BrowserClient.start(library: library);
      final c = BrowserController(client);
      final opener = FileOpener();
      final entry = EntryOpenController(c, opener, temp.path);
      try {
        await c.open(fixture!);
        expect(c.error, isNull);
        await c.navigate('folder');
        final inner = List.generate(
          c.total,
          c.rowAt,
        ).indexWhere((row) => row?.name == '内部.dat');
        expect(inner, greaterThanOrEqualTo(0));
        await entry.open(inner);
        expect(c.operations.error, isNull);
        expect(c.error, isNull);
        expect(c.temporaryArchive, true);
        expect(c.rowAt(0)?.name, 'inside.txt');
        expect(opener.opened, isEmpty);
        await c.back();
        expect(c.path, fixture);
        expect(c.folder, 'folder');
        final text = List.generate(
          c.total,
          c.rowAt,
        ).indexWhere((row) => row?.name == '说明.txt');
        await entry.open(text);
        expect(c.operations.error, isNull);
        expect(opener.opened, hasLength(1));
        expect(
          await File(opener.opened.single).readAsString(),
          'LiteArc default application test.\n',
        );
        await c.forward();
        expect(c.rowAt(0)?.name, 'inside.txt');
        final retained = await client.request('exportControl', {
          'action': 7,
          'path': temp.path,
        });
        expect(retained.paths, hasLength(1));
        await client.request('exportControl', {
          'action': 4,
          'path': retained.paths.single,
        });
        await c.closeArchive();
      } finally {
        entry.dispose();
        await c.shutdown();
        await temp.delete(recursive: true);
      }
    },
    skip: library == null || fixture == null
        ? 'Set native library and nested archive fixture'
        : false,
  );
}

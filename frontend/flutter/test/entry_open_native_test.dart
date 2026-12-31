import 'dart:io';
import 'dart:convert';

import 'package:flutter_test/flutter_test.dart';
import 'package:litearc/controllers/browser_controller.dart';
import 'package:litearc/controllers/entry_open_controller.dart';
import 'package:litearc_binding/litearc_binding.dart';

import 'entry_open_test.dart' show FileOpener;

void main() {
  final library = Platform.environment['LITEARC_TEST_LIBRARY'];
  final fixture = Platform.environment['LITEARC_TEST_NESTED_ARCHIVE'];
  final tarInputs = Platform.environment['LITEARC_TEST_TAR_ARCHIVES'];
  test(
    'real TAR entry opening reuses outputs and admits more than four distinct exports',
    () async {
      final archives = (jsonDecode(tarInputs!) as List).cast<String>();
      final temp = await Directory.systemTemp.createTemp('litearc-tar-open-');
      final client = await BrowserClient.start(library: library);
      final c = BrowserController(client);
      final opener = FileOpener();
      final entry = EntryOpenController(c, opener, temp.path);
      final retained = <String>[];
      try {
        for (final archive in archives) {
          await c.open(archive);
          expect(c.error, isNull);
          expect(c.total, 2);
          for (var index = 0; index < 2; index++) {
            final row = c.rowAt(index)!;
            for (var repeat = 0; repeat < 6; repeat++) {
              await entry.open(index);
              expect(
                c.operations.error,
                isNull,
                reason: '$archive / ${row.name} attempt $repeat',
              );
            }
            final opened = File(opener.opened.last);
            // Fixtures keep the two original files beside their TARs. Compare
            // bounded chunks, including real large photos supplied for diagnosis.
            final original = File('${File(archive).parent.path}/${row.name}');
            expect(await opened.length(), await original.length());
            final actual = await opened.open();
            final expected = await original.open();
            try {
              while (true) {
                final chunk = await expected.read(64 * 1024);
                if (chunk.isEmpty) break;
                expect(await actual.read(chunk.length), chunk);
              }
            } finally {
              await actual.close();
              await expected.close();
            }
          }
        }
        retained.addAll(
          (await client.request('exportControl', {
            'action': 7,
            'path': temp.path,
          })).paths,
        );
        expect(retained, hasLength(4));
        expect(opener.opened, hasLength(24));
        // Reopening the source establishes a new archive identity. It must not
        // silently reuse an output belonging to the earlier source snapshot.
        await c.open(archives.first);
        await entry.open(0);
        expect(c.operations.error, isNull);
        expect(c.operations.temporaryExportLimit, false);
        expect(opener.opened, hasLength(25));
        for (final root in retained) {
          await client.request('exportControl', {'action': 4, 'path': root});
          entry.forgetReleased(root);
        }
        final deadline = DateTime.now().add(const Duration(seconds: 5));
        while (await Future.wait(
          retained.map((root) => Directory(root).exists()),
        ).then((v) => v.any((exists) => exists))) {
          expect(
            DateTime.now().isBefore(deadline),
            true,
            reason: 'Native output cleanup timed out',
          );
          await Future<void>.delayed(const Duration(milliseconds: 20));
        }
        await entry.open(0);
        expect(c.operations.error, isNull);
        expect(c.operations.temporaryExportLimit, false);
        expect(opener.opened, hasLength(26));
      } finally {
        entry.dispose();
        await c.shutdown();
        await temp.delete(recursive: true);
      }
    },
    skip: library == null || tarInputs == null
        ? 'Set native library and two TAR fixture paths as JSON'
        : false,
  );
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

import 'dart:io';

import 'package:litearc_binding/litearc_binding.dart';
import 'package:path/path.dart' as path;
import 'package:test/test.dart';

void main() {
  final library = Platform.environment['LITEARC_TEST_LIBRARY'];
  group(
    'native local directory browsing',
    () {
      late Directory fixture;
      late BrowserClient client;
      setUp(() async {
        fixture = await Directory.systemTemp.createTemp('litearc-directory-');
        await Directory(path.join(fixture.path, '子目录🐈')).create();
        await File(path.join(fixture.path, '子目录🐈', 'hidden-from-parent.txt'))
            .writeAsString('inside');
        await File(path.join(fixture.path, 'CAFÉ.txt')).writeAsString('abc');
        for (var i = 0; i < 300; i++) {
          await File(path.join(fixture.path, 'file-$i.txt'))
              .writeAsString('$i');
        }
        client = await BrowserClient.start(library: library);
      });
      tearDown(() async {
        await client.close();
        await fixture.delete(recursive: true);
      });
      test('roots, immediate children, paging, selection isolation and Unicode search', () async {
        final roots = await client.request('directory');
        final disks = await client.request('directoryPage', {
          'query': roots.query,
          'offset': 0,
        });
        expect(disks.rows, isNotEmpty);
        expect(
          disks.rows.every((r) => r.folder && path.isAbsolute(r.path)),
          isTrue,
        );
        final directory = await client.request('directory', {
          'folder': fixture.path,
        });
        expect(directory.total, 302);
        expect(directory.archive, 0);
        final first = await client.request('directoryPage', {
          'query': directory.query,
          'offset': 0,
        });
        final second = await client.request('directoryPage', {
          'query': directory.query,
          'offset': 128,
        });
        expect(first.rows.length, 128);
        expect(second.rows.length, 128);
        expect(first.rows.first.name, '子目录🐈');
        expect(
          first.rows.every((r) => r.index == -1 && path.isAbsolute(r.path)),
          isTrue,
        );
        expect(
          first.rows
              .map((r) => r.identity)
              .toSet()
              .intersection(second.rows.map((r) => r.identity).toSet()),
          isEmpty,
        );
        await expectLater(
          client.request('select', {'query': directory.query, 'all': true}),
          throwsA(isA<BrowserFailure>()),
        );
        final filtered = await client.request('directory', {
          'folder': fixture.path,
          'search': 'café',
        });
        expect(filtered.total, 1);
        final result = await client.request('directoryPage', {
          'query': filtered.query,
          'offset': 0,
        });
        expect(result.rows.single.name, 'CAFÉ.txt');
        expect(result.rows.single.size, 3);
        await expectLater(
          client.request('directoryPage', {
            'query': directory.query,
            'offset': 0,
          }),
          throwsA(isA<BrowserFailure>()),
        );
        expect(
          (await client.request('probe', {
            'path': fixture.path,
            'classifyDirectory': true,
          })).classification,
          'directory',
        );
        await client.request('close');
        await expectLater(
          client.request('directoryPage', {
            'query': filtered.query,
            'offset': 0,
          }),
          throwsA(isA<BrowserFailure>()),
        );
      });
      test('missing directory and rapid replacements never return a partial successful view', () async {
        await expectLater(
          client.request('directory', {
            'folder': path.join(fixture.path, 'missing'),
          }),
          throwsA(isA<BrowserFailure>()),
        );
        final first = client.request('directory', {'folder': fixture.path});
        final handled = first.then<Object>((v) => v, onError: (Object e) => e);
        final replacement = await client.request('directory', {
          'folder': path.join(fixture.path, '子目录🐈'),
        });
        await handled;
        expect(replacement.total, 1);
        final rows = await client.request('directoryPage', {
          'query': replacement.query,
          'offset': 0,
        });
        expect(rows.rows.single.name, 'hidden-from-parent.txt');
      });
    },
    skip: library == null
        ? 'Set LITEARC_TEST_LIBRARY for the real C ABI'
        : false,
  );
}

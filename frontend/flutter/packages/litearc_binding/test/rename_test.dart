import 'dart:io';

import 'package:litearc_binding/litearc_binding.dart';
import 'package:test/test.dart';

void main() {
  final library = Platform.environment['LITEARC_TEST_LIBRARY'];
  final fixture = Platform.environment['LITEARC_TEST_ARCHIVE'];
  test(
    'real rename lane preserves duplicate identity and implicit folder contents',
    () async {
      final temp = await Directory.systemTemp.createTemp('litearc-rename-');
      final file = await File(fixture!).copy('${temp.path}/editable.zip');
      final client = await BrowserClient.start(library: library);
      final progress = <TaskProgress>[];
      final subscription = client.progress.listen(progress.add);
      try {
        var opened = await client.request('open', {'path': file.path});
        expect(
          progress.where((p) => p.operation == 'open' && p.canRename),
          isNotEmpty,
        );
        var query = await client.request('query', {
          'search': 'duplicate',
          'sort': 1,
          'descending': true,
        });
        var page = await client.request('page', {
          'query': query.query,
          'offset': 0,
        });
        final size = page.rows.first.size;
        var selection = await client.request('select', {
          'query': query.query,
          'ranges': [
            [0, 1],
          ],
        });
        final args = {
          'archive': opened.archive,
          'query': query.query,
          'selection': selection.selection,
          'name': '改名🐈.txt',
        };
        await client.request('rename', args);
        expect(
          progress.where((p) => p.operation == 'rename' && p.state == 5),
          isNotEmpty,
        );
        await expectLater(
          client.request('rename', args),
          throwsA(isA<BrowserFailure>().having((e) => e.status, 'stale', 9)),
        );
        opened = await client.request('open', {'path': file.path});
        query = await client.request('query', {'search': 'duplicate'});
        expect(query.total, 1);
        query = await client.request('query', {'search': '改名🐈'});
        page = await client.request('page', {
          'query': query.query,
          'offset': 0,
        });
        expect(page.rows.single.name, '改名🐈.txt');
        expect(page.rows.single.size, size);

        query = await client.request('query', {'folder': '隐式'});
        final before = await client.request('page', {
          'query': query.query,
          'offset': 0,
        });
        query = await client.request('query', {'search': '隐式'});
        selection = await client.request('select', {
          'query': query.query,
          'all': true,
        });
        await client.request('rename', {
          'archive': opened.archive,
          'query': query.query,
          'selection': selection.selection,
          'name': '文件夹🐈',
        });
        await client.request('open', {'path': file.path});
        query = await client.request('query', {'search': '隐式'});
        expect(query.total, 0);
        query = await client.request('query', {'folder': '文件夹🐈'});
        final after = await client.request('page', {
          'query': query.query,
          'offset': 0,
        });
        expect(after.total, before.total);
        expect(
          after.rows.map((row) => (row.name, row.size, row.folder)).toList(),
          before.rows.map((row) => (row.name, row.size, row.folder)).toList(),
        );
        expect(
          after.rows.every((row) => row.path.startsWith('文件夹🐈/')),
          isTrue,
        );
        await client.request('test', {'path': file.path});
      } on BrowserFailure catch (error) {
        fail('${error.message}: ${error.backend}');
      } finally {
        await subscription.cancel();
        await client.close();
        await temp.delete(recursive: true);
      }
    },
    skip: library == null || fixture == null
        ? 'Set LITEARC_TEST_LIBRARY and LITEARC_TEST_ARCHIVE'
        : false,
  );
}

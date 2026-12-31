import 'dart:io';

import 'package:litearc_binding/litearc_binding.dart';
import 'package:test/test.dart';

void main() {
  final library = Platform.environment['LITEARC_TEST_LIBRARY'];
  final fixture = Platform.environment['LITEARC_TEST_ARCHIVE'];
  test(
    'real test/delete task lane, native selections and fresh generations',
    () async {
      final temp = await Directory.systemTemp.createTemp(
        'litearc-test-delete-',
      );
      final file = await File(fixture!).copy('${temp.path}/editable.zip');
      final client = await BrowserClient.start(library: library);
      final progress = <TaskProgress>[];
      final subscription = client.progress.listen(progress.add);
      try {
        var opened = await client.request('open', {'path': file.path});
        expect(
          progress.where((p) => p.operation == 'open' && p.canDelete),
          isNotEmpty,
        );
        await client.request('test', {'path': file.path});
        expect(
          progress.where(
            (p) => p.operation == 'test' && p.state == 5 && p.bytes > 0,
          ),
          isNotEmpty,
        );
        var query = await client.request('query', {
          'search': 'duplicate',
          'sort': 1,
          'descending': true,
        });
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
        };
        await client.request('delete', args);
        expect(
          progress.where((p) => p.operation == 'delete' && p.state == 5),
          isNotEmpty,
        );
        await expectLater(
          client.request('delete', args),
          throwsA(isA<BrowserFailure>().having((e) => e.status, 'stale', 9)),
        );
        opened = await client.request('open', {'path': file.path});
        query = await client.request('query', {'search': 'duplicate'});
        expect(query.total, 1);
        var page = await client.request('page', {
          'query': query.query,
          'offset': 0,
        });
        expect(page.rows.single.size, 5);
        query = await client.request('query', {'search': '隐式'});
        selection = await client.request('select', {
          'query': query.query,
          'all': true,
        });
        await client.request('delete', {
          'archive': opened.archive,
          'query': query.query,
          'selection': selection.selection,
        });
        await client.request('open', {'path': file.path});
        query = await client.request('query', {'search': '隐式'});
        expect(query.total, 0);
        await client.request('test', {'path': file.path});
      } on BrowserFailure catch (error) {
        fail(
          '${error.message}: ${error.backend}; last task: ${progress.isEmpty ? "none" : progress.last.operation}',
        );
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

import 'dart:io';

import 'package:litearc_binding/litearc_binding.dart';
import 'package:test/test.dart';

void main() {
  final library = Platform.environment['LITEARC_TEST_LIBRARY'];
  final fixture = Platform.environment['LITEARC_TEST_ARCHIVE'];
  test(
    'real open returns owned whole archive information through the isolate',
    () async {
      final client = await BrowserClient.start(library: library);
      try {
        final result = await client.request('open', {'path': fixture!});
        final info = result.archiveInfo;
        expect(info, isNotNull);
        expect(info!.formatName, isNotEmpty);
        expect(info.archiveBytes, await File(fixture).length());
        expect(info.fileCount, greaterThan(0));
        expect(info.fileCount, lessThanOrEqualTo(result.entryCount));
        expect(info.unpackedBytes, greaterThan(0));
        expect(info.encrypted, isFalse);
        await client.request('query', {'search': 'no-such-file'});
        await client.request('close');
        expect(info.archiveBytes, await File(fixture).length());
      } finally {
        await client.close();
      }
    },
    skip: library == null || fixture == null
        ? 'Set LITEARC_TEST_LIBRARY and LITEARC_TEST_ARCHIVE'
        : false,
  );
}

import 'package:intl/intl.dart';

/// Desktop convention: powers of 1024, with familiar B/KB/MB/GB labels.
String formatFileSize(int bytes, String locale) {
  const units = ['B', 'KB', 'MB', 'GB', 'TB', 'PB', 'EB'];
  var value = bytes.toDouble();
  var unit = 0;
  while (value >= 1024 && unit < units.length - 1) {
    value /= 1024;
    unit++;
  }
  final number = NumberFormat(unit == 0 ? '#,##0' : '#,##0.##', locale);
  return '${number.format(value)} ${units[unit]}';
}

# Packaging and platform integration

Mainline packaging follows Flutter and the C ABI pipeline. Qt-specific scripts,
installer resources and deployment patches were retired under
[ADR 0008](0008-retire-qt.md). The original deployment implementation remains
in the [Qt baseline](../development/qt-baseline.md), not in main.

Deploy the selected Flutter engine, Dart AOT output/assets, native plugins,
C ABI/backend and license notices. Record actual SDK/engine/Dart/plugin/native
revisions, compiler and platform SDK, plus payload hashes. Preserve LiteArc public
names, application IDs and `share/AnAnArchiver` compatibility data locations.
Archive/Application APIs remain independent of UI runtimes and system registration.

`Package-Flutter-Windows.ps1` and `flutter_windows_portable.py` build and verify
Windows x64 portable candidates; see [the guide](../../packaging/windows/README.md).
The verifier checks PE/AOT architecture, required records, payload hashes and
excludes development/private files and Qt libraries. It checks the recorded native
dependency graph without requiring a legacy Qt-specific provenance field.

Windows installer/MSIX and Linux/macOS packaging remain pending. Revalidate
clean-machine runtime loading, long paths, native opening/dragging, installation,
upgrade/uninstall, optional registration ownership and signing on each platform.
Linux desktop/MIME integration must preserve user defaults. macOS requires native
architecture checks, document-open behavior, entitlements, signing/notarization and
runtime relocation. SDK support for Intel Macs remains an explicit acceptance gate.

Historical Qt tests, loader fixes and packaging results cannot establish Flutter
compatibility. Release status remains [NOT_READY_FOR_RELEASE](../development/flutter-release.md).

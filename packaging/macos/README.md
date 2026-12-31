# LiteArc macOS 发布状态

主线使用 Flutter；macOS 原生构建、运行和正式打包仍待验收。
旧 Qt 打包脚本及资源已从主线移除，历史流程见 [Qt 基线](../../docs/development/qt-baseline.md)。

Flutter runner 的构建入口见 [开发说明](../../docs/development/flutter.md)。
发布包应包含实际 Flutter engine、Dart AOT/资源、C ABI/backend、插件及许可证，
记录 SDK、依赖 revision、编译器和载荷哈希。需要分别验证 arm64 与 x86_64 的 SDK 支持、原生运行、Finder 集成、签名及公证。
不得把 Windows 或旧 Qt 的验证结论视为本平台通过。

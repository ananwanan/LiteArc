# LiteArc Linux 发布状态

主线使用 Flutter；Linux 原生构建、运行和正式打包仍待验收。
旧 Qt 打包脚本及资源已从主线移除，历史流程见 [Qt 基线](../../docs/development/qt-baseline.md)。

Flutter runner 的构建入口见 [开发说明](../../docs/development/flutter.md)。
发布包应包含实际 Flutter engine、Dart AOT/资源、C ABI/backend、插件及许可证，
记录 SDK、依赖 revision、编译器和载荷哈希。需要验证目标桌面环境的文件拖放、MIME/desktop 集成及默认应用保留。
不得把 Windows 或旧 Qt 的验证结论视为本平台通过。

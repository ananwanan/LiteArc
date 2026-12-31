# 2027-01-01 Windows Release 依赖更新与构建

- 从上游重新解析原生依赖并校验源码：libarchive 3.8.12、zlib 1.3.2、bzip2 1.0.8、xz 5.8.5、zstd 1.6.0、lz4 1.12.0、expat 2.11.0、Mbed TLS 4.3.0 / TF-PSA-Crypto 1.3.0。实际 revision、来源及解析时间保存在 `out/dependencies/resolved-dependencies.json`，并随 Release 产物保存。
- `flutter upgrade` 确认 stable 3.50.4 已最新，配套 Dart 3.14.4。应用 `flutter pub upgrade` 更新 13 项依赖；独立 binding `dart pub upgrade` 有 12 项依赖变化（含删除 node_preamble）。两个 lockfile 保存实际解析。
- `flutter pub outdated` 确认直接依赖均最新；8 项间接依赖受 SDK/插件约束，仍非上游最新版，未使用 overrides。
- 保留工作区原有 `app_localizations.dart` 修改。原生库在新目录 `out/build/dependency-upgrade-release` 完整构建；Flutter 执行 clean 后通过该目录的已验证 dependency prefix 构建。

## 结果

- MSVC x64 Release 原生构建通过。
- Flutter / binding analyze 均通过，Flutter 36 项测试、真实 C ABI binding 29 项测试通过。
- CTest 的 9 组 Core/C ABI 测试通过；dependency_tools 首次失败，原因是本机 Python 在 `patch.dict(os.environ)` 恢复环境后丢失空的 `GIT_CONFIG_VALUE_0`，导致 Git 退出 128。
- 使用已有 `out/preserve_empty_environment_tests.py` 将原环境显式传给子进程后，71 项依赖工具测试全部通过；未修改测试断言或生产源码。原始 CTest 结果仍记录为 9/10，不冒充原命令全部通过。
- `flutter build windows --release --no-pub` 成功。程序无参数启动后存活 5 秒；隐藏窗口无法通过 CloseMainWindow 关闭，检查后终止了本次启动的空闲进程。未进行本轮人工 UI 操作或正常退出验收。

## 产物与日志

- 程序：`frontend/flutter/build/windows/x64/runner/Release/LiteArc.exe`。运行时保留整个 Release 目录。
- 来源：同目录 `litearc-build/`，记录 Flutter SDK、原生依赖、许可及实际 dirty 工作区身份。这是本地 Release 构建，未作为干净源码发布候选打包或发布。
- 日志：`out/dependency-upgrade-{configure,native-build,flutter-build,flutter-test,binding-test,ctest,python-tests,python-preserved-env}.log`。
- Linux/macOS、安装器和 F6 验收状态未改变。

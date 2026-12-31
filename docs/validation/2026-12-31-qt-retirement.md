# 主线 Qt 清理与 Windows 验证

在干净的 `main`（起点 `eef74ac5851c217d64317eac84750297e3c01426`）上，按维护者要求
移除 Qt 前端、依赖与构建/打包入口，同步文档。决策见 [ADR 0008](../architecture/0008-retire-qt.md)。
旧版分支 `origin/codex/qt-baseline-2026-11-05` 保持
`53185742ad1e640b24da397cfa3544507af4edef`，未改写或推送该分支。

## 范围

- 删除 `frontend/qt`、Qt/Vulkan-Headers gitlinks 与 `.gitmodules` 条目。
- 删除 Qt 源码准备、补丁、构建选项、desktop presets、专用打包脚本/资源/测试和 CI 作业。
- 原生 resolver 仅处理 backend/codecs；移除 Qt/core-only 参数和 Qt provenance 字段。
- 保留 Core/C ABI、Flutter Windows 候选包脚本、原生编译器/sanitizer CI 及手动触发策略。
- 保留 Flutter 图标和许可、旧用户设置读取兼容及其测试，不加载 Qt runtime。
- 原生依赖 revision 未更新；本次重放现有 backend-only 解析，不是重新选择最新版本。

## 验证结果

Windows x64，MSVC 19.52.37032.0、CMake 4.5.0。使用新的
`out/build/qt-retirement-release` 构建目录与依赖 prefix，避免旧构建配方身份混用。
旧 Flutter native 缓存移至 `out/build/flutter-native-before-qt-retirement`，新缓存由构建生成。

| 检查 | 结果 |
| --- | --- |
| 默认 Core/C ABI Release superbuild（不传任何 Qt 开关） | 通过 |
| Core、archive、extraction、compression、application、metadata、C consumer、C ABI、browser C ABI | 9/9 通过 |
| 原生依赖工具、来源校验、superbuild 参数及 resolver 测试 | 67/67 通过 |
| 新增退休依赖清单拒绝测试 | 1/1 通过 |
| 新增 Flutter portable 验证器测试 | 3/3 通过 |
| Flutter analyze | 无问题 |
| Flutter widget/controller 测试 | 36/36 通过 |
| Dart binding，实际 ZIP/密码/覆盖/取消/导出等原生链路 | 29/29 通过，无跳过 |
| Flutter Windows x64 Release 完整构建 | 通过 |
| Release EXE/C ABI DLL imports、包目录与 provenance 的 Qt 检查 | 无 Qt 依赖或旧 Qt provenance 字段 |
| Markdown 相对链接/围栏、Python 语法、CMake presets、diff 空白检查 | 通过 |

核心命令：

```powershell
./scripts/Invoke-Msvc.ps1 cmake --preset core-release -B out/build/qt-retirement-release
./scripts/Invoke-Msvc.ps1 cmake --build out/build/qt-retirement-release --parallel 4
ctest --test-dir out/build/qt-retirement-release/application -E dependency_tools --output-on-failure
python -m unittest discover -s tests/dependencies -p 'test_*.py' -v
```

依赖测试单独执行，CTest 因此排除重复的 `dependency_tools`。本机注入的空
`GIT_CONFIG_VALUE_*` 及全局提交签名影响临时 Git fixture；测试进程内使用非空的
`commit.gpgsign=false`、`tag.gpgsign=false` 配置隔离环境，不修改用户 Git 配置。
新增的 4 项测试在完整依赖套件启动后补充，分别运行通过。

Flutter 使用本次新编译的 dependency prefix，通过现有 runner/native 构建脚本完成
`flutter build windows --release --no-pub`。Binding 测试通过 `LITEARC_TEST_*` 环境变量
使用新编译的 C ABI 和生成的真实归档 fixture；没有使用旧 Qt 代码或运行库。
本地日志位于 `out/qt-retirement-*.log`，可执行文件位于
`frontend/flutter/build/windows/x64/runner/Release/LiteArc.exe`。

## 限制

本次未运行 Linux/macOS 原生构建、实机交互、正式安装器或公开发布。
Release 构建如实记录工作区有未提交修改，不冒充干净发布候选；portable 验证器使用
明确的合成 PE/AOT fixture 测试，没有绕过正式打包所需的干净源码要求。
Windows installer/MSIX 与其他平台发布入口仍待实现及验收，F6 状态不因此变为完成。

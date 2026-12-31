# 2026-12-31 按职责拆分大文件

## 范围

在 `main` / `a2e4958` 上拆分 Flutter 浏览页、C ABI 导出入口和 libarchive
Reader/Writer 内部实现。公共头文件、ABI v1、Dart binding 协议及 Application
服务接口未修改。模块定位见[源码职责说明](../development/source-layout.md)。

| 原文件 | 拆分前行数 | 拆分后行数 |
| --- | ---: | ---: |
| `frontend/flutter/lib/pages/browser_page.dart` | 753 | 276 |
| `src/c_api/ananarchiver.cpp` | 818 | 69 |
| `src/backend/libarchive/libarchive_reader.cpp` | 1185 | 208 |
| `src/backend/libarchive/libarchive_writer.cpp` | 791 | 109 |

行数下降来自实现迁移，不代表删除功能。解压事务主流程继续集中在
`extraction.cpp`；输出命名及目录冲突状态移入 `ExtractionPlan`，原预算/取消
检查由调用方提供。暂存、关闭、提交、链接和回滚顺序保持不变。

## 环境与来源

Windows x64，MSVC 14.52.37025，Flutter 3.50.4 / Dart 3.14.4。
当前检出的原生子模块此前未初始化，按仓库策略解析官方稳定来源后构建，实际记录：

- `out/dependencies/resolved-dependencies.json`
- `out/build/core-release/application/dependency-provenance.json`
- `frontend/flutter/build/windows/x64/runner/Release/litearc-build/`

本轮解析包括 libarchive 3.8.12、zlib 1.3.2、bzip2 1.0.8、XZ 5.8.5、
Zstandard 1.6.0、LZ4 1.12.0、Expat 2.11.0、Mbed TLS 4.3.0。
子模块工作目录解析变化与应用重构分开审阅；Dart 包使用现有 lockfile 重放，
没有执行 pub upgrade。GitHub 元数据曾有 403 和间歇 TLS 错误，使用已有认证及
会话级重试完成获取，没有关闭证书校验或修改生产 resolver。

## 检查与回归

| 检查 | 结果 |
| --- | --- |
| 30 个 C ABI 导出定义的 token 对照 | 签名和函数体一致 |
| Reader/Writer facade 的 token 对照 | 一致 |
| Windows DLL 导出 | 30 个原有 `aa_*` 符号 |
| Core/C ABI Windows x64 Release 构建 | 通过 |
| Flutter Windows x64 Release 构建 | 通过 |
| Dart format / Flutter analyze | 通过 |
| Flutter controller/widget 回归 | 36/36 通过 |
| 真实 Release DLL binding 回归 | 29/29 通过，无跳过 |
| Core/archive/extraction/compression/Application/metadata/C consumer/C ABI/browser C ABI | 9/9 通过 |
| dependency_tools | 显式保留子进程环境后 118/118 通过（322.374 s） |
| Windows Profile browser/operations/desktop 集成 | 三组均通过 |

新增的三项页面回归覆盖：覆盖策略从页面对话框提交到任务，以及等待目录选择器、
等待解压选项对话框两种情况下切换视图后拒绝过期解压。测试经过完整页面交互，
不是仅对新组件构造进行断言。原有回归继续覆盖路径穿越、链接、覆盖回滚、
密码、取消、资源限制、原始条目身份和导出清理。

主要命令：

```powershell
./scripts/Invoke-Msvc.ps1 cmake --preset core-release
./scripts/Invoke-Msvc.ps1 cmake --build --preset core-release
ctest --test-dir out/build/core-release/application --output-on-failure -j 4
# frontend/flutter，先设置本轮 ANANARCHIVER_DEPENDENCY_PREFIX
flutter analyze --no-pub
flutter test --no-pub --reporter expanded
../../scripts/Invoke-Msvc.ps1 flutter build windows --release --no-pub
# packages/litearc_binding：设置全部 LITEARC_TEST_* 真实 fixture 路径后
dart test --reporter expanded
```

原始日志位于 `out/refactor-*.log`，DLL 导出清单位于
`out/refactor-exports.txt`。本轮为 Windows 开发构建验证，不是发布包验收；
Linux/macOS、系统安装、性能对比及真实 Explorer 手势未在本轮重跑。

首次 CTest 的 `dependency_tools` 在创建临时 Git 仓库时报告
`missing config value GIT_CONFIG_VALUE_0`，118 项中 13 项失败/错误；
原生功能 suites 均通过。直接运行 unittest 也复现了同一问题：本机 Python 在
`patch.dict(os.environ, ...)` 恢复环境后，默认继承环境的 Git 子进程返回 128，
显式传入 `env=dict(os.environ)` 则返回 0。空字符串的 Git 配置不能在恢复时丢失。
会话辅助脚本 `out/preserve_empty_environment_tests.py` 对未显式提供 env 的子进程
原样传递这份字典，再执行同一套 unittest；不打印配置值，也不删除用例、调整断言
或修改仓库 Git 配置。初始与重跑日志分别保留在 `out/refactor-ctest.log`、
`out/refactor-dependency-tests.log` 和 `out/refactor-dependency-preserved-env.log`。
修正环境传递后的 118 项全部通过；这不改写前两次标准命令的失败记录，也不将
初始 CTest 的总结果标为 10/10。

三组桌面测试使用 `flutter drive --device-id=windows --profile`，真实 C ABI 为
Release 构建。连续在同一 PowerShell 中调用 MSVC 初始化时，第三组曾在启动前遇到
命令行长度限制；在新 PowerShell 中独立执行 desktop 组通过。browser 组仍会输出
既有 `libpng iCCP` 诊断，本次未修改图像资源。没有将 Profile 结果写成 Release
性能或真实系统文件拖放验收。

Flutter SDK 自动生成的 l10n convenience delegates 差异已恢复为仓库原文件，
避免将 SDK 生成器变化混入拆分；应用本来就显式提供 material_ui delegates。

本机默认 superbuild 的 libarchive 配置未检出静态 Expat（`HAVE_LIBEXPAT` 和
`HAVE_EXPAT_H` 未定义），因此本轮不提供 XAR 读取验收。该发现属于现有依赖查找
配置，未将其修复混入本次职责拆分；不能仅依据 Expat 源码已获取宣称 XAR 已验证。

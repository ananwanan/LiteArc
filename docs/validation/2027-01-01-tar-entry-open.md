# TAR 内文件双击：临时导出名额耗尽

## 复现与原因

用户提供 GNU TAR 和 POSIX TAR，各包含 `DSC_0862.JPG` 与 `DSC_0862.NEF`。
7-Zip 检查正常，LiteArc Release 的浏览、单项导出和内容识别均成功。
实际窗口错误为 `Four exports are still retained ...`，状态 6、错误码 14。
失败发生在分配临时导出目录时，而不是 TAR 读取或 Windows 默认应用打开时。

临时导出采用四个目录、每次最多 512 MB 的现有预算。交给外部应用的文件会持续保留，
等待用户明确释放。此前每次双击都创建一个新目录，同一个文件也不能复用；
重复打开很快耗尽名额，界面却只显示笼统资源错误和错误的“打开压缩包 · 等待中”。

## 修改

- 同一个已打开归档中的同一原始条目复用已交付副本，系统打开失败后的重试也复用。
- 以原生归档句柄及原始条目索引作为身份，查询排序不影响身份；归档关闭/重开不复用旧副本。
- 每次复用仍通过原生单文件解析检查输出，显式清理会使前端记录失效。
- 分配名额失败显示中文/英文清理指引与“临时文件”入口，显示准备文件失败状态。
- 保留原有导出预算和外部文件寿命规则，不自动删除可能仍在使用的历史输出。

## 验证

`entry_open_native_test.dart` 使用真实 C ABI、浏览控制器和条目打开控制器，
以记录调用的系统打开 adapter 代替启动照片查看器。两个真实 TAR 的两个文件各打开
6 次，共 24 次，只保留 4 个目录；导出与相邻原文件逐 64 KiB 比较一致。
随后重新打开源归档，验证名额耗尽提示；显式释放测试目录后，第 25 次打开成功。
测试仅使用独立临时目录，未清理用户现有导出。

可复现的小型 GNU/POSIX 测试样本：

```powershell
# 在 frontend/flutter 下运行；原生库路径由实际构建位置提供。
python tool/generate_entry_open_tar_fixture.py ../../out/tar-entry-fixtures
$env:LITEARC_TEST_LIBRARY = (Resolve-Path build/windows/x64/runner/Release/ananarchiver_c_api.dll).Path
$env:LITEARC_TEST_TAR_ARCHIVES = @(
    (Resolve-Path ../../out/tar-entry-fixtures/gnu.tar).Path,
    (Resolve-Path ../../out/tar-entry-fixtures/posix.tar).Path
) | ConvertTo-Json -Compress
flutter test --no-pub test/entry_open_native_test.dart
```

`entry_open_test.dart` 与 `operation_test.dart` 验证重复打开、系统启动失败重试、
显式释放失效、重开归档失效、名额恢复和清理按钮。WIM 支持不属于本次修改。

最终 Windows 检查：Flutter 全套 49 项测试通过（含真实 TAR 与嵌套 ZIP 原生测试），
`flutter analyze --no-pub` 无问题，MSVC 下 `flutter build windows --release --no-pub`
成功。重新启动 Release 后实测双击显示“准备文件 · 失败”和明确清理指引，
可由错误面板直接打开临时文件清单。未对用户历史输出执行删除；未以 mock
系统打开 adapter 的通过宣称照片查看器已实际启动。

既有用户临时区若已满，仍需先关闭外部程序使用的文件，再在“临时文件”中释放。

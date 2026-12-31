# 2027-01-01：归档测试与删除

## 实现范围

- 工具栏和“命令”菜单的测试、删除已接入真实 C++ 任务；Ctrl+T（macOS 为 Cmd+T）
  测试整个归档，Delete 打开选中删除确认框。删除文件夹包含所有后代。
- 完整性测试逐块读取全部 payload，让 libarchive/codec 执行所支持的校验，不向文件系统解压。
  支持密码重试、实际条目/字节计数、任务中心、取消及错误详情。无校验和的格式不能提供
  超出格式本身的完整性保证。
- 删除复用原生查询/选择身份，支持重复文件名、搜索排序后的选择、隐式目录和空目录。
  支持非加密 ZIP、7z、TAR、TAR.GZ/BZ2/XZ/ZST/LZ4；格式与过滤器按内容检测。
  写入端复用已有创建配置，保留容器类型与过滤器，但会重新压缩；不承诺原压缩方法、级别、
  ZIP 注释或未被 libarchive 建模的格式私有字段逐字节保留。
- 删除会读取并校验全部输入，包括被删除条目的内容；在同目录临时区域写新归档，
  完成关闭/刷盘与输入身份检查后原子替换。失败、取消、无效选择不会提交临时输出。
  复用原有平台 AtomicArchiveOutput；清理失败作为结构化错误返回。
- 原始文件身份、大小及修改时间与索引时匹配才允许删除。任务期间禁止继续使用旧视图，
  每次删除任务结束（包括失败/取消）均失效旧 generation；界面重新打开根目录并清空选择。
  成功提交后的晚到取消不会把成功结果改成已取消。
- 数据、条目数、metadata、路径和时间预算生效；payload buffer 为 128 KiB。
  Windows 写入端使用 UTF-8 ZIP 配置与宽字符路径，覆盖中文和 emoji。

## 明确限制

- RAR 等只读格式、加密归档、额外/未知过滤器不支持删除。需要保留硬链接的归档暂时拒绝重写，
  避免删除目标后留下错误的硬链接依赖；这类错误保留原归档。
- 临时嵌套归档不允许删除，避免把临时副本修改误认为已保存到外层归档。
- 删除针对归档内部条目，不包括本地文件系统的删除/回收站功能。
- 这里验证 Windows x64；Linux/macOS 原生构建、文件管理器及 UI 验收仍未完成。

## 验证环境与命令

Windows x64，MSVC 19.52.37032.0、CMake 4.5.0、Flutter stable 3.50.4 / Dart 3.14.4。
本轮重放已验证的 native dependency prefix；没有更新依赖或重新宣称检查上游最新版。
libarchive 3.8.12，revision `68acf70c1fb6e490e45bbd0c29590945c29a069d`；
来源记录位于本次构建的 `dependency-provenance.json`。

```powershell
./scripts/Invoke-Msvc.ps1 cmake --build out/build/ui-desktop-validation -j 4
ctest --test-dir out/build/ui-desktop-validation -E '^dependency_tools$' --output-on-failure -j 4
# 依赖工具测试的临时 Git 子进程需要完整的配置环境：
$env:GIT_CONFIG_COUNT = '0'
ctest --test-dir out/build/ui-desktop-validation -R '^dependency_tools$' --output-on-failure
```

Flutter 目录执行 `flutter analyze`、`flutter test`；binding 目录设置
`LITEARC_TEST_LIBRARY/ARCHIVE/OPERATIONS/LONG_ARCHIVE/CANCEL_ARCHIVE` 后执行 `dart test`。
Windows Release 使用 `ANANARCHIVER_DEPENDENCY_PREFIX` 指向现有验证 prefix，
再经 `scripts/Invoke-Msvc.ps1` 执行 `flutter build windows --release`。

新增回归覆盖：ZIP/7z/TAR/TAR.GZ 删除与清空归档、CRC 损坏、密码缺失/错误/正确、
取消和资源预算后原文件不变、非法路径、目录顺序与边界、重复条目 ordinal、
中文/emoji 重写及内容提取、稀疏归档完整性、源文件替换、过期选择、确认/取消界面、
结果保留和重新加载索引。

## 结果

- Core/C ABI 全部 11 组通过；新增 archive_operations 内含 9 项回归。
  最终状态再验证 archive_operations/application/browser_c_api。
- dependency_tools 的 71 项 Python 回归通过。首次运行受继承的 Git 配置环境影响，
  临时测试仓库报 `missing config value GIT_CONFIG_VALUE_0`；仅在测试进程设置
  `GIT_CONFIG_COUNT=0` 后通过，没有修改用户 Git 配置。
- 真实 Dart binding 32 项全部通过，包括新增删除/重新索引与原生测试任务。
- Flutter 完整测试运行 67 项通过、3 项因未提供其他功能的原生 fixture 环境而跳过；
  收尾改动后操作与菜单专项 21 项全部通过（含新增取消状态显示）。
- `flutter analyze` 无问题；Windows x64 Release 构建成功。成品为
  `frontend/flutter/build/windows/x64/runner/Release/LiteArc.exe`，需保留同目录依赖与 data。
  使用最终 Release 包内 DLL 再运行 `test_delete_test.dart`，测试/删除/重新索引全链路通过。
- 本次未进行人工桌面操作或跨平台原生验收；以上为自动化测试与 Windows Release 构建证据。

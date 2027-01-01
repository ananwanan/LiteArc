# 2027-01-01：归档重命名与压缩包信息

## 功能范围

- 选中归档中的单个文件或文件夹，通过“命令 → 重命名”或 F2 输入新名称。
  文件默认选中扩展名前的名称；文件夹选中完整名称。取消对话框不提交任务。
- 文件使用原始归档 ordinal 定位，搜索/排序和重复名称不会改变选择身份。
  显式目录、隐式目录、空目录均可重命名；文件夹更新自身及全部后代的路径，
  路径匹配按目录边界进行。
- 重命名复用删除的 C++ 流式重写、资源预算、完整 payload 校验和原子替换。
  新名称只能是单个安全 basename，已有名称/文件夹冲突不会覆盖或合并。
  任务支持进度和取消；失败/取消保留原归档。提交后的旧选择失效，界面重新索引、
  回到原父目录并清空选择，错误或取消结果保留在操作面板。
- 支持非加密 ZIP、7z、TAR 及现有支持的 TAR 压缩过滤器，依内容检测。
  与删除相同，重写保留容器类型和过滤器，但会重新压缩，不承诺原压缩参数、
  ZIP 注释及格式私有扩展逐字节保留。
- 加密/只读格式、带符号链接或硬链接依赖的归档暂不支持重命名；临时嵌套归档
  禁止编辑，避免把临时副本更改误认为已经保存到外层归档。不涉及本地文件系统重命名。

## 信息入口

主工具栏“信息”展示当前整个压缩包的路径、检测格式、实际归档大小、普通文件总大小、
归档条目数、普通文件条目数、含隐式目录的文件夹数、加密状态与编辑能力。
未打开归档、本地目录或任务忙碌时入口禁用。“帮助 → 开源组件与许可”继续展示构建信息。

信息在 C++ 打开/索引 worker 中聚合，不在 UI isolate 执行 IO，也不向 Dart 复制完整索引。
搜索和目录切换不改变全包统计。重复文件记录分别计数，根目录不计入文件夹数；
展开大小只汇总普通文件，大小未知或数值溢出时显示不可用。信息是打开时的快照，
不代表完整性校验已通过。

ABI v1 为 `aa_browser_result` 追加可选尾部，旧前缀保持；binding 检查 `struct_size`
后读取新字段。重命名由独立 feature bit 协商，旧 native library 不会调用缺失的符号。

## 验证

验证环境为 Windows x64，Flutter stable 3.50.4 / Dart 3.14.4，现有 MSVC Release
构建目录 `out/build/ui-desktop-validation`。沿用已解析且可追踪的原生依赖 prefix，
本次没有更新依赖或重新核对上游最新发布版。

执行命令（测试日志保存在本地 `out/rename-validation`）：

```powershell
./scripts/Invoke-Msvc.ps1 cmake --build out/build/ui-desktop-validation -j 4
ctest --test-dir out/build/ui-desktop-validation -E '^dependency_tools$' --output-on-failure -j 4
# frontend/flutter：
flutter analyze
flutter test
# frontend/flutter/packages/litearc_binding，设置现有原生 DLL 和测试 fixture 环境后：
dart test
# frontend/flutter，ANANARCHIVER_DEPENDENCY_PREFIX 指向现有验证 prefix：
../../scripts/Invoke-Msvc.ps1 flutter build windows --release
```

- Core/C ABI 11 组全部通过，包含安全解压、归档操作、metadata、Application、C 消费者和浏览 ABI。
  `archive_operations` 包含 15 项测试，重命名覆盖 ZIP/7z/TAR/TAR.GZ、中文/emoji、
  重复条目 ordinal、目录边界、显式空目录、仅大小写变化、TAR `./` 根头、名称冲突、
  同名文件/目录歧义、非法路径、链接依赖、加密、损坏内容、取消、预算和原包保留。
- 原生 metadata/ABI 测试覆盖首条之后才出现的加密条目、未知大小、大小溢出、
  内容检测、全包统计、旧选择失效、源文件改变，以及结果释放前的字符串寿命。
- Dart binding 完整 34 项通过，使用真实 DLL 和既有归档/操作/长路径/取消 fixtures。
- Flutter 完整 78 项通过，3 项其他功能的原生 fixture 测试因未提供其环境而跳过。
  新测试覆盖菜单/F2、输入校验、过期对话框、成功/失败/取消后的视图刷新和父目录保留，
  以及信息入口的真实全包数据、未知状态和本地目录禁用。`flutter analyze` 无问题。
- 旧版本 ABI v1 DLL 兼容检查通过：浏览可用，信息新字段为空，重命名能力关闭，
  调用重命名明确返回不支持，而不访问缺失的符号或越界读取输出结构。
- Windows x64 Release 构建成功。成品为
  `frontend/flutter/build/windows/x64/runner/Release/LiteArc.exe`，运行时保留同目录依赖和 data。
  使用该成品目录中的 DLL 再运行重命名、信息及测试/删除 3 项 binding 测试，全部通过。
- `git diff --check` 通过。本次未修改原生依赖工具，未重跑 `dependency_tools`。

初次编译暴露 C 消费者仍断言旧结果结构大小；已更新为 136 bytes，并用
`offsetof(info_flags) == 88` 验证旧前缀保持。第一次 Flutter 全量测试还暴露既有
拖出 handoff 测试依赖固定 100ms 等待选择 debounce 的竞态，已改为等待选择就绪事件，
保留原交付/导航断言，单项和完整回归均通过；没有改变该功能的生产逻辑。

本次未进行人工桌面交互或 Linux/macOS 原生验收；以上为 Windows 自动化和 Release 构建证据。

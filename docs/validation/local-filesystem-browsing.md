# 本地文件系统浏览验证

## 实现范围

- 首页保持显式入口，不自动扫描开发者路径。“此电脑”列出 Windows 真实驱动器；
  POSIX adapter 提供 `/` 入口。“文件 → 打开文件夹”使用平台目录选择器。
- 本地列表展示当前目录的直接子节点，文件夹优先，包含名称、大小、类型、修改时间。
  双击/Enter 进入目录；双击普通文件在 worker 按内容 probe，归档进入已有归档浏览链路。
  非归档普通文件沿用系统打开 adapter，链接/特殊文件不作为普通文件打开。
- 本地路径和归档位置使用统一的有界后退/前进历史；归档根的“返回上级”返回所在
  本地文件夹。地址栏支持提交路径；本地列表有 `..`，支持 F5、搜索和排序。
- Application 新增独立目录快照服务，复用 `DirectoryService`，不递归扫描磁盘，
  不让 Dart 复制完整目录。C ABI v1 使用新增 feature bit 和三个 additive 接口，
  复用已有有界 page/result 结构及释放接口。旧归档 ABI 结构布局未改变。
- 本地行的 archive/selection 为 0、entry index 为 no-entry；本地选择不能提交
  归档提取/拖出。切换位置立即清空旧选择和页缓存，旧 query 失效。
- 原始直接子节点扫描沿用 512 MiB metadata admission 和少于 1,000,000 项限制；
  查询快照另有 256 MiB admission。数值不表示整个进程 RSS 上限。Dart 每页 128 行、
  最多 8 页；C ABI 单页仍限制 512 行/1 MiB。取消、排序和 snapshot 回收在 worker。

## Windows x64 验证

使用已有 Flutter 3.50.4 stable / Dart 3.14.4、MSVC 工具链及依赖解析；本轮未更新依赖。

| 检查 | 结果 |
| --- | --- |
| `cmake --build out/build/ui-desktop-validation --parallel 4` | 通过 |
| Core、archive、extraction、compression、Application、temp、metadata、C ABI、browser C ABI 和 C consumer 共 10 个原生测试入口 | 全部通过 |
| CTest `dependency_tools` | 首轮受进程继承的缺失 `GIT_CONFIG_VALUE_0` 干扰；仅在测试进程设置 `GIT_CONFIG_COUNT=0` 后重跑通过，未修改工具测试 |
| `flutter analyze`、binding `dart analyze` | 无问题 |
| `flutter test` | 57 通过、2 个已有 native entry-open 环境测试跳过 |
| 本地浏览、菜单及 widget 定向回归（最终父目录行/F5 变更后） | 14 通过 |
| binding `dart test`（真实 DLL/既有归档和操作 fixtures） | 31 通过 |
| `scripts/Invoke-Msvc.ps1 flutter build windows --release`（Flutter 目录调用） | 成功生成 Release 程序 |

新增 C ABI 用例覆盖真实目录/驱动器、303 个直接子节点、文件夹优先、Unicode 搜索、
有界分页、绝对路径、无归档索引、选中隔离、旧 query 失效、close 后独立结果所有权、
相对路径和参数拒绝。新增真实 binding 用例覆盖分页、非递归浏览、Unicode、关闭、
缺失目录和快速替换请求。控件测试覆盖双击目录、Enter 打开归档、后退及地址栏提交。

实际 Release 窗口通过鼠标验证：

1. 首页点击“此电脑”，显示实际驱动器；双击 C 盘和 D 盘，正常显示真实目录。
2. 从 D 盘连续双击进入项目的 `out/ui-desktop-fixtures/local-child`。
3. 双击 `archive.dat`（ZIP 内容，复制自既有测试归档），正确打开归档并显示
   `folder`、`medium.bin`、`small.bin`；证明不是仅按扩展名识别。
4. 点击后退，恢复原本的本地目录和 `archive.dat` 行。

原生窗口自动化的键盘注入没有改变地址栏内容，UIA 设置值也报告缓存元素不可用；
因此本轮不将地址栏键盘输入、Enter 和 F5 记为实机通过，相关行为由 Flutter 控件测试
覆盖（F5 已接入快捷键，未单独做原生键盘验收）。

## 未覆盖范围

Linux/macOS 原生构建及桌面运行、网络/可移除驱动器故障、超大本地目录性能与 RSS、
长时间稳定性尚未验证。不将既有归档的性能记录视为本地目录性能结果。
不支持本地文件复制/删除/重命名，未实现菜单继续置灰；本轮不改变安装包、文件关联、
Flutter 平台验收及 F6 状态。

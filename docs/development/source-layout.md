# 内部实现职责与定位

本次拆分不改变公共 C++ 接口、C ABI v1 或 Dart binding 协议。新增 C++ 头文件
只在 `src/` 内使用，不安装为公共接口。所有原生文件仍属于原有 CMake targets，
Flutter runner 继续使用同一原生构建管线。

## Flutter 浏览页面

`frontend/flutter/lib/pages/browser_page.dart` 保留页面生命周期、搜索控制器、
导出控制器、系统选择器调用及异步操作后的 mounted/generation 检查。
页面继续统一监听浏览、操作、设置及导出状态，再组合以下 widgets：

| 文件（`frontend/flutter/lib/widgets/`） | 职责 |
| --- | --- |
| `browser_toolbar.dart` | 标题区、主题/语言菜单、归档操作按钮及原有可用条件 |
| `browser_navigation.dart` | 根目录、上级、当前路径与搜索框 |
| `browser_home.dart` | Home 和最近记录 |
| `browser_notices.dart` | 浏览/设置错误及详情 |
| `browser_status_bar.dart` | 当前目录统计、浏览进度与取消入口 |
| `browser_shortcuts.dart` | 快捷键、文本输入焦点与模态窗口边界 |
| `browser_dialogs.dart` | 解压选项、保留导出的查看与释放交互 |

新增 widgets 不创建 FFI engine，不复制目录索引，也不接管页面持有的 controller、
FocusNode 或 TextEditingController 的释放。列表、目录树及操作面板沿用原实现。

## C ABI 导出入口

| 文件（`src/c_api/`） | 职责 |
| --- | --- |
| `ananarchiver.cpp` | ABI 信息、engine 生命周期及通用结果释放 |
| `archive_api.cpp` | 打开、解压、创建与 capabilities |
| `task_api.cpp` | 快照、metadata 批次、取消、冲突回答与任务释放 |
| `browser_api.cpp` | 浏览代次、查询、分页、原生选择及结果所有权 |
| `export_api.cpp` | 私有导出目录生命周期与选中导出 |
| `api_support.h/.cpp` | 共用异常边界、输入校验、密码临时对象与受限任务提交 |

`engine.h/.cpp` 继续拥有 services 和 cleanup worker；`results.h/.cpp` 继续转换
通用结果。浏览和导出专有结果保留在对应入口的私有 namespace 中。所有跨 ABI
分配仍由原有 release 函数释放，任务注册与 engine 关闭锁的顺序不变。

## libarchive backend

| 文件（`src/backend/libarchive/`） | 职责 |
| --- | --- |
| `libarchive_reader.cpp` | Reader facade：打开、枚举、解压入口及异常转换 |
| `read_session.h/.cpp` | 输入流回调、reader RAII、会话建立/关闭与错误映射 |
| `entry_metadata.h/.cpp` | 内容格式识别、UTF-8 条目路径和元数据转换 |
| `extraction.h/.cpp` | 选择解析、payload 验证、暂存、提交与失败回滚 |
| `extraction_plan.h/.cpp` | 输出路径键、目录冲突、重命名、别名和待提交记录 |
| `libarchive_writer.cpp` | Writer facade：操作编排、异常转换和事务清理 |
| `write_capabilities.h/.cpp` | writer 配置、能力探测与请求校验 |
| `compression_scan.h/.cpp` | 输入规范化、去重、重叠检测与受限目录扫描 |
| `write_stream.h/.cpp` | 输出回调、输入稳定性验证、流式写入及最终提交 |
| `write_operation.h`、`write_handles.h` | 内部操作上下文、检查点及 writer/entry RAII |

解压仍先验证并暂存 payload，再提交目录/文件，最后创建链接；失败回滚由原事务
负责。`ExtractionPlan` 借用事务及预算/取消检查，不独立创建输出或线程。
压缩仍先扫描输入，再写入临时输出，完成 backend close/free 后原子提交。
实际安全 IO 继续位于 `src/platform/windows/` 和 `src/platform/posix/`。

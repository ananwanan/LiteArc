# 2026-12-31 设置菜单、文件打开与导航验证

## 实现范围

- 语言/主题移入设置子菜单，主工具栏和中文术语收敛；地址栏、前进/后退按钮、
  文件大小右对齐与 B/KB/MB/GB 格式、安静状态栏。
- 单文件双击/Enter 经原生 selection → 安全导出 → 内容识别；嵌套 ZIP（即使扩展名
  为 `.dat`）继续浏览，普通文件交给系统默认应用。重复名称保留原始条目身份。
- 有界目录/归档导航历史与鼠标侧键、Alt+Left/Right；模态窗口不触发背后导航。
- ABI v1 添加单文件输出定位 feature/action，兼容旧功能，旧 DLL 对新功能明确报错。

## 环境与命令

Windows x64；Flutter 3.50.4 stable (`fd84ba6db8`)、Dart 3.14.4；MSVC 19.52.37032。
本轮复用现有已验证的 `out/build/dependency-upgrade-release/dependencies/install`，
没有重新解析或升级第三方依赖。构建身份见各产物的 provenance 文件。

```powershell
# 仓库根目录
./scripts/Invoke-Msvc.ps1 cmake -S . -B out/build/ui-desktop-validation -G Ninja `
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DANANARCHIVER_SUPERBUILD=OFF `
  '-DANANARCHIVER_DEPENDENCY_PREFIX=D:/code/LiteArc/out/build/dependency-upgrade-release/dependencies/install'
./scripts/Invoke-Msvc.ps1 cmake --build out/build/ui-desktop-validation --parallel 4
ctest --test-dir out/build/ui-desktop-validation --output-on-failure
# 此进程的 Git 注入环境变量不完整；仅在测试子进程中去掉注入项后重跑。
$env:GIT_CONFIG_COUNT='0'
ctest --test-dir out/build/ui-desktop-validation -R '^dependency_tools$' --output-on-failure

# frontend/flutter
python -X utf8 tool/generate_nested_fixture.py ../../out/ui-desktop-fixtures/nested.zip
$env:LITEARC_TEST_LIBRARY=(Resolve-Path ../../out/build/ui-desktop-validation/ananarchiver_c_api.dll).Path
$env:LITEARC_TEST_NESTED_ARCHIVE=(Resolve-Path ../../out/ui-desktop-fixtures/nested.zip).Path
flutter analyze
flutter test
../../scripts/Invoke-Msvc.ps1 flutter build windows --release
```

新建验证构建目录是因为旧 `out/build/core-release` 的来源记录与当前工具链/源码不符；
没有改写旧依赖记录或把旧二进制标记为新构建。

## 自动化结果

- `flutter analyze`、binding `dart analyze`：无问题。
- Flutter 45 项测试全部通过，含真实 C ABI 嵌套归档测试（设置 `LITEARC_TEST_LIBRARY` 和
  `LITEARC_TEST_NESTED_ARCHIVE`），覆盖 Unicode 深层文件、`.dat` 内 ZIP、返回外层、
  前进、过期导出清理、默认应用失败、单击后立即快捷键、多选后双击单项、
  模态侧键屏蔽、100%/125%/150%/200% 文本缩放。
- binding 29 项真实归档测试全部通过；fixture 使用 `out/refactor-fixtures`，
  library 使用新构建的 C ABI。
- Core/归档/安全解压/压缩/Application/metadata/C 消费者/C ABI/browser C ABI：9/9 通过。
  新增 action 8 对深层中文路径、重复条目原始身份、符号链接跳过、多文件拒绝的回归。
  无创建链接权限时 symlink 创建可能被系统拒绝，不能将该分支视为实机链接覆盖。
- 依赖工具组初次因 `GIT_CONFIG_VALUE_0` 缺失失败；以进程级 `GIT_CONFIG_COUNT=0`
  重跑通过（71 个 Python 测试），没有修改全局 Git 配置。
- Windows Release 构建成功。

## Windows 图形检查

在 Release 中打开 `out/ui-desktop-fixtures/nested.zip`，确认文件大小 `1.5 KB`、`2 MB`；
双击 `folder/内部.dat` 看到嵌套 ZIP 内的 `inside.txt`。
点击后退按钮返回外层 `folder` 目录，设置菜单显示语言与主题子菜单。
双击该文本文件后，系统默认的 Windows Notepad 打开并显示
`LiteArc nested archive test.`，已关闭此次测试标签，未修改文件。

## 范围与限制

Linux/macOS 默认打开接线已实现，本轮没有原生编译/运行；不能据 Windows 宣称全平台通过。
鼠标侧键通过 Flutter 指针事件测试，未用实体鼠标按键实测。
四个导出根、512 MiB/10,000 源条目/十分钟预算保持原规则；嵌套归档和外部打开共享预算。
外部应用的临时文件需使用完毕后由“临时文件”清理，外部编辑不会自动回写归档。

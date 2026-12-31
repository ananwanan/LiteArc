# LiteArc Windows 发布

当前提供 Flutter x64 portable 内部候选包，尚未完成公开发布验收。
旧 Qt 安装器、MSIX 及打包脚本已移至历史基线，主线暂不提供对应替代品。
详见 [发布准备](../../docs/development/flutter-release.md) 和
[Qt 基线](../../docs/development/qt-baseline.md)。

## Flutter x64 Alpha 候选包

在安装了 Flutter stable、MSVC x64、CMake、Ninja、Python 和 Perl 的 Windows
干净检出中执行。依赖脚本需先解析并重放原生源码。开发机和 GitHub runner
均可生成内部候选包。

```powershell
python scripts/resolve-dependencies.py --resolve-only --manifest out/dependencies/resolved-dependencies.json
python scripts/resolve-dependencies.py --replay-manifest out/dependencies/resolved-dependencies.json
./scripts/Package-Flutter-Windows.ps1 -VCRuntimeDirectory '<MSVC x64 redistributable CRT directory>'
$version = ((Get-Content frontend/flutter/pubspec.yaml | Select-String '^version: ').Line -replace '^version: ' -replace '\+.*$')
$base = 'out/artifacts/flutter-windows'
python scripts/flutter_windows_portable.py --version $version --verify "$base/LiteArc-$version-windows-x64-portable.zip"
```

要复用现有构建，传入 `-BuildDirectory`，仅使用已知来自相同干净候选提交的
Flutter x64 Release runner 目录。验证器检查文件清单、哈希、PE 架构、AOT ELF
架构和内嵌来源一致性。候选包的来源仍依赖可信构建记录和运行环境。
GitHub Actions 中可手动运行 **Flutter Windows candidate**，成功后下载内部候选包。
Production 可分发依赖、许可证、SBOM 和干净机器验收仍是发布门槛。

### 干净机器验收

分别使用 Windows 11 x64 与拟支持的 Windows 10 x64 版本的干净快照。用普通
本地用户执行，快照中不安装项目源码或缓存、Flutter、Qt、Visual Studio。
记录系统 build、用户类型、长路径设置、候选提交、ZIP SHA-256、步骤结果和证据。

1. 从可信构建记录复制 ZIP 的 SHA-256。用系统 PowerShell 运行
   `./scripts/Test-Flutter-WindowsPortable.ps1 -Archive <ZIP> -Sha256 <SHA256> -Destination <新目录>`。
   分别覆盖含中文、Emoji、空格的目录和超过 260 字符的路径。记录所用解包工具。
2. 关闭探测进程。通过 Explorer 双击 `LiteArc.exe`，检查窗口、系统文件选择与真实
   归档打开，随后检查目录树、虚拟列表、Unicode 搜索和排序。
3. 对照已知内容执行全部解压、选中解压、覆盖与取消。对支持的 ZIP、7z 及其他格式
   实际创建后重开。验证密码请求、错误密码和重试，比较输出文件哈希。
4. 从 Explorer 拖入和拖出文件，验证接收位置的内容。保持程序运行，从 Explorer
   打开第二个归档，检查单实例参数转交。
5. 带着临时导出正常关闭，再次启动并检查导出生命周期。验证预先放入输出目录的
   用户文件只在明确选择覆盖时变更。记录失败时原始文件和事务暂存状态。

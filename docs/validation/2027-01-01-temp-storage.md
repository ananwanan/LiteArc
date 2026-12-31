# 临时导出：总容量预算与自动清理

本轮替代旧“四个根、每份 512 MiB、交付后必须手动释放”的策略。此前 TAR 排查记录
[2027-01-01-tar-entry-open](2027-01-01-tar-entry-open.md) 保留当时的复现与结论。

## 行为

- 默认共享 **2 GiB 总额度**；无四份限制，单份使用剩余空间。按逻辑文件大小计费，
  每个根至少计 4 KiB，空导出同样占用额度。
- 解压 worker 预留剩余额度，所有退出路径结算实际输出。并发任务不能重复使用同一
  额度；失败、取消、异常及回滚后释放未使用的预留量，清理失败的内容继续计费。
- 对外打开或拖出的副本，最后一次在轻匣交付/复用后保留十分钟，然后后台清理。
  Windows 在删除任何同级文件前先检查整份导出的文件共享状态；占用时延期，超过
  三次失败仍会继续后台重试（退避至 30 秒）。手动清理仅作为可选入口。
- 当前解压任务、导航历史中的嵌套归档受保护。清理请求在解压进行中到达时延后至
  worker 完成。正常退出保留已交付副本的宽限期；启动按持久化时间回收过期目录，
  同时兼容旧 export-0..3。新目录使用随机名称，避免过期缓存指向另一份导出。
- 自动清理后再次双击会重新导出；重复拖出也会自动重新准备。容量不足时显示总容量
  与自动清理提示；错误面板仍保留可选的手动入口。
- C ABI v1 布局和导出符号保持不变，重新生成 binding 并记录新头文件摘要。

## 验证

Windows x64 / MSVC Release：

```powershell
./scripts/Invoke-Msvc.ps1 cmake --build out/build/dependency-upgrade-release/application --parallel 4
ctest --test-dir out/build/dependency-upgrade-release/application -R '^(core|archive|extraction|compression|application|metadata|temp_file_manager|c_api_consumer|c_api|browser_c_api)$' --output-on-failure
```

10 组全部通过，包含既有解压路径安全回归。新增 `temp_file_manager` 覆盖连续保留
12 份小文件、精确总容量、并发预留、实际解压超额与回滚、失败后额度恢复、运行中
延后清理、自动到期、复用续期、嵌套文件 hold、重启恢复、无关目录/链接保护，以及
Windows 文件被占用超过原来的三次尝试后，关闭句柄仍能自动删除；忙文件的同级
空闲文件在等待期间保持存在。时间测试使用构造器的一秒保留策略，生产默认十分钟。

Flutter 全套 50 项测试通过（启用真实 GNU/POSIX TAR 和嵌套 ZIP fixture）；随后新增
过期拖出自动重新准备用例，并重跑 desktop 测试与分析。真实 TAR 重复打开复用副本，
重新打开源归档后可创建第 5 份独立导出；缓存过期后的同次双击自动重建已有独立回归。
独立 Dart binding 29 项通过，包含真实导出、取消、shutdown、重启延迟读取及头文件
生成来源验证。`flutter analyze --no-pub` 无问题。

`flutter build windows --release --no-pub` 成功，输出
`frontend/flutter/build/windows/x64/runner/Release/LiteArc.exe`。
测试使用独立 fixture 临时目录，未手动删除用户现有临时文件。

## 边界

自动清理采用保留期及可观测的 OS 占用状态；Windows 无法判断一个已关闭文件句柄
的应用是否仍打算稍后重新打开，POSIX 锁也只是协作式锁。因此不承诺任意延迟读取
都安全，drag-end 也不作为复制完成证明。Linux/macOS 尚未原生补验。本轮未用真实
照片查看器或 Explorer 手势重复验收；真实 C ABI 测试与 Windows 文件共享句柄测试
不替代这些端到端操作。外部应用自行扩大文件的内容只能在下一次导出前重新计量，
不会为强行满足容量而提前删除受保护内容。

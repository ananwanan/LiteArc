# Qt 历史基线

Qt 前端、源码依赖、专用测试、打包脚本和 desktop CMake presets 已从 `main` 移除。
旧版保留在 [qt-baseline-2026-11-05](https://github.com/ananwanan/AnAnArchiver/tree/codex/qt-baseline-2026-11-05)，提交为
`53185742ad1e640b24da397cfa3544507af4edef`。主线不再提供 Qt 构建选项。

需要查阅或构建旧版时，在独立工作树中打开基线：

```sh
git fetch origin codex/qt-baseline-2026-11-05
git worktree add --detach ../LiteArc-qt-baseline origin/codex/qt-baseline-2026-11-05
```

随后按该工作树中的 README、AGENTS.md 和依赖说明准备工具链、依赖及构建。
不要在主线使用旧的 `desktop-release`、`desktop-developer`、`--qt` 或
`ANANARCHIVER_BUILD_QT` 等入口。基线仍需独立的依赖准备，不共享主线构建缓存。

主线开发见 [Flutter 指南](flutter.md)，发布见
[Windows 候选包](../../packaging/windows/README.md)。清理决策见
[ADR 0008](../architecture/0008-retire-qt.md)。历史验证记录保留原始命令及结果，
不代表这些入口仍可在主线运行，也不代表 Flutter 已通过相同验收。

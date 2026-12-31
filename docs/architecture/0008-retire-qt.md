# 0008 — Retire Qt from main

Status: accepted by the maintainer. This supersedes the temporary retention rule
in ADR 0007; it does not change Flutter platform or release acceptance results.

`main` contains one frontend: Flutter/Dart through the stable C ABI, C++ Application,
Core and libarchive. Remove `frontend/qt`, the Qt and Vulkan-Headers submodules,
Qt preparation/patching, Qt-specific build flags/presets, dependency resolution,
provenance fields, packaging scripts and CI jobs. Vulkan-Headers served only the
removed Qt source build. Keep Core/compiler/sanitizer jobs and the Flutter Windows
candidate workflow; retain their manual trigger policy.

The [Qt baseline](https://github.com/ananwanan/AnAnArchiver/tree/codex/qt-baseline-2026-11-05) remains at
`53185742ad1e640b24da397cfa3544507af4edef`. Use a separate worktree for historical
builds or comparisons; see [the baseline guide](../development/qt-baseline.md).
Later historical changes remain in Git history and are not copied into this baseline.

Preserve Flutter's original icons and license notices, and its one-time reading
of legacy user settings. Reading legacy configuration does not load Qt. Keep
native C ABI, archive safety, Unicode metadata and cancellation behavior intact.
Historical validation evidence keeps its original commands and conclusions.

The native resolver now selects only the archive/backend dependency graph.
`--qt`, `--core-only`, and their CMake wrappers are retired. Existing schema-1
backend-only snapshots remain readable; snapshots with retired top-level
dependencies fail validation. Resolve a new backend-only snapshot for a new build.
Qt build/provenance fields are no longer emitted. Use fresh native build directories
and dependency prefixes because the build recipe identity has changed; do not
relabel old compiled libraries. The Flutter package verifier validates the actual
native dependency list instead of requiring the removed `qt_source` field.

Windows portable candidate tooling remains available. Windows installer/MSIX,
Linux/macOS packaging and native acceptance remain pending. Removing the old
packagers does not implement replacements or complete F6.

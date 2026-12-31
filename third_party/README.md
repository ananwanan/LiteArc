# LiteArc build dependencies

Flutter/Dart is the only mainline frontend. Qt and Vulkan-Headers are no longer
submodules or build dependencies; historical instructions live in the
[Qt baseline](../docs/development/qt-baseline.md).

Use the official latest stable Flutter SDK and bundled Dart, with compatible
stable plugins. Record SDK/engine/Dart revisions, the application lockfile,
platform SDK and compiler. Core/C ABI builds need no GUI SDK. Flutter runners
invoke the same native CMake pipeline through `frontend/flutter/tool/build_native.py`.

## Native sources

Resolve the latest stable version from each designated upstream when initializing
or updating dependencies. Exclude drafts/prereleases; use stable tags where the
project releases by tag, or the default branch when no maintained release exists.
Resolve once before building, record actual versions/revisions and resolution time,
and replay that snapshot for the build. Do not silently downgrade on failures.
Gitlinks and manifests record one resolution, not a permanent version policy.
Mbed TLS nested sources follow their parent release's gitlinks.

| Submodule | Upstream | Selection policy | Purpose |
| --- | --- | --- | --- |
| libarchive | [libarchive/libarchive](https://github.com/libarchive/libarchive) | Latest stable official release | Project archive backend |
| zlib | [madler/zlib](https://github.com/madler/zlib) | Latest stable release | Deflate / ZIP / GZIP |
| bzip2 | [libarchive/bzip2](https://github.com/libarchive/bzip2) | Latest stable release | BZIP2 |
| XZ/liblzma | [tukaani-project/xz](https://github.com/tukaani-project/xz) | Latest stable release | LZMA / LZMA2 / XZ / 7z |
| Zstandard | [facebook/zstd](https://github.com/facebook/zstd) | Latest stable release | ZSTD |
| LZ4 | [lz4/lz4](https://github.com/lz4/lz4) | Latest stable release | LZ4 |
| Expat | [libexpat/libexpat](https://github.com/libexpat/libexpat) | Latest stable release | XAR XML metadata |
| Mbed TLS | [Mbed-TLS/mbedtls](https://github.com/Mbed-TLS/mbedtls) | Latest stable release with its matching framework submodule | AES / cryptographic digests without a system OpenSSL dependency |

## Initialize, replay and build

```sh
cmake -P scripts/init-dependencies.cmake
cmake --preset core-release
cmake --build --preset core-release
ctest --preset core-release
```

Windows outside a Developer Shell uses `scripts/Invoke-Msvc.ps1` for CMake.
The default superbuild builds backend/codecs from source into its own dependency
prefix. `core-debug` and `core-sanitizers` remain available. Flutter development
and Windows packaging instructions are linked from the root README.

To replay an existing backend-only snapshot without selecting newer releases:

```sh
python scripts/resolve-dependencies.py --replay-manifest <manifest.json>
python scripts/resolve-dependencies.py --verify --replay-manifest <manifest.json>
```

Add `--offline` when all recorded commits are available locally. Use
`--resolve-only --manifest <output.json>` to record a fresh upstream selection
without changing checkouts. Replay refuses dirty/unrecorded local source changes.
`--verify` performs read-only local checks. The old Qt and core-only switches are
removed because every current native resolution is backend-only. Historical
snapshots containing Qt are rejected; use the baseline checkout to replay them.

Source/toolchain/compile-option/build-recipe identities bind both the build
directory and compiled prefix. Qt retirement changes the recipe: use new build
directories and prefixes, without modifying old identities to bypass verification.
`ANANARCHIVER_USE_SYSTEM_LIBARCHIVE=ON` remains an explicit developer option and
records the selected system library separately. Official builds use bundled sources.

The manual Core CI resolves once for its compiler/sanitizer matrix; the Flutter
Windows candidate workflow covers its own source resolution and native/UI pipeline.
No Qt jobs or source downloads remain in mainline CI.

When an upstream release changes an API before the archive backend adapts to it,
compatibility fixes belong to the backend rather than the frontend. The build
obtains libarchive's latest stable release from its official repository.
`cmake/PrepareLibarchive.cmake` exports the verified official revision with
`git archive` and applies `cmake/patches/libarchive-compatibility.patch` only to
that generated source tree. The patch provides Mbed TLS 4 / TF-PSA-Crypto
compatibility and ZIP abort cleanup. The official submodule remains unchanged.
A patch that no longer applies fails explicitly, requiring review and retirement
of fixes already included upstream; the build does not silently omit fixes or
select an older backend.

Each configure independently reconstructs the expected complete tree from the
official revision and patch. Build verification checks every generated file,
directory and symbolic link against that attestation without rewriting it,
including files untouched by the patch. Edited, missing or added inputs are
rejected before build provenance is recorded.

Build provenance records the official base revision and patch SHA-256. Installation
and distribution packages include the matching patch at
`share/AnAnArchiver/libarchive-compatibility.patch`. To reproduce a build, use the
corresponding application source and recorded patch, replay its official source
manifest, and run CMake normally; the build applies and records the patch
automatically. Source or patch changes require a compatible new build directory
and dependency prefix.

Historical fork fixes and audits are recorded in
`docs/validation/2026-10-11-dependency-resolution.md`; they do not establish that
an official release contains those changes. A source switch requires new source
resolution, build provenance, and regression evidence.

Mbed TLS and TF-PSA-Crypto Git checkouts require generated C/header sources which
release tarballs may already contain. The superbuild enables their upstream
generators, writing output to build directories. Install Perl and current stable
Python `jinja2` and `jsonschema` packages before building; the resolver itself
uses only Python's standard library. Windows can use Git for Windows' Perl by
adding its discovered `usr/bin` directory to the current process PATH, or select
an installed Perl using `PERL_EXECUTABLE`. CI provisions these generator tools
before configuring dependencies.

`cmake/vendor/zlib` and `cmake/vendor/bzip2` contain build descriptions only.
The zlib adapter avoids source-header mutation during dependency configuration.
The current bzip2 source uses the project's CMake build adapter. Codec source code stays
in its original submodule.


Use supported current C++23 compilers, CMake, Ninja, Python and platform SDKs.
Keep all upstream LICENSE/COPYING notices for distributed components. Flutter's
`litearc-build` records and license views describe the actual native and Flutter
payload. `share/AnAnArchiver` remains the compatibility data location.

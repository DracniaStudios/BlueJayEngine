# Tests

Source: `Source/Tests/` (`CMakeLists.txt`, `core/FrameStatsTests.cpp`, `core/MemoryTests.cpp`, `core/VersionTests.cpp`)

## Purpose

Small standalone test executables and two build-rule checks, registered with CTest. Built when `BLUEJAY_BUILD_TESTS` is `ON`, which is now the default; the root `CMakeLists.txt` then calls `enable_testing()`. There is no test framework; each file has its own `Check(bool, const char*)` helper and returns non-zero on failure.

## Tests

| CTest name | Source | What it checks |
| --- | --- | --- |
| `bluejay.core.version` | `core/VersionTests.cpp` | `kVersionMajor/Minor/Patch` match the `BLUEJAY_VERSION_*` macros, and `VersionString()` links and matches `BLUEJAY_VERSION_STRING`. |
| `bluejay.core.memory` | `core/MemoryTests.cpp` | `Arena`: alignment, non-overlapping blocks, `reset`, `bad_alloc` when full. `PoolAllocator`: slot alignment and overlap (12-byte `Vec3` regression), slot reuse, constructor/destructor calls (`Counted`), 32-byte `OverAligned` slots, `bad_alloc` when full. |
| `bluejay.core.frame_stats` | `core/FrameStatsTests.cpp` | `FrameStats`: only frames over 2x budget are hitches; `BeginMeasure` drops earlier frames and zeroes the counters; `AppendCSV` writes no file without frames, then one header and a row per call with the over-budget, hitch, counter and `RunInfo` columns. |
| `flythrough` (label `benchmark`) | `examples/CMakeLists.txt` | Runs `simple_renderer --flythrough --seconds 10`. Fails if the app exits non-zero, including exit code 2 when a shader compile or buffer realloc happens after warmup. Needs a display and a Vulkan GPU. |
| `bluejay.public_headers_clean.<module>` | `cmake/CheckPublicHeaders.cmake` | No backend (third-party) headers in the module's public headers. |
| `bluejay_header_check` (object library) | generated | Every public header compiles on its own. |

## Dependencies

- [Core](Runtime/Core.md) (`ArenaAllocator.h`, `FrameStats.h`, `PoolAllocator.h`) and [Version](Version.md) (`BlueJay.h`), via `BlueJay::Engine`.

## Known gaps

- The header rules only cover `BLUEJAY_MODULES`, which is just `Core`. Application, InputSystem and Rendering have no tests or header checks.
- No tests for `Clock`, `FixedTimestep`, the math in `Core.h`, `FrameStats::WriteHitchesCSV`, the `GPUCreate` wrappers, or the software renderer.
- `BLUEJAY_BUILD_TESTS` defaulting to `ON` contradicts the root `CMakeLists.txt` comment that importing BlueJay adds only the library, with no tests.
- The `flythrough` test is registered only when examples are built, and cannot run on a headless CI machine.

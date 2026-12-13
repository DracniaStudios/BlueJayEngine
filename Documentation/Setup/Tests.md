# Tests

Unit tests are small executables registered with CTest; each returns non-zero on failure. Two CMake rules also check that public headers stay backend-free and compile on their own.

## Set it up

`BLUEJAY_BUILD_TESTS` is ON by default, which also calls `enable_testing()` at the root. Build, then run `ctest --test-dir out/build/x64-debug`. Add `-L benchmark` for only the fly-through, or `-LE benchmark` to skip it.

## Files and why

| File | Test name | What it checks | Why |
| --- | --- | --- | --- |
| `Source/Tests/core/VersionTests.cpp` | `bluejay.core.version` | Version macros match `BlueJay::VersionString()`. | Catches a stale generated header or a mismatched library. |
| `Source/Tests/core/MemoryTests.cpp` | `bluejay.core.memory` | `Arena` and `PoolAllocator`: alignment, slot reuse, constructor and destructor calls. | Allocator bugs corrupt memory silently, far from the cause. |
| `Source/Tests/core/FrameStatsTests.cpp` | `bluejay.core.frame_stats` | Hitch threshold, `BeginMeasure`, CSV header and rows. | The benchmark's numbers are only useful if the maths is right. |
| `Source/Tests/CMakeLists.txt` | `bluejay.public_headers_clean.<Module>` | Runs `cmake/CheckPublicHeaders.cmake` on each module in `BLUEJAY_MODULES`. | Keeps SDL and other backend headers out of public headers. |
| same | `bluejay_header_check` (build target) | Compiles one generated `.cpp` per public header. | A header with a missing include fails the build instead of a game's build. |
| `examples/CMakeLists.txt` | `flythrough` (label `benchmark`) | 10 s fly-through; fails on exit code 2. | See [Profiling and benchmarks](Profiling.md). |

The tests use a tiny `Check(ok, what)` helper instead of a framework. Add a framework once there are enough tests to need fixtures or filtering.

# Tests

Source: `Source/Tests/` (`CMakeLists.txt`, `core/MemoryTests.cpp`, `core/VersionTests.cpp`)

## Purpose

Small standalone test executables and two build-rule checks, registered with CTest. Built only when `BLUEJAY_BUILD_TESTS` is `ON` (default `OFF`). There is no test framework; each file has its own `Check(bool, const char*)` helper and returns non-zero on failure.

## Tests

| CTest name | Source | What it checks |
| --- | --- | --- |
| `bluejay.core.version` | `core/VersionTests.cpp` | `kVersionMajor/Minor/Patch` match the `BLUEJAY_VERSION_*` macros, and `VersionString()` links and matches `BLUEJAY_VERSION_STRING`. |
| `bluejay.core.memory` | `core/MemoryTests.cpp` | `Arena`: alignment, non-overlapping blocks, `reset`, `bad_alloc` when full. `PoolAllocator`: slot alignment and overlap (12-byte `Vec3` regression), slot reuse, constructor/destructor calls (`Counted`), 32-byte `OverAligned` slots, `bad_alloc` when full. |
| `bluejay.public_headers_clean.<module>` | `cmake/CheckPublicHeaders.cmake` | No backend (third-party) headers in the module's public headers. |
| `bluejay_header_check` (object library) | generated | Every public header compiles on its own. |

## Dependencies

- [Core](Runtime/Core.md) (`ArenaAllocator.h`, `PoolAllocator.h`) and [Version](Version.md) (`BlueJay.h`), via `BlueJay::Engine`.

## Known gaps

- The header rules only cover `BLUEJAY_MODULES`, which is just `Core`. Application, InputSystem and Rendering have no tests or header checks.
- No tests for `Clock`, `FixedTimestep`, `FrameStats`, the math in `Core.h`, or the software renderer.

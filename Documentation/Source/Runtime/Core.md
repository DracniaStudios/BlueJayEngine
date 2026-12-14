# Core

Source: `Source/Runtime/Core/` (`Core.h`, `Clock.h`, `FrameStats.h`, `FrameStats.cpp`, `ArenaAllocator.h`, `PoolAllocator.h`)

## Purpose

Math types, primitive meshes, frame timing, frame-time statistics and the two memory allocators. `Core` is the only module listed in `BLUEJAY_MODULES` in the root `CMakeLists.txt`, so it is the only one covered by the install rules and the header tests.

## Public API

### Math and geometry (`Core.h`, global namespace)

| Type / function | Description |
| --- | --- |
| `Vector2` | `x`, `y` floats with component-wise `+ - * /`. |
| `Vector3` | `x`, `y`, `z` floats with component-wise `+ - * /` and scalar `+ - * /`. |
| `DotProduct`, `CrossProduct`, `Normalize` | `Vector3` helpers. `Normalize` returns the input unchanged if its length is 0. |
| `Matrix4x4` | Row-major `float matrix[4][4]`, identity by default, column-vector convention (`p' = M * p`). Has `operator*`. |
| `Translation`, `RotationX`, `RotationY` | Build transform matrices. Angles in radians. |
| `Perspective(fovY, aspect, zn, zf)` | Right-handed, camera looks down -Z, clip depth in [0, 1]. |
| `TransformPoint(M, p, wOut)` | Multiplies a point by `M`; writes `w` to `wOut` if given. |
| `Triangle` | Vertex indices `a`, `b`, `c` and a `Vector3 color`. Counter-clockwise from outside. |
| `ScreenVertex` | Pixel `x`, `y` and NDC depth `z` (0..1). |
| `Mesh` | `std::vector<Vector3> vertices`, `std::vector<Triangle> triangles`. |
| `Color4` | `unsigned int r, g, b, a` (0-255) with clamped `+` and `-`. |
| `MakeCube()`, `MakeCube(zp, zm, xp, xm, yp, ym)` | Unit cube from -1 to 1, default or per-face colours. |
| `MakePyramid()`, `MakePyramid(zp, zm, xp, xm, ym)` | Square-based pyramid, default or per-face colours. |

### Timing (`Clock.h`)

| Type | Members |
| --- | --- |
| `Clock` | `float Tick()` returns seconds since the previous `Tick()` (steady clock) and stores it in `DeltaTime`. |
| `FixedTimestep` | `explicit FixedTimestep(int ticksPerSecond = 60)`, `SetRate(int)`, `StepSeconds()`, `Accumulate(float deltaTime)`, `bool Step()`, `float Alpha()`. The backlog is capped at 5 steps so a stall drops time instead of bursting catch-up ticks. |

### Frame statistics (`FrameStats.h`)

| Member | Description |
| --- | --- |
| `BlueJay::Stats::shaderCompiles`, `BlueJay::Stats::bufferReallocs` | Global `std::atomic<uint32_t>` counters, written to the CSV. Meant to read zero during gameplay. Bumped by `BlueJay::GPU::CreateGraphicsPipeline` and `BlueJay::GPU::CreateBuffer` in [Rendering](Rendering.md). |
| `struct Hitch` | `frame` (index), `atSeconds` (elapsed time), `ms` (frame time). |
| `struct RunInfo` | Strings `build`, `commit`, `driver`, `resolution`, `presentMode`, written as context columns. |
| `FrameStats::BudgetMs`, `FrameStats::HitchMs` | 16.67 ms (60 FPS) and 33.3 ms (30 FPS). |
| `FrameStats()` | Reserves room for 10 minutes of frames at 60 FPS. |
| `bool Record(double frameMs)` | Stores a frame time; returns `true` if it exceeds `HitchMs`. Does not store a `Hitch`. |
| `bool Record(double frameMs, uint64_t frameIndex, double elapsedSeconds)` | Same, and also stores a `Hitch` when the frame exceeds `HitchMs`. `Run()` uses this one. |
| `void Reset()` | Clears recorded frames and hitches. |
| `void BeginMeasure()` | Starts the measured run: calls `Reset()` and zeroes both counters, so the CSV row covers gameplay only. `Run()` calls it once when warmup ends. |
| `bool AppendCSV(path, runName, const RunInfo&) const` | Appends one row: frames, average, 1% and 0.1% lows in ms and FPS, counts over budget and hitch, the two counters, then the `RunInfo` columns. Writes the header for a new file. Returns `false` if no frames were recorded or the file cannot be opened. |
| `bool WriteHitchesCSV(path, runName) const` | Appends one `run,frame_index,elapsed_seconds,ms` row per stored hitch, with a header for a new file. Returns `false` if there are no hitches or the file cannot be opened. |
| `InGameCompiles()`, `InGameReallocs()` | Current values of the two global counters. `Run()` exits with code 2 if either is non-zero at the end. |

### Memory (`BlueJay::Memory`)

| Type | Members |
| --- | --- |
| `Arena` | `explicit Arena(size_t bytes)`, `void* allocate(size_t bytes, size_t alignment = alignof(std::max_align_t))`, `void reset() noexcept`. Throws `std::bad_alloc` when full. Not copyable. |
| `PoolAllocator<Object, ObjectCount>` | `Object* construct(Args&&...)`, `void destroy(Object*) noexcept`. Fixed slot count with an intrusive free list. Throws `std::bad_alloc` when full. Not copyable or movable. |

## Dependencies

Standard library only. No other engine module or third-party library.

## Known gaps

- `Color4::operator-` underflows: `clamp` only caps values above 255, so a negative channel wraps and clamps to 255 instead of 0.
- Math types live in the global namespace and have no `Vector2`/`Vector3` length, lerp or quaternion helpers; there is no `RotationZ`.
- `Arena` and `PoolAllocator` have no name, high-water mark or Tracy memory hooks.
- `ArenaAllocator.h` and `PoolAllocator.h` use `#pragma once` only; the other headers also carry include guards.
- `FrameStats`, `Hitch` and `RunInfo` are in the global namespace, while the counters are in `BlueJay::Stats`.
- `InGameCompiles()` and `InGameReallocs()` read the process-wide counters, not anything owned by the `FrameStats` instance.
- `WriteHitchesCSV` has no test.

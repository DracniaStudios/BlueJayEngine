# Profiling and benchmarks

Tracy shows where each frame's CPU time goes, `FrameStats` turns a run into CSV rows, and the fly-through turns that into a pass/fail benchmark. This is Step 1 of the renderer plan: measure before building anything that costs frame time.

## Set it up

1. Configure and build `x64-profile` (Tracy on).
2. Start the Tracy profiler UI, the same version as `Source/ThirdParty/tracy`, and click Connect.
3. Run `simple_renderer --flythrough` from `out/build/x64-profile/Build/`. Optional flags: `--seconds <n>`, `--run <name>`, `--csv <path>`.
4. Read `frametimes_v2.csv` and `hitches.csv` in the working folder. Exit code 2 means a counter was above zero after warmup.
5. Or run it as a test: `ctest --test-dir out/build/x64-profile -L benchmark` (10 s run).

## Files and functions

| File | Function or type | What it does | Why |
| --- | --- | --- | --- |
| `Source/Runtime/Application/Application.cpp` | Tracy zones, `FrameMark`, `TracyPlot`, `TracyMessageC` | Zones per loop step; plots "Frame ms", "Shader compiles", "Buffer reallocs"; a red "Hitch" message with the frame index. | Shows which step a slow frame spent its time in. |
| same | `frameIndex`, `measuring` | Frame number from launch; false until warmup ends. | The index ties a hitch row, a Tracy message and a GPU capture label together. |
| same | exit code | 2 when `InGameCompiles()` or `InGameReallocs()` is above 0. | A benchmark that cannot fail would not catch a pipeline created mid-frame. |
| `Source/Runtime/Core/FrameStats.h/.cpp` | `BlueJay::Stats::shaderCompiles`, `bufferReallocs` | Atomic counters bumped by the GPU wrappers. | Atomics, because pipelines will be created on job threads. |
| same | `BeginMeasure()` | Clears recorded frames and hitches and zeroes both counters. | Load and warmup are excluded, so the counters mean "created during gameplay". |
| same | `Record(frameMs, frameIndex, elapsed)` | Stores the frame; frames over `HitchMs` (33.3 ms, 2x budget) also go in the hitch list. | Hitches are what players feel, so they are listed individually. |
| same | `AppendCSV(path, runName, RunInfo)` | Appends one row: frames, average, 1% and 0.1% lows (ms and fps), frames over 16.67 and 33.3 ms, counters, build, commit, driver, resolution, present mode. Writes the header for a new file. | Lows show stutter that the average hides; the context columns make rows comparable weeks apart. |
| same | `WriteHitchesCSV(path, runName)` | Appends `run,frame_index,elapsed_seconds,ms` per hitch. | Says which frames to open in Tracy or RenderDoc. |
| same | `RunInfo`, `Hitch` | Structs for the context columns and one hitch. | Keeps `AppendCSV`'s signature short. |
| `examples/SimpleRenderer/main.cpp` | flag parsing | `--flythrough` sets 30 s, run name and scripted camera; the others override. | Same binary for manual play and benchmarks. |
| `examples/CMakeLists.txt` | `add_test(flythrough ...)`, label `benchmark` | Runs a 10 s fly-through under CTest. | Lets the benchmark run from CI or one command. |

"1% low" here is the average of the slowest 1% of frames, not the 99th percentile. Benchmark runs use the immediate or mailbox present mode, so frame times show headroom instead of a flat 16.67 ms.

## Known gaps

`frameMs` comes from `Clock::Tick()` at the top of the loop, so it measures the previous iteration; the hitch message is emitted just before `FrameMark`, which places it at the boundary of the slow frame rather than inside it. SDL3 GPU has no timestamps, so per-pass GPU time comes only from RenderDoc, Nsight or RGP captures until the Vulkan port.

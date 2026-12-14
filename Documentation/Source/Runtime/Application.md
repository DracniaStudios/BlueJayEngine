# Application

Source: `Source/Runtime/Application/` (`Application.h`, `Application.cpp`)

## Purpose

Owns the window, input and main loop. A game derives from `Game`, fills an `AppConfig`, and calls `Run()`. `Run()` also drives the fixed-rate simulation tick, frame-time statistics and Tracy zones.

## Public API

### `struct AppConfig`

| Field | Default | Meaning |
| --- | --- | --- |
| `title` | `"BlueJay"` | Window title. |
| `bindingsFile` | `"bindings.cfg"` | Input bindings file, loaded at start and saved after a rebind. |
| `statsFile` | `"frametimes_v2.csv"` | CSV file that `FrameStats::AppendCSV` appends one row to at exit. |
| `hitchFile` | `"hitches.csv"` | CSV file that `FrameStats::WriteHitchesCSV` appends one row per hitch to at exit. |
| `runName` | `"manual"` | Value of the `run` column in the stats CSV. |
| `benchmarkSeconds` | `0.0f` | If > 0, switch to the benchmark present mode and quit after `warmupSeconds + benchmarkSeconds`. |
| `warmupSeconds` | `1.0f` | Frames before this time are not recorded in `FrameStats`. |
| `fixedUpdateRate` | `60` | `Game::FixedUpdate` calls per second. |
| `rebindable` | empty | Action ids that F1, F2, ... rebind, in order (see [InputSystem](InputSystem.md)). |
| `captureMouse` | `true` | Puts the window in relative mouse mode. |

### `class Game`

| Member | Description |
| --- | --- |
| `virtual void FixedUpdate(float fixedDeltaTime)` | Simulation step at `fixedUpdateRate`. Runs 0..n times per frame, so it should not read "pressed this frame" input. Default does nothing. |
| `virtual bool Update(float deltaTime) = 0` | Per-frame input and camera work. Return `false` to quit. |
| `virtual void Render(Renderer& renderer) = 0` | Draws the frame into the software [Renderer](Rendering.md). |
| `virtual void EnableFlyThrough()` | Optional scripted camera for benchmark runs. Default does nothing. |
| `float FixedAlpha() const` | 0..1 position of the current frame between the last two fixed steps, for interpolating in `Render`. |

### `int Run(const AppConfig& config, Game& game)`

Returns the process exit code: `1` if window, GPU device or framebuffer creation fails, `2` if any shader compile or buffer realloc was counted after warmup, otherwise `0`. Before the loop it calls `Window::UseBenchmarkPresentMode` when `benchmarkSeconds > 0` and logs the mode it got.

Each frame it polls SDL events through `BindingHotkeys::ProcessEvent`, ticks the `Clock`, and calls `FrameStats::BeginMeasure` once when `warmupSeconds` has passed. From then on it records the frame time with its frame index and elapsed time, logs each hitch with `SDL_Log` and `TracyMessageC`, and plots frame ms and the two `BlueJay::Stats` counters to Tracy. It then calls `InputSystem::Update`, `Game::Update`, `Game::FixedUpdate` (0..n times), `Game::Render`, and `Window::Present(pixels, frameIndex)`, each in its own Tracy zone.

At exit it builds a `RunInfo` (build config, git commit, GPU driver, `640x320`, present mode), writes the stats row and the hitch rows, checks the counters, and calls `InputSystem::Shutdown`.

## Dependencies

- [Core](Core.md): `Clock`, `FixedTimestep`, `FrameStats`, `RunInfo`.
- [InputSystem](InputSystem.md): `InputSystem`, `BindingHotkeys`.
- [Rendering](Rendering.md): `Renderer`, `Window`, `SCREEN_WIDTH`, `SCREEN_HEIGHT`.
- [Version](../Version.md): `BLUEJAY_GIT_COMMIT` from `<Core/Version.h>`; `BLUEJAY_BUILD_CONFIG` is a private compile definition of `bluejay_engine`.
- ThirdParty: SDL3, Tracy (`tracy/Tracy.hpp`).

## Known gaps

- The comment above `Game` says `FixedUpdate` runs before `Update`, but `Run()` calls `Update` first and `FixedUpdate` after it.
- `EnableFlyThrough()` is declared but `Run()` never calls it; the `SimpleRenderer` example calls it itself for `--flythrough`.
- The render size is fixed by `SCREEN_WIDTH` x `SCREEN_HEIGHT` (640x320); `AppConfig` has no resolution field, and the `RunInfo` resolution is built from those constants.
- `Run()`, `Game` and `AppConfig` are in the global namespace, unlike `BlueJay::Memory` and `BlueJay::GPU`.
- `Application.cpp` calls `std::snprintf` without including `<cstdio>`; it compiles only through a transitive include.
- No `BLUEJAY_HEADLESS` path: `Run()` always creates a window and GPU device, so the server build cannot use it yet.
- Hitches are logged with `SDL_Log`; there is no engine logging layer yet.

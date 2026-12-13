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
| `statsFile` | `"frametimes.csv"` | CSV file that `FrameStats::AppendCSV` appends one row to at exit. |
| `runName` | `"manual"` | Value of the `run` column in the stats CSV. |
| `benchmarkSeconds` | `0.0f` | If > 0, quit after `warmupSeconds + benchmarkSeconds`. |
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

Returns the process exit code: `1` if window, renderer or texture creation fails, otherwise `0`. Each frame it polls SDL events through `BindingHotkeys::ProcessEvent`, ticks the `Clock`, calls `FrameStats::BeginMeasure` once when `warmupSeconds` has passed, records the frame time from then on (plotting it and the two `BlueJay::Stats` counters to Tracy), then calls `InputSystem::Update`, `Game::Update`, `Game::FixedUpdate` (0..n times), `Game::Render`, and `Window::Present`. At exit it writes the stats CSV row and calls `InputSystem::Shutdown`.

## Dependencies

- [Core](Core.md): `Clock`, `FixedTimestep`, `FrameStats`.
- [InputSystem](InputSystem.md): `InputSystem`, `BindingHotkeys`.
- [Rendering](Rendering.md): `Renderer`, `Window`, `SCREEN_WIDTH`, `SCREEN_HEIGHT`.
- ThirdParty: SDL3, Tracy (`tracy/Tracy.hpp`).

## Known gaps

- The comment above `Game` says `FixedUpdate` runs before `Update`, but `Run()` calls `Update` first and `FixedUpdate` after it.
- `EnableFlyThrough()` is declared but `Run()` never calls it, even when `benchmarkSeconds > 0`.
- The render size is fixed by `SCREEN_WIDTH` x `SCREEN_HEIGHT` (640x320); `AppConfig` has no resolution field.
- `Run()`, `Game` and `AppConfig` are in the global namespace, unlike `BlueJay::Memory`.
- Hitches are logged with `SDL_Log`; there is no engine logging layer yet.

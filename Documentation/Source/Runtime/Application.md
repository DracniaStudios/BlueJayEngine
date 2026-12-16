# Application

Source: `Source/Runtime/Application/` (`Application.h`, `Application.cpp`, `FrameLimiter.h`, `FrameLimiter.cpp`)

## Purpose

Owns the window, input and main loop. A game derives from `Game`, fills an `AppConfig`, and calls `Run()`. `Run()` also drives the fixed-rate simulation tick, the frame packet pipeline (Extract, Prepare, Record), frame pacing, frame-time statistics and Tracy zones.

## Public API

### `struct AppConfig`

| Field | Default | Meaning |
| --- | --- | --- |
| `title` | `"BlueJay"` | Window title. |
| `bindingsFile` | `"bindings.cfg"` | Input bindings file, loaded at start and saved after a rebind. |
| `statsFile` | `"frametimes_v2.csv"` | CSV file that `FrameStats::AppendCSV` appends one row to at exit. |
| `hitchFile` | `"hitches.csv"` | CSV file that `FrameStats::WriteHitchesCSV` writes at exit. |
| `runName` | `"manual"` | Value of the `run` column in the stats CSV. |
| `benchmarkSeconds` | `0.0f` | If > 0, quit after `warmupSeconds + benchmarkSeconds`. |
| `warmupSeconds` | `1.0f` | Frames before this time are not recorded in `FrameStats`. |
| `fixedUpdateRate` | `60` | `Game::FixedUpdate` calls per second. |
| `rebindable` | empty | Action ids that F1, F2, ... rebind, in order (see [InputSystem](InputSystem.md)). |
| `captureMouse` | `true` | Puts the window in relative mouse mode. |
| `frameRateLimit` | `60.0f` | Frame cap in frames per second, enforced by `FrameLimiter` before input is sampled; 0 is no cap. |
| `uncapped` | `false` | Benchmark mode: no frame cap and the fastest present mode (immediate, else mailbox). |
| `headless` | `false` | No window, GPU or local input; only fixed ticks run, paced at `fixedUpdateRate`. Forced on by `BLUEJAY_HEADLESS`. |
| `maxFixedTicks` | `0` | If > 0, quit after this many fixed ticks and print `Game::SimulationHash()`. |
| `frameArenaBytes` | `1 MiB` | Size of each frame arena (one per frame in flight). |

### `class Game`

| Member | Description |
| --- | --- |
| `virtual void Load(MeshLibrary& meshes)` | Once before the first frame: add meshes and keep their ids. Default does nothing. |
| `virtual bool Update(float deltaTime) = 0` | Per-frame input and camera work. Return `false` to quit. |
| `virtual void ApplyCommand(uint32_t tick)` | Before each `FixedUpdate`: apply the input commands stamped for that tick. Default does nothing. |
| `virtual void FixedUpdate(float fixedDeltaTime) = 0` | Simulation step at `fixedUpdateRate`. Runs 0..n times per frame, so it should not read "pressed this frame" input. |
| `virtual void Extract(FramePacket& packet, Arena& frameArena, float fixedAlpha) = 0` | Fills the frame packet, the only thing the [renderer](Rendering.md) reads. `fixedAlpha` (0..1) is the position between the last two fixed ticks, for interpolation. |
| `virtual void EnableFlyThrough()` | Optional scripted camera for benchmark runs. Default does nothing. |
| `virtual uint64_t SimulationHash() const` | Hash of the simulated state, printed when `maxFixedTicks` is set. Default returns 0. |

### `int Run(const AppConfig& config, Game& game)`

Returns the process exit code: `1` if window, renderer or texture creation fails, `2` if shaders compiled or buffers reallocated after warmup, otherwise `0`. Before the first frame it calls `Game::Load`. Each frame it waits on the `FrameLimiter`, polls SDL events through `BindingHotkeys::ProcessEvent`, ticks the `Clock`, calls `FrameStats::BeginMeasure` once when `warmupSeconds` has passed, records the frame time from then on (plotting it and the two `BlueJay::Stats` counters to Tracy), then calls `InputSystem::Update`, `Game::Update`, `Game::ApplyCommand` + `Game::FixedUpdate` (0..n times), `Game::Extract`, `PrepareFrame`, `RecordFrame` and `Window::Present`. At exit it prints the simulation hash (if `maxFixedTicks` is set), writes the stats CSV rows and calls `InputSystem::Shutdown`.

With `headless` set (or in a `BLUEJAY_HEADLESS` build) it instead calls `Game::Load`, then runs `ApplyCommand` + `FixedUpdate` once per tick until `maxFixedTicks`, and prints the hash in the same format as a windowed run.

## Dependencies

- [Core](Core.md): `Arena`, `Clock`, `FixedTimestep`, `FrameStats`.
- [InputSystem](InputSystem.md): `InputSystem`, `BindingHotkeys`.
- [Rendering](Rendering.md): `FramePacket`, `MeshLibrary`, `PrepareFrame`, `RecordFrame`, `Renderer`, `Window`, `SCREEN_WIDTH`, `SCREEN_HEIGHT`.
- ThirdParty: SDL3, Tracy (`tracy/Tracy.hpp`).

## Known gaps

- `EnableFlyThrough()` is declared but `Run()` never calls it, even when `benchmarkSeconds > 0`.
- The render size is fixed by `SCREEN_WIDTH` x `SCREEN_HEIGHT` (640x320); `AppConfig` has no resolution field.
- `Run()`, `Game` and `AppConfig` are in the global namespace, unlike `BlueJay::Memory`.
- Hitches are logged with `SDL_Log`; there is no engine logging layer yet.

# Application loop

`Run()` owns the window, input and the main loop; a game only implements `Game` and fills in an `AppConfig`. This keeps every game on the same frame order, the same fixed tick and the same instrumentation.

## Set it up

1. Derive from `Game` and implement `Update` and `Render`. Override `FixedUpdate` for simulation and `EnableFlyThrough` for a benchmark camera.
2. In `main`, fill an `AppConfig` and call `return Run(config, game);`. `examples/SimpleRenderer/main.cpp` is the reference.

## Frame order

Each loop iteration in `Run()` does, in order: Tracy frame-start message, **Events** (`SDL_PollEvent` into `BindingHotkeys::ProcessEvent`), frame timing and stats, `FrameMark`, **Update** (`InputSystem::Update`, then `Game::Update`), **FixedUpdate** (0..n times), **Render** (`Game::Render`), **Present** (`Window::Present`). Each bold step is a Tracy zone of that name.

## Files and functions

| File | Function or type | What it does | Why |
| --- | --- | --- | --- |
| `Source/Runtime/Application/Application.h` | `AppConfig` | Title, bindings file, CSV paths, run name, benchmark length, warmup, fixed rate, rebindable actions, mouse capture. | All per-game settings in one struct, so `Run()` needs no game-specific code. |
| same | `Game` | `FixedUpdate`, `Update`, `Render`, `EnableFlyThrough`, `FixedAlpha()`. | The only thing a game must provide. `Run()` is a friend so it can set `FixedAlpha()`. |
| `Source/Runtime/Application/Application.cpp` | `Run(config, game)` | Initialises the window, input and renderer, runs the loop, writes the CSVs, returns the exit code. | One loop for every game means the measurements mean the same thing everywhere. |
| `Source/Runtime/Core/Clock.h` | `Clock::Tick()` | Seconds since the previous tick (`steady_clock`). | Drives `deltaTime` for `Update` and the frame time for the stats. |
| same | `FixedTimestep` | `Accumulate`, `Step`, `StepSeconds`, `Alpha`. Caps catch-up at 5 steps. | Simulation runs at a fixed rate whatever the frame rate, and identically with rendering off. |

## AppConfig fields worth knowing

| Field | Default | Meaning |
| --- | --- | --- |
| `fixedUpdateRate` | 60 | `FixedUpdate` calls per second. |
| `warmupSeconds` | 1.0 | Frames before this are not measured (startup and loading). |
| `benchmarkSeconds` | 0 | Above 0, `Run()` quits after warmup plus this many seconds and switches to the benchmark present mode. |
| `statsFile` / `hitchFile` | `frametimes_v2.csv` / `hitches.csv` | Where the summary row and hitch rows are appended. |
| `runName` | `manual` | First column of both CSVs. |

Read "pressed this frame" input in `Update`, never in `FixedUpdate`: the fixed step can run zero or several times in one frame.

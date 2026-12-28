# Architecture review, 2026-12-28

Reviewed: `origin/main` at `71489ae`, unchanged since the 2026-12-14 review. Skill: `improve-codebase-architecture`, run unattended, so every deepening candidate is written up and none has been grilled. The skill's sub-agent exploration step was done inline: the in-scope code is about 7,000 lines and the Runtime, Tests, example and build files were read in full again this run (the Editor files, unchanged on `main`, were sampled). The visual version of the same candidates is `architecture.html` in this folder.

Scope came from the commit history. `main` has no commits since 2026-12-13, so the hot spots are the same as before: the renderer steps 1 to 1.5 (PR #5) in `Rendering/Window.{h,cpp}`, `Rendering/GPUCreate.{h,cpp}`, `Core/FrameStats.{h,cpp}` and `Application/Application.cpp`. Renderer steps 2 to 3.9 live on `origin/renderer/experimental` (eleven commits ahead of `main`, head of 2026-12-26) and are not reviewed until they reach `main`. The repo still has no `CONTEXT.md` and no ADRs; domain terms come from the Roadmap and the code ("fixed tick", "framebuffer", "measured run", "hitch", "action"). The seven candidates are the same as 2026-12-21. This run adds evidence to candidates 2, 3, 4 and 6 and changes no strength.

Vocabulary is from the `codebase-design` skill: module, interface, implementation, depth, seam, adapter, leverage, locality.

## Candidate 1: Put the platform behind one seam with two adapters

**Strength:** Strong. **Dependency category:** ports & adapters. **Status:** carried over from 2026-12-14, unchanged.

**Files:** `Source/Runtime/Application/Application.cpp`, `Source/Runtime/Rendering/Window.{h,cpp}`, `Source/Runtime/InputSystem/InputSystem.cpp`, `Source/Runtime/InputSystem/BindingHotkeys.cpp`, `CMakeLists.txt:24-26,142-144`.

**Problem.** SDL is reached from four modules: `Window` (video, now also the GPU device), `InputSystem` (keyboard, gamepad), `BindingHotkeys` (events, scancodes) and `Run` (event pump, `SDL_Log`). `BLUEJAY_HEADLESS` has no seam to switch. Since step 1.5 `Window::InitRenderer` has required a Vulkan GPU device (`Window.cpp:48-59`), so the server build cannot start on a machine without a GPU. SDL's lifetime is also split: `Window::Init` starts video and gamepad (`Window.cpp:32`), `InputSystem::Init` starts the gamepad subsystem again (`InputSystem.cpp:41`), and `Run` has to order the two shutdowns by hand (`Application.cpp:137`).

**Solution.** One platform module owns what SDL does for the loop: pump events into an input snapshot, report quit, present a framebuffer. `Run` talks only to that interface. The SDL adapter holds today's code; a null adapter presents nothing and returns scripted or empty input.

**Wins.**
- Two adapters, so the seam is real.
- `BLUEJAY_HEADLESS` selects an adapter.
- Locality: SDL lives in one module.
- Frame loop testable in CI.

**Before:** `Run` → `Window`, `InputSystem`, `BindingHotkeys`, `SDL_PollEvent`; each reaches SDL on its own.
**After:** `Run` → Platform interface → {SDL adapter | Null adapter}.

## Candidate 2: Deepen InputSystem into an action map the game owns

**Strength:** Strong. **Dependency category:** in-process. **Status:** carried over, new evidence.

**Files:** `Source/Runtime/InputSystem/InputSystem.{h,cpp}`, `Source/Runtime/InputSystem/BindingHotkeys.{h,cpp}`, `Source/Runtime/Rendering/CameraController.{h,cpp}`, `examples/SimpleRenderer/main.cpp`.

**Problem.** The interface is wide and leaks: a public action vector (`InputSystem.h:117`), int ids, Project Veil's action enum (`InputSystem.h:35-68`) and a singleton with a manual `Init`/`Shutdown` order. "Down" reads live SDL state while "pressed" reads a frame snapshot (`InputSystem.cpp:53-58,173-177,111-151`). The module also rebuilds a held-key list every frame that no caller reads (`InputSystem.cpp:122-127`, `InputSystem.h:141`), while `IsActionDown` ignores it. `CameraController` in Rendering reads InputSystem's actions (`CameraController.cpp:19-21`) and `BindingHotkeys` in InputSystem writes into `Window` (`BindingHotkeys.cpp:4`), so the two modules depend on each other.

**Solution.** The game registers its actions and gets handles back. The module answers down, pressed and released from one snapshot, owns rebinding and load/save, and is fed by the platform adapter. `CameraController` takes a per-frame intent; `BindingHotkeys` reports rebind start and end so `Run` sets the title.

**Wins.**
- Interface: register, query, rebind, persist.
- Engine stops shipping a game's verbs.
- Tests feed snapshots, no SDL.
- Rendering and InputSystem decouple.

**Before:** Game and `CameraController` → `InputSystem::getInstance()`; `BindingHotkeys` → `Window`.
**After:** Game → action map ← snapshot from platform adapter.

## Candidate 3: One math module that owns the coordinate contract

**Strength:** Strong. **Dependency category:** in-process. **Status:** carried over, new evidence.

**Files:** `Source/Runtime/Core/Core.h`, `Source/Runtime/Rendering/Camera.h`, `Source/Runtime/Physics/Physics.h`.

**Problem.** `Core.h` holds math, mesh, colour and primitive tables in one global header. `Physics.h` brings raylib's `Vector2`/`Vector3`, whose global names collide with `Core.h`'s (`Core.h:9-52`, `Physics.h:9-10`). `Core.h` also holds each primitive mesh twice, as a no-argument builder and a coloured one that repeat the same tables (`Core.h:146-200`); only the no-argument builders are used (`SpinningShapes.h:18-19`). Handedness is stated twice and differently (`Core.h:81` vs `Physics.h:226-227`), and the Roadmap lists coordinates among the contracts that leak into data.

**Solution.** A `BlueJay::Math` module holds vector, matrix and transform types and states handedness, units and clip-depth range once. Mesh and primitives move to Rendering; Physics adopts Math when it enters the build.

**Wins.**
- Leverage: one vocabulary everywhere.
- Coordinate contract written once.
- Delete Physics' operator block.

**Before:** `Core.h` and `Physics.h` each define the math; Camera, Renderer, Physics pick one.
**After:** Math ← Camera, Renderer, Physics.

## Candidate 4: A frame-loop module with a measured-run observer

**Strength:** Strong. **Dependency category:** local-substitutable (fake clock in tests, steady clock in production). **Status:** carried over from 2026-12-14, new evidence.

**Files:** `Source/Runtime/Application/Application.{h,cpp}`, `Source/Runtime/Core/Clock.h`, `Source/Runtime/Core/FrameStats.{h,cpp}`, `Source/Tests/core/FrameStatsTests.cpp`.

**Problem.** `Run` (`Application.cpp:16-139`) now holds the warmup switch, frame numbering, hitch logging, Tracy plots, the benchmark end test, the CSV writes and a pass/fail exit code as loop-local state, beside the fixed-tick schedule. The schedule still contradicts `Application.h:33`. `FrameStats` is shallow at its seam with the counters: it zeroes process-wide atomics it does not own (`FrameStats.cpp:79-84`), so the test has to reset globals by hand (`FrameStatsTests.cpp:46-47,76`), and the hitch path that production uses (`FrameStats.cpp:72-77`) is not the one the tests call (`FrameStats.h:39`). The fixed-step arithmetic that `Application.h:26-48` promises, `FixedTimestep` (`Clock.h:29-55`), has no test at all: `Source/Tests/CMakeLists.txt:2,6,10` registers version, memory and frame-stats tests only.

**Solution.** Two modules. A frame loop takes a clock and the `Game` and owns the order (events, fixed ticks, update, render, present) and the alpha. A measured run observes frame times: it owns warmup, frame numbers, hitches, the counter baseline (snapshot, not reset), the CSV rows and the verdict. `Run` becomes setup plus wiring.

**Wins.**
- Fixed-tick order pinned by tests.
- Measured run testable without a window.
- No writes to global counters.
- `Run` shrinks to wiring.
- Locality: benchmark rules in one module.

**Before:** `Run` = setup + clock + fixed step + warmup + hitch log + plots + CSV + exit code + present.
**After:** `Run` = setup → FrameLoop(clock, game) → MeasuredRun observer.

## Candidate 5: Make the renderer's frame and framebuffer explicit

**Strength:** Worth exploring. **Dependency category:** in-process. **Status:** carried over.

**Files:** `Source/Runtime/Rendering/Renderer.{h,cpp}`, `Source/Runtime/Rendering/Window.{h,cpp}`, `Source/Runtime/Application/Application.cpp:37,109`, `Source/Runtime/Core/ArenaAllocator.h`.

**Problem.** `Clear` silently starts the frame by resetting the arena (`Renderer.cpp:35`). Framebuffer size is a header constant (`Window.h:14-17`) that `Run`, `Window` and the example each read on their own; since step 1.5 it has spread to the GPU texture, the upload buffer, the copy and the blit (`Window.cpp:71-72,81,121,126-127,142`). The renderer and the presenter agree on size only because both read the constant. The renderer's frame memory is also implicit: `Renderer` fixes its arena at 1 MiB (`Renderer.h:15`), `DrawMesh` allocates per call (`Renderer.cpp:47-48`), and running out throws `std::bad_alloc` through the frame loop (`ArenaAllocator.h:36`).

**Solution.** The renderer exposes begin-frame, draw and a framebuffer view (pixels, width, height, pitch). The presenter sizes its texture from the framebuffer it is given. Size comes from configuration, and the renderer owns its scratch memory so a large scene degrades instead of throwing.

**Wins.**
- Frame lifetime stated in the interface.
- No shared size constant.
- Rasterizer testable on pixels alone.

**Before:** `Run` → `Renderer(SCREEN_WIDTH, SCREEN_HEIGHT)`; `Window` sizes GPU objects from the same constant.
**After:** Renderer → Framebuffer {pixels, size} → Presenter.

## Candidate 6: Take the Veil editor and physics out of the engine tree

**Strength:** Worth exploring. **Dependency category:** none (deletion test). **Status:** carried over, new evidence.

**Files:** `Source/Editor/*` (18 files, about 4,100 lines), `Source/Runtime/Physics/Physics.h`, `Source/Runtime/Physics/PhysicsWorld.h`, the 14 `.backup` files under `Source/Runtime/`, `examples/SimpleRenderer.zip`.

**Problem.** Both are Project Veil code that depends on headers BlueJay does not have (`SceneManager.h`, `Player.h`, `Collider.h`, raylib: `WorldEditor.h:5-7`, `Physics.h:9-13`), with no CMake target, test or implementation file. Fourteen more Veil files sit under `Source/Runtime/` as `.backup` files (Audio, Lighting, ParticleSystem, SaveSystem, SceneManagement, about 3,400 lines), so the tree holds three kinds of legacy code that cannot compile. `Physics.h` is also broken as a header: the closing brace of `namespace Physics2D` comes after the include guard's `#endif` (`Physics.h:482-483`), so including it twice is a syntax error. The Placement panel stages a primitive collider shape (`PlacementPanel.cpp:108-122`), against Kuma's mesh-collider rule. `examples/SimpleRenderer.zip` is a second kind of dead weight in the tree: a snapshot of an old example folder that includes a `cmake-build-debug/` directory with compiler-id `.exe` and `.obj` files. Moving them out of `Source/` loses no compiled behaviour. The same rule (2026-12-12, all colliders come from the loaded mesh) cuts against the physics design: `Physics.h` models a collider as a volume with half-extents (`Physics.h:296-308`), and its collider type comes from a `Collider.h` that is not in the repo (`Physics.h:13`).

**Solution.** Move them outside `Source/` as reference. Keep `EditorGizmo` and `EditorPicking` as seeds for a BlueJay editor.

**Wins.**
- `Source/` holds only engine modules.
- Docs sync stops documenting dead code.
- Physics restarts on Jolt with mesh colliders.

**Before:** `Source/Editor` and `Source/Runtime/Physics` look like modules but compile against Veil.
**After:** `Source/` = compiled modules only.

## Candidate 7: Deepen a GPU device module out of Window

**Strength:** Worth exploring. **Dependency category:** ports & adapters (SDL3 GPU today; the Roadmap's native Vulkan 1.4 backend would be the second adapter). **Status:** carried over from 2026-12-14, unchanged.

**Files:** `Source/Runtime/Rendering/Window.{h,cpp}`, `Source/Runtime/Rendering/GPUCreate.{h,cpp}`, `Source/Runtime/Rendering/GPUScope.{h,cpp}`.

**Problem.** GPU knowledge is spread across three shallow pieces. `Window` owns the device, the driver choice and the present path (`Window.cpp:40-62,100-152`). `GPUCreate` is six free functions that each take the device and repeat the naming code (`GPUCreate.cpp:28-83`), with the counting rule differing per function. Two RAII types do the same debug-group job (`GPUCreate.h:55-64`, `GPUScope.h:9-29`), and one of them puts SDL in a header. Deletion test: removing `GPUDebugGroup` loses nothing; removing `GPUCreate` would spread naming and counting across every caller, so the naming and counting rules are worth keeping, but in a module that owns the device.

**Solution.** A `GpuDevice` module owns the SDL GPU device, creates named and counted resources, and opens debug scopes. `Window` keeps the OS window; the framebuffer presenter takes a `GpuDevice`. Driver choice comes from configuration.

**Wins.**
- Locality: device, naming, counting together.
- Delete `GPUDebugGroup` and `GPUScope.cpp`.
- SDL leaves public Rendering headers.
- Seam ready for a Vulkan adapter.
- Step 2 pipelines get one entry point.

**Before:** `Window` (device + present) + `GPU::Create*(device, ...)` + `GPUScope` + `GPUDebugGroup`.
**After:** `GpuDevice` (create, scope, present) ← Window, step 2 renderer.

## Top recommendation

Start with **candidate 1, the platform seam,** as last week. The presenter still needs a Vulkan device to start (`Window.cpp:48-59`), and the server build (`BLUEJAY_HEADLESS`) has to run the simulation with no GPU at all. Candidates 4, 5 and 7 each lean on it (a null presenter for loop tests, a presenter that takes any framebuffer, and a device module that the null adapter can skip). If one smaller step comes first, take candidate 4's measured-run half: it is pure Core code, has tests already, and removes the global-counter resets before more GPU code starts bumping them. Nothing was implemented on `main` in the week since the last report, so the order has not changed. The `FixedTimestep` test is a one-file addition that can go in before any of it.

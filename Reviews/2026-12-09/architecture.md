# Architecture review, 2026-12-09

Reviewed: `origin/main` at `eff9a83`. Skill: `improve-codebase-architecture`, run unattended, so every deepening candidate is written up and none has been grilled. The skill's sub-agent exploration was done inline; the in-scope code is about 6,500 lines and was read directly. The visual version of the same candidates is `architecture.html` in this folder.

Scope came from the commit history since 2026-11-20. The hot spots are `Rendering/Renderer.cpp` (6 commits), `Application/*` and `Rendering/Camera.h` (4 each), `Rendering/Renderer.h`, `Core/Core.h` and `Core/Clock.h` (3 each), with `Window` and `BindingHotkeys` close behind. `Source/Editor` and `Source/Runtime/Physics` have not changed since the restore commit, so they get one candidate between them. The repo has no `CONTEXT.md` and no ADRs; the domain terms below come from the Roadmap and the code ("fixed tick", "framebuffer", "action", "binding").

Vocabulary is from the `codebase-design` skill: module, interface, implementation, depth, seam, adapter, leverage, locality.

## Candidate 1: Put the platform behind one seam with two adapters

**Strength:** Strong. **Dependency category:** ports & adapters.

**Files:** `Source/Runtime/Application/Application.cpp`, `Source/Runtime/Rendering/Window.{h,cpp}`, `Source/Runtime/InputSystem/InputSystem.cpp`, `Source/Runtime/InputSystem/BindingHotkeys.cpp`, `CMakeLists.txt:24-26,125-127`.

**Problem.** SDL is reached from four modules: `Window` (video, renderer, texture), `InputSystem` (keyboard state, gamepad, scancode names), `BindingHotkeys` (event types, scancodes) and `Run` (the event pump, `SDL_Log`). `BLUEJAY_HEADLESS` exists but has no seam to switch, so a headless build cannot run, and nothing in the frame loop can be tested without a display.

**Solution.** One platform module owns everything SDL does: create the output surface, pump events into a per-frame input snapshot, present a framebuffer, report quit. `Run` talks only to that interface. The SDL adapter holds today's code; a null adapter presents nothing and returns scripted or empty input.

**Wins.**
- Two adapters, so the seam is real.
- `BLUEJAY_HEADLESS` selects an adapter, no `#ifdef`s.
- Locality: SDL lives in one module.
- Frame loop testable in CI.
- `InputSystem` stops calling SDL directly.

**Before:** `Run` → `Window`, `InputSystem`, `BindingHotkeys`, `SDL_PollEvent`; each of the four reaches SDL on its own.
**After:** `Run` → Platform interface → {SDL adapter | Null adapter}.

## Candidate 2: Deepen InputSystem into an action map the game owns

**Strength:** Strong. **Dependency category:** in-process (device reading moves behind candidate 1's adapter).

**Files:** `Source/Runtime/InputSystem/InputSystem.{h,cpp}`, `Source/Runtime/InputSystem/BindingHotkeys.{h,cpp}`, `Source/Runtime/Rendering/CameraController.{h,cpp}`, `Source/Runtime/Rendering/Window.h`, `examples/SimpleRenderer/main.cpp`.

**Problem.** The interface is wide and leaks: a public action vector (`InputSystem.h:117`), int ids, a Veil-specific action enum (`InputSystem.h:35-68`), raw key and button lists, rebinding state, name lookups and a singleton with a manual `Init`/`Shutdown` order. The implementation is shallow by comparison and splits one concept across two paths: live keyboard polling for "down", a frame snapshot for "pressed" (`InputSystem.cpp:53-58,111-151`). The leak also runs across modules: `CameraController` in Rendering reads InputSystem's game actions (`CameraController.cpp:19-21`), and `BindingHotkeys` in InputSystem writes into `Window` (`BindingHotkeys.cpp:4,19,31`), so Rendering and InputSystem depend on each other.

**Solution.** The game registers its actions (name plus default bindings) and gets handles back. The module answers Down, Pressed and Released per handle from one frame snapshot, and owns rebinding and load/save. It is fed device state by the platform adapter and owned by `Run` (or the game), not a singleton. `CameraController` takes a per-frame intent (move, look, sprint) instead of the module, and `BindingHotkeys` reports rebind start and end so `Run` sets the window title.

**Wins.**
- Interface shrinks to register, query, rebind, persist.
- Engine stops shipping a game's verbs.
- Tests feed snapshots, no SDL.
- One frame snapshot for every query.
- Locality: rebinding in one path.
- Rendering and InputSystem stop depending on each other.

**Before:** Game and `CameraController` → `InputSystem::getInstance()` (public table, enum, SDL calls inside); `BindingHotkeys` → `Window`.
**After:** Game → action map (register / query / rebind / persist) ← snapshot from platform adapter.

## Candidate 3: One math module that owns the coordinate contract

**Strength:** Strong. **Dependency category:** in-process.

**Files:** `Source/Runtime/Core/Core.h`, `Source/Runtime/Rendering/Camera.h`, `Source/Runtime/Physics/Physics.h`, `Source/Runtime/Physics/PhysicsWorld.h`.

**Problem.** `Core.h` is four modules in one header (vectors and matrices, mesh and triangle types, colour, primitive meshes), all global. `Physics.h` brings raylib's `Vector2`/`Vector3`, whose global names collide with `Core.h`'s, plus a block of its own operators for them behind `RAYMATH_DISABLE_CPP_OPERATORS` (`Physics.h:16-201`). Handedness is stated twice and differently (`Core.h:81` vs `Physics.h:226-227`); `Camera.h` silently depends on the first. The Roadmap lists coordinates and units among the contracts that leak into data, and right now no module owns that contract.

**Solution.** A `BlueJay::Math` module holds vector, matrix and transform types and states handedness, units and clip-depth range once. Mesh, triangle and primitive builders move to Rendering (or an Assets module); colour gets its own small header. Physics adopts Math when it enters the build, and its raylib operator block is deleted.

**Wins.**
- Leverage: one vocabulary for every module.
- Coordinate contract written once.
- Delete the ~185-line operator block.
- Math tested in isolation.

**Before:** `Core.h` (math + mesh + colour + primitives, global) and `Physics.h` (raylib math + its own operator block), with Camera, Renderer and Physics each picking one.
**After:** Math (deep, small interface) ← Camera, Renderer, Physics; Mesh and primitives in Rendering.

## Candidate 4: A frame-loop module with an injectable clock

**Strength:** Worth exploring. **Dependency category:** local-substitutable (fake clock in tests, steady clock in production).

**Files:** `Source/Runtime/Application/Application.{h,cpp}`, `Source/Runtime/Core/Clock.h`, `Source/Runtime/Core/FrameStats.{h,cpp}`.

**Problem.** `Run` (`Application.cpp:15-91`) mixes five concerns: platform setup, the fixed-tick schedule, frame statistics and hitch logging, benchmark termination, and Tracy zones. The fixed-tick order it implements contradicts the interface in `Application.h:32`, and nothing can check either one because `Run` creates its own `Clock` and `Window`.

**Solution.** Extract the schedule into a module that takes elapsed time and the `Game`, and decides how many fixed ticks, the alpha, and the Update/Render order. `Run` becomes setup plus a loop that feeds it. Statistics and benchmark exit become observers of frame time rather than branches inside the loop.

**Wins.**
- Fixed-tick order pinned by tests.
- `Run` shrinks to wiring.
- Locality: schedule rules in one module.
- Benchmark mode stops branching the loop.

**Before:** `Run` = setup + clock + fixed step + stats + hitch log + benchmark exit + present.
**After:** `Run` = setup → FrameLoop(clock, game) → observers (stats, benchmark).

## Candidate 5: Make the renderer's frame and framebuffer explicit

**Strength:** Worth exploring. **Dependency category:** in-process.

**Files:** `Source/Runtime/Rendering/Renderer.{h,cpp}`, `Source/Runtime/Rendering/Window.{h,cpp}`, `Source/Runtime/Application/Application.cpp:30,76`.

**Problem.** `Clear` silently starts the frame by resetting the arena (`Renderer.cpp:35`), so correct use depends on call order that the interface does not state. Framebuffer size is a header constant (`Window.h:13-16`) read independently by `Run` and `Window`, so the renderer and the presenter agree only by coincidence. The CPU rasterizer is a stopgap (the Roadmap moves to SDL3 GPU), but the seam between "something that draws a frame" and "something that presents it" survives that change.

**Solution.** The renderer exposes begin-frame, draw and a framebuffer view (pixels, width, height, pitch). The presenter (platform adapter from candidate 1) presents whatever framebuffer it is given. Size comes from configuration, not a constant.

**Wins.**
- Frame lifetime stated in the interface.
- No shared size constant.
- Rasterizer testable on pixels alone.
- Same seam serves the SDL3 GPU backend.

**Before:** `Run` → `Renderer(SCREEN_WIDTH, SCREEN_HEIGHT)` and `Window` (hard-coded size); `Clear` resets the arena.
**After:** Renderer → Framebuffer {pixels, size} → Presenter.

## Candidate 6: Take the Veil editor and physics out of the engine tree

**Strength:** Worth exploring. **Dependency category:** none (deletion test).

**Files:** `Source/Editor/*` (18 files, about 4,100 lines), `Source/Runtime/Physics/Physics.h`, `Source/Runtime/Physics/PhysicsWorld.h`.

**Problem.** Both are Project Veil code that depends on headers BlueJay does not have (`SceneManager.h`, `Player.h`, `Collider.h`, raylib). Neither has a CMake target, a test or an implementation file in the repo. Applying the deletion test: removing them from `Source/` loses no compiled behaviour, and it stops readers and the docs sync from treating them as engine modules. The Physics glob trap in the code-quality report (section 1.1) also disappears.

**Solution.** Move them next to the other Veil leftovers (as `*.backup`, or a `Legacy/` folder outside `Source/`). Keep `EditorGizmo` and `EditorPicking` as reference for a future BlueJay editor; their interfaces are already value-based (`GizmoTransform`) and engine-shaped.

**Wins.**
- `Source/` holds only engine modules.
- Docs sync stops documenting dead code.
- Physics restarts on Jolt, per VERSIONS.md.

**Before:** `Source/Editor` and `Source/Runtime/Physics` look like modules but compile against Veil.
**After:** `Source/` = compiled modules only; Veil code parked as reference.

## Top recommendation

Start with **candidate 1, the platform seam.** It is the only one that turns a stated project rule (headless) into something the code can honour, and candidates 2, 4 and 5 each need it: the action map needs a snapshot source, the frame loop needs a fake clock and null presenter to be tested, and the renderer needs a presenter that takes any framebuffer. It is also small today (about 530 lines across the four SDL-touching `.cpp` files), so it is cheaper now than after the SDL3 GPU work lands.

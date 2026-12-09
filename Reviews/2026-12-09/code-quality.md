# Thermo-nuclear code quality review, 2026-12-09

Reviewed: `origin/main` at `eff9a83` ("Rename Engine To PascalCase", 2026-12-06). Scope: `Source/Runtime`, `Source/Editor`, `Source/Tests` and top-level `Source/` files, plus the root `CMakeLists.txt` where it decides what compiles. `Source/ThirdParty`, `*.backup` and `.gitkeep` were skipped. Nothing was built; every claim below comes from reading the code.

Verdict: **not approved.** The compiled part of the engine (Core, Application, Rendering, InputSystem, about 1,500 lines) is small and mostly readable. It sits on three unresolved structural problems: the build compiles more than it declares, the Rendering and InputSystem modules depend on each other and on a game's verbs, and two math vocabularies with the same global names are waiting to collide. No file is over 1,000 lines; size is not the issue.

## 1. Structural regressions

### 1.1 The build compiles every module while claiming to compile only Core

`CMakeLists.txt:42` sets `BLUEJAY_MODULES Core`, and the comment at `CMakeLists.txt:37-39` says only listed modules are part of the library. But `CMakeLists.txt:96-103` globs every `.cpp` under `Source/Runtime` into `bluejay_engine`, so Application, Rendering and InputSystem (all SDL- and Tracy-dependent) are compiled in. `BLUEJAY_MODULES` only gates install (`CMakeLists.txt:156-160`) and the two header rules (`Source/Tests/CMakeLists.txt:14,27`). The shipped library therefore links code whose headers are never installed and never checked, and the one example (`examples/SimpleRenderer/main.cpp:15-18`) includes exactly those headers.

Fix: one list. Glob per module inside a `foreach(_module IN LISTS BLUEJAY_MODULES)` loop and add Application, Rendering and InputSystem to the list once they pass `CheckPublicHeaders`. Install, header tests and compilation then read the same variable, and Physics cannot slip into the build by gaining a `.cpp`.

### 1.2 `BLUEJAY_HEADLESS` is a flag with no code behind it

`CMakeLists.txt:24-26,125-127` defines `BLUEJAY_HEADLESS`, and the project rule is that every system updates with rendering off. No file under `Source/` or `examples/` reads the macro. `Application.cpp:20` ends the run if a window cannot be created, `Window.cpp:10` initialises SDL video unconditionally, and `InputSystem.cpp:56,124` reads the SDL keyboard every frame. A headless build compiles the same SDL code and cannot run.

Fix: this needs a seam, not `#ifdef`s scattered through `Run`. See architecture candidate 1 (a platform module with an SDL adapter and a null adapter). Until it exists, the option's help text promises something the build does not do.

### 1.3 Rendering and InputSystem depend on each other

`CameraController` lives in Rendering but includes `InputSystem.h` (`CameraController.cpp:3`) and reads game actions by name: `ACTION_MOVE_RIGHT`, `ACTION_EDITOR_UP`, `ACTION_MOVE_SPRINT` (`CameraController.cpp:19-21,25`). In the other direction, `BindingHotkeys` lives in InputSystem but includes `Rendering/Window.h` (`BindingHotkeys.cpp:4`) so it can write prompts into the window title (`BindingHotkeys.cpp:19,31`). Neither module can be compiled, tested or replaced without the other. This cycle is not visible today only because one glob compiles everything into one target.

Fix (code judo): `CameraController` takes a plain per-frame intent (`move`, `look`, `sprint`) instead of the input singleton, and moves next to the game or into a small gameplay helper outside Rendering. `BindingHotkeys` returns "rebind started / finished" and lets `Run` set the title. Both modules then depend only on Core.

### 1.4 Two math vocabularies in the same global namespace

`Core.h:9-52` defines global `Vector2`, `Vector3` and `Matrix4x4`. `Physics.h:9-10` includes `raylib.h`/`raymath.h`, which also define global `Vector2` and `Vector3`, and `Physics.h:16-201` re-implements their operators behind `RAYMATH_DISABLE_CPP_OPERATORS`. The first translation unit that includes both `Core.h` and `Physics.h` will fail with a redefinition. The conventions also disagree: `Core.h:81` says right-handed with the camera looking down -Z, while `Physics.h:226-227` says Z+ is forward and X- is right. That is the Roadmap's coordinate contract being decided twice, by accident, in two headers.

Fix: one `BlueJay::Math` header owns the vector and matrix types and the handedness rule. Physics is ported to it when it enters the build, and `Physics.h:16-201` is deleted rather than reconciled. Record the coordinate convention as a dated Roadmap decision before Physics or the GPU renderer starts depending on it.

## 2. Missed simplifications

### 2.1 The engine's input module owns a game's verbs

`InputSystem.h:35-68` hard-codes Project Veil's actions (`ACTION_USE_ARTIFACT`, `ACTION_USE_FLASHLIGHT`, `ACTION_USE_ITEM2`), and `InputSystem.cpp:216-254` binds them by default. The only consumer shows the cost: `examples/SimpleRenderer/main.cpp:31-39` repurposes `ACTION_MOVE_INTERACT` as "toggle spin" and `ACTION_UI_PAUSE` as "quit", and the engine's own camera reads `ACTION_EDITOR_UP` (`CameraController.cpp:20`). The default table also binds the gamepad Back button to both Artifact and UI Back (`InputSystem.cpp:233,251`).

Fix: the engine keeps the mechanism (bindings, device snapshot, rebinding, load/save) and the game registers its actions. Delete the enum; `CreateAction` becomes the only way an action exists. A game adding a verb then no longer means an engine edit.

### 2.2 Duplicate primitive tables and a sign bug in Core

`Core.h:146-200` writes the cube and pyramid vertex and index tables twice each; the colourless overloads should call the parameterised ones with their default colours. `Core.h:135-142` subtracts `unsigned int` channels, so a negative result wraps and then clamps to 255 instead of 0 (black minus white gives white). The clamp lambda is also copied between the two operators (`Core.h:128-132,136-140`). Use a signed intermediate and one `ClampChannel` helper, or delete `Color4` arithmetic until something calls it.

## 3. Branching and state complexity

### 3.1 InputSystem answers "is it down" from live state and "was it pressed" from a snapshot

`IsActionDown` (`InputSystem.cpp:173-177`) calls `KeyDown`, which reads `SDL_GetKeyboardState` live (`InputSystem.cpp:53-58`). `IsActionPressed` and `IsActionReleased` read the per-frame snapshot built in `Update` (`InputSystem.cpp:111-151`). `heldKeys` is rebuilt every frame (`InputSystem.cpp:122-127`) and nothing in the engine or the example reads it. Within one frame, `Down` can therefore disagree with `Pressed`, and the keyboard state a FixedUpdate sees is not the state the frame published.

Rebinding is split across two functions with different rules: keyboard rebinds complete in `ProcessEvent` (`InputSystem.cpp:81-90`), gamepad rebinds in `Update` (`InputSystem.cpp:147-150`). `BindingHotkeys` only watches `ProcessEvent` for the end of a rebind (`BindingHotkeys.cpp:13-20`), so a gamepad rebind would never be saved; it is latent only because the hotkeys start keyboard rebinds alone (`BindingHotkeys.cpp:29`). Fix: make `Update` the only place that reads devices and finishes a rebind, and have every query read the snapshot. The trigger names `"lefttrigger"`/`"righttrigger"` are also spelled in two places (`InputSystem.cpp:270-271,325-326`); one name table serves both save and load.

### 3.2 The frame loop contradicts its own contract

`Application.h:32` says each frame runs FixedUpdate, then Update, then Render. `Application.cpp:59-69` runs Update first, then FixedUpdate. Either order is defensible, but the header is the interface a game is written against, and the fixed-tick seam is one of the Roadmap's contracts. Decide the order, fix the other side, and pin it with a test that drives `Run` with a fake clock (possible only once 1.2 is addressed).

### 3.3 Editor modes are separate flags dispatched by early returns

`WorldEditor.h:110,114` holds `placementMode` and `targetPickStationId` as independent state, and `EditorViewport.cpp:57-83` decides which one owns the mouse by the order of `if`/`return`. Twelve panel booleans (`WorldEditor.h:71-82`) are drawn by one list (`WorldEditor.cpp:46-55`), toggled by checkboxes in a second (`WorldEditor.cpp:65-74`) and, for eight of them, by Ctrl+number hotkeys in a third (`EditorViewport.cpp:146-155`). `isEntityActive` (`WorldEditor.h:77`) appears in none of the three lists and is dead. A `ViewportTool` enum and one panel table (name, hotkey, flag, draw function) would collapse all three lists.

## 4. Boundary and type-contract problems

### 4.1 The namespace rule landed, but most of Runtime is still global

The PascalCase rename (`dc25b8b`, `eff9a83`) settled on `namespace BlueJay`. Only `BlueJay::Memory`, `BlueJay::Stats` and the version API use it. `Window`, `Renderer`, `Camera`, `CameraController`, `Game`, `AppConfig`, `Run`, `Clock`, `FixedTimestep`, `FrameStats`, `Vector3` and `Mesh` are global. Input lives in a top-level `InputSystem` namespace containing a class of the same name (`InputSystem.h:26,78`), giving `InputSystem::InputSystem::getInstance()` at call sites (`Application.cpp:24`). `Window.h:13-16` puts `SCREEN_WIDTH`/`SCREEN_HEIGHT` in an anonymous namespace in a header, so every including translation unit gets its own copy. Move everything under `BlueJay::` while the code is small; this is a mechanical `safe-refactor` job.

### 4.2 Int action ids and a public action table

Every query takes `int action` (`InputSystem.h:128-137`) although `ActionType` exists, and `inputActions` is a public `std::vector` (`InputSystem.h:117`), so callers can bypass `CreateAction` and its duplicate check. Make the table private and the id a distinct type (an enum class or a small handle struct).

### 4.3 SDL's lifetime is split between a local and a singleton

`InputSystem` is a Meyers singleton (`InputSystem.h:113-116`) that holds an `SDL_Gamepad*`. `Window::Init` starts SDL video and gamepad (`Window.cpp:10`) and `Window::Shutdown` calls `SDL_Quit` (`Window.cpp:46`), while `InputSystem::Init` starts the gamepad subsystem a second time (`InputSystem.cpp:41`). `Run` must therefore call `inputSystem.Shutdown()` before `~Window` runs (`Application.cpp:89-90`, and the warning at `InputSystem.h:119`). One owner of the SDL lifetime, with `InputSystem` a local in `Run` like `Window`, makes destruction order automatic and lets tests create more than one.

### 4.4 Physics headers break the include rules they will soon be checked against

`PhysicsWorld.h:11` includes `<Physics.h>` and `Physics.h:13` includes `<Collider.h>`, neither with the module prefix that `Source/Runtime` as include root requires; `Collider.h` is not in the repository. `Physics.h:9-11` puts raylib and nlohmann in a public header, which `cmake/CheckPublicHeaders.cmake:18-26` forbids. The include guard's `#endif` at `Physics.h:482` sits before the namespace's closing brace at `Physics.h:483`. `Transform3D::getTop` returns `y - h/2` (`Physics.h:215`) while `up` is `+Y` (`Physics.h:234`), a 2D y-down convention left in a 3D type.

## 5. Renderer and Core details

- `Renderer::Clear` doubles as the frame start because it resets the arena (`Renderer.cpp:35`). Calling `DrawMesh` without `Clear` grows a fixed 1 MiB arena (`Renderer.h:15`) until it throws `std::bad_alloc` (`ArenaAllocator.h:36`). Name the frame start (`BeginFrame`) or make the reset explicit.
- `DrawMesh` transforms each triangle's three vertices to view space again per triangle (`Renderer.cpp:66-68`), although every vertex was already transformed once to clip space (`Renderer.cpp:50-54`). Transform to view space once per vertex into the same arena block.
- `ClipNear` names its inside flags `currentInverse`/`nextInverse` (`Renderer.cpp:22`); they mean "inside the near plane".
- `Renderer.h:35` is `#endif RENDERER_H` (extra tokens after `#endif`, a compiler warning). The class body is still indented as if inside a removed namespace (`Renderer.h:8-33`).
- The framebuffer size lives in a header constant read by `Run` (`Application.cpp:30`) and `Window` (`Window.cpp:20,26,32,52`). The window should present whatever size the renderer reports.
- `Clock::DeltaTime` (`Clock.h:12`) is a public mutable copy of what `Tick` returns; nothing reads it. Delete it.
- `PoolAllocator`'s destructor does not destroy live objects (`PoolAllocator.h:51-56`), and its header comment says the earliest-created slot is reused (`PoolAllocator.h:13`), while the free list is last-in, first-out. Document the first and correct the second.

## 6. Editor (`Source/Editor`, not compiled)

The whole folder is Project Veil's raylib editor. `WorldEditor.h:5-7` includes `SceneManager.h`, `Player.h` and `helpers.h`, and the panels inspect `Player`, `Stalker`, `MiniGame` and Veil assets. There is no CMake target for it. Within it, the branch on object kind is written three times (copy at `EditorViewport.cpp:372-389`, inspect at `ObjectBrowser.cpp:478-483`, spawn at `PlacementPanel.cpp:256-310`), which is a missing virtual on the object type. The staging-size fix-up is written twice (`EditorViewport.cpp:242-244,590-592`), `getActiveTexture`/`getActiveModel`/`getActiveAsset` differ only in the index (`WorldEditor.cpp:164-183`), and the undo history erases from the front of a vector (`EditorViewport.cpp:483`). `EditorGizmo` (`EditorGizmo.h:53-121`) is the one piece with a clean, engine-shaped interface.

Recommendation: do not polish this code in place. Either move it out of `Source/` like the other Veil leftovers (`*.backup`), or keep only `EditorGizmo` and `EditorPicking` as the seed of a BlueJay editor.

## 7. Build-file hygiene

- `CMakeLists.txt:10` sets `PRODUCTION_BUILD` with `FORCE`, so a user cannot turn it on from the command line or a preset.
- `CMakeLists.txt:70-71` sets an unused `RUNTIME` variable twice with a malformed generator expression; delete it or use `CMAKE_MSVC_RUNTIME_LIBRARY`.
- `CMakeLists.txt:22` defaults `BLUEJAY_BUILD_EXAMPLES` to `ON`, contradicting the comment at `CMakeLists.txt:18-19` ("adds ONLY the library") and the one at `CMakeLists.txt:191` ("opt-in"). Default it to `${PROJECT_IS_TOP_LEVEL}`.
- `CMakeLists.txt:60` reads `BLUEJAY_ENABLE_PROFILING` before the option is declared at `Source/ThirdParty/CMakeLists.txt:24` (pulled in at `CMakeLists.txt:139`). It works only because the value is read from the cache; declare the option in the root file, next to the other `BLUEJAY_*` options.

## Outside scope, noted once

`examples/SimpleRenderer/SpinningShapes.cpp:77` spins the pyramid with the raw `angle_` instead of the interpolated `angle`, so it steps at the fixed rate while the cube is smooth.

# Thermo-nuclear code quality review, 2026-12-28

Reviewed: `origin/main` at `71489ae` ("Merge pull request #9", 2026-12-13), the same commit as the 2026-12-14 and 2026-12-21 reviews. Scope: `Source/Runtime`, `Source/Editor`, `Source/Tests` and top-level `Source/` files, plus the root and example `CMakeLists.txt` where they decide what compiles and what runs. `Source/ThirdParty`, `*.backup` and `.gitkeep` were skipped as review targets (the `.backup` files are counted in section 8.2 only). Nothing was built; every claim below comes from reading the code. The Runtime, Tests, example and build files were read in full again this run; the Editor files (unchanged on `main`) were sampled at the cited lines, their includes and their function sizes.

Verdict: **not approved.** `main` has not moved in fifteen days, so the structural findings stand: `Run` owns benchmark policy inline, `Window` owns the GPU device, and `FrameStats` mutates global counters. Sections 1 to 7 are re-verified against the code and carried over, with one status change (section 3.1: the fix PR was closed without merging). Section 8 is new this run: a header whose closing brace sits outside its include guard, the fact that the Editor includes headers that exist only as `.backup` files, and four smaller findings. Renderer work continues on `origin/renderer/experimental` (eleven commits ahead of `main`, head "Step 3.9: Render Graph & Texture Pool", 2026-12-26); it is not on `main` and is not reviewed here.

## 1. Structural regressions (from the renderer steps 1 to 1.5, still open)

### 1.1 `Run` grew a benchmark session inline instead of getting a frame loop

`Run` grew from 77 lines (commit `a7ff68c`, "Added Fixed Update") to 124 lines (`Application.cpp:16-139`). The loop now holds four pieces of measurement state as locals (`elapsed`, `frameIndex`, `measuring`, `stats` at `Application.cpp:43-46`), a warmup transition (`Application.cpp:71-74`), three Tracy plots (`Application.cpp:76-78`), hitch formatting with `snprintf` (`Application.cpp:80-87`), a benchmark end test (`Application.cpp:113-115`), a `RunInfo` build (`Application.cpp:118-124`), two CSV writes (`Application.cpp:126-127`) and a pass/fail exit code (`Application.cpp:130-135`). None of that is the frame loop; it is a benchmark session that observes frame times. The game-facing schedule (events, update, fixed update, render, present) is now hard to see among it.

There is also a latent wrong result. The exit-code check reads the global counters (`Application.cpp:131`), which only `BeginMeasure` zeroes (`FrameStats.cpp:79-84`). If a run ends before `warmupSeconds` (quit in the first second, or a crash path that returns normally), `BeginMeasure` never ran, so every load-time pipeline or buffer counts as "in game" and the run exits 2 with "FAIL". Nothing creates pipelines or buffers yet, so it has not fired.

Fix (code judo): one `MeasuredRun` (or `BenchmarkSession`) object built from `AppConfig`, with `OnFrame(deltaTime) -> bool keepRunning` and `Finish(const RunInfo&) -> int exitCode`. It owns `elapsed`, `frameIndex`, the warmup switch, the hitch log, the CSV writes and the verdict. `Run` then calls two methods, and the measurement rules can be tested without a window. This is architecture candidate 4.

### 1.2 `FrameStats` resets global counters instead of owning a baseline

`BlueJay::Stats::shaderCompiles` and `bufferReallocs` are process-wide atomics (`FrameStats.h:11-18`). `FrameStats::BeginMeasure` zeroes them (`FrameStats.cpp:79-84`), `InGameCompiles`/`InGameReallocs` read them (`FrameStats.h:50-51`), and `AppendCSV` writes them (`FrameStats.cpp:47`). A `FrameStats` instance therefore mutates state it does not own, two instances interfere, and the test has to write the globals directly and clean up after itself (`FrameStatsTests.cpp:46-47,76`).

Fix (code judo): `BeginMeasure` records the counter values as a baseline; the getters and the CSV report `current - baseline`. No store to a global, no test cleanup, and the counters can keep counting for the whole process (useful in Tracy, which plots the raw values at `Application.cpp:77-78`).

### 1.3 Two `Record` overloads with two hitch rules

`Record(double)` is inline in the header, keeps no hitch row and tests `frameMs > HitchMs` (`FrameStats.h:39`). `Record(double, uint64_t, double)` keeps a hitch row and tests `frameMs <= HitchMs` (`FrameStats.cpp:72-77`). Production calls only the second (`Application.cpp:80`); the tests call only the first (`FrameStatsTests.cpp:29-31,45,55-57`). So the hitch log that `WriteHitchesCSV` (`FrameStats.cpp:53-70`) writes has no test at all, and the threshold is written twice. Delete the one-argument overload, test the real one, and add one `WriteHitchesCSV` test.

### 1.4 `Window` became the GPU device owner

`Window` now creates the SDL GPU device (`Window.cpp:50-54`), forces the Vulkan driver (`Window.cpp:48`), owns the framebuffer texture and upload buffer (`Window.cpp:64-85`), picks present modes (`Window.cpp:87-97`) and records a copy pass and a blit (`Window.cpp:100-152`). The name says "OS window"; the module is a GPU presenter. Every later GPU feature (step 2 pipelines, the render graph) needs the device, and today the only way to it is through a class whose interface is about titles and mouse capture. Its init is also three calls that must be made in order (`Window.h:30-33`), chained by `Run` (`Application.cpp:21`).

Fix: split the GPU device out now, while the presenter is the only user (architecture candidate 7). `Window` keeps the OS window; a `GpuDevice` owns the device, resource creation and debug scopes; the presenter takes a device and a framebuffer. Replace the three-step init with one factory that returns the object or an error.

## 2. Missed simplifications

### 2.1 Two RAII debug-group types, one unused

`GPUDebugGroup` (`GPUCreate.h:55-64`, `GPUCreate.cpp:85-92`) and `GPUScope` (`GPUScope.h:9-29`) both push and pop an SDL GPU debug group. Only `GPUScope` is used (through `BLUEJAY_GPU_SCOPE`, `Window.cpp:104,118,134`), and only it honours `BLUEJAY_GPU_DEBUG` (`GPUScope.h:15-19`). Delete `GPUDebugGroup`. `GPUScope.cpp` is a one-line file that only includes its header; delete it too.

### 2.2 `GPUScope.h` puts SDL and Tracy in a public header

`GPUCreate.h:9` and `Window.h:8` state the rule that SDL types stay out of headers. `GPUScope.h:6-7` includes `<SDL3/SDL_gpu.h>` and `<tracy/Tracy.hpp>`, and its struct is global, not in `BlueJay::` (`GPUScope.h:9`). The header check does not catch it because Rendering is not in `BLUEJAY_MODULES` (finding 4.1). Move the struct and macro into `GPUCreate.cpp` or a private header, or fold them into the `GpuDevice` module.

### 2.3 Every `GPU::Create*` repeats the same five lines

The six creators in `GPUCreate.cpp:28-83` each build `NamedProps`, copy `info`, set `props` and call one SDL function, with the counter bump placed differently: `CreateGraphicsPipeline` bumps before the call (`GPUCreate.cpp:38`) and counts failed creations too, while `CreateComputePipeline` (`GPUCreate.cpp:47-54`) does not count at all, although a compute pipeline compiled mid-game is as much a hitch as a graphics one. One template, `Named(info, key, name, createFn)`, removes the duplication; decide the counting rule once (count successful pipeline creations of both kinds).

### 2.4 GPU debug is decided in two places

`CMakeLists.txt:139-140` already forces `BLUEJAY_GPU_DEBUG` to 0 in Release. The two Release presets also set it `OFF` (`CMakePresets.json:40,73`), which changes nothing, and four Debug presets set it `ON` (`CMakePresets.json:30,64,84,105`), which the option default at `CMakeLists.txt:27` already does. Only the profile preset's `OFF` (`CMakePresets.json:51`) does work. Keep the option default plus the Release rule, and leave a preset entry only where it differs from that.

## 3. Branching and state complexity (carried over)

### 3.1 The frame loop still contradicts its contract

`Application.h:33` says FixedUpdate runs before Update. `Application.cpp:92-102` runs Update, then FixedUpdate. TheBestNoob's commit `ab55836` ("Moved Update after FixedUpdate") held the fix; the old `claude/codebase-review` branch that carried it is gone. PR #13 ("Restore TheBestNoob's lost fixes") re-applied it from the recovered commits, but it was closed without merging on 2026-12-23, so `main` still has the contradiction. Either reopen PR #13, re-apply the swap on `main` (move the `FixedUpdate` block above the `Update` block and keep the `FixedAlpha` assignment last), or change the comment at `Application.h:33`; one of the three has to happen.

### 3.2 Hitch frame numbers line up only because two offsets cancel

The hitch row for loop iteration `k` stores `frameIndex = k` (`Application.cpp:80`), then the index is incremented (`Application.cpp:89`) and `Present` labels the GPU frame `k + 1` (`Application.cpp:109`, `Window.cpp:105-115`). The delta recorded at iteration `k` measures the previous iteration, which presented `k`, so the CSV and the GPU label do match, by accident. Assign the frame number once at the start of each frame and pass it to both, or the next reorder of the loop will silently break the "Match the frame column" promise at `Window.cpp:110`. `FrameMark` also sits mid-iteration (`Application.cpp:90`), after events and before update, so Tracy's frame boundaries do not match the loop's.

### 3.3 InputSystem, editor modes (unchanged since 2026-12-09)

`IsActionDown` still reads live SDL state (`InputSystem.cpp:173-177`, through `KeyDown` at `InputSystem.cpp:53-58`) while Pressed/Released read the frame snapshot (`InputSystem.cpp:111-151`), and gamepad rebinds still finish in `Update` where `BindingHotkeys` never sees them (`InputSystem.cpp:147-150`, `BindingHotkeys.cpp:13-20`). The editor's mode flags and three panel lists are unchanged (`WorldEditor.h:71-82`, `WorldEditor.cpp:46-55,65-74`, `EditorViewport.cpp:146-155`).

## 4. Boundary and type-contract problems

### 4.1 The build still compiles every module while declaring only Core (carried over)

`CMakeLists.txt:43` lists only Core; `CMakeLists.txt:108-115` globs all of `Source/Runtime` into the library. The new Rendering files (`GPUCreate`, `GPUScope`) are compiled but never header-checked or installed (`CMakeLists.txt:173-177`, `Source/Tests/CMakeLists.txt:18,31`), which is how 2.2 went unnoticed. Fix as last week: one per-module loop drives compile, install and header checks.

### 4.2 `BLUEJAY_HEADLESS` still has no code behind it (carried over)

The option is defined (`CMakeLists.txt:24-26,142-144`) and nothing reads it. Step 1.5 made it worse in one way: `Window::InitRenderer` hard-requires a Vulkan GPU device (`Window.cpp:48-59`), so the server build Kuma described (takes client input, runs the simulation near 60 fps) cannot even start on a machine without a GPU. The platform seam (architecture candidate 1) is now more urgent, not less.

### 4.3 Vulkan is forced in the window code

`Window.cpp:48` sets `SDL_HINT_GPU_DRIVER` to `"vulkan"` unconditionally, then asks for SPIR-V or DXIL shaders (`Window.cpp:51`). With the hint set, DXIL is never used, and a machine without Vulkan fails instead of falling back to D3D12. The Roadmap's decision is SDL3 GPU first, Vulkan 1.4 later, so the driver choice belongs in `AppConfig` (default: let SDL pick), not hard-coded in the presenter.

### 4.4 Unchecked GPU handles in `Present`

`Window::Present` does not check `SDL_AcquireGPUCommandBuffer` (`Window.cpp:101`) or `SDL_MapGPUTransferBuffer` (`Window.cpp:120-121`) for null, and `memcpy`s into the mapped pointer. Both can fail (device lost, out of memory). Return early and log, as `InitRenderer` already does for device creation. `UseBenchmarkPresentMode` has the same gap in the other direction: it sets `presentModeName` to "immediate" or "mailbox" (`Window.cpp:91,94`) before calling `SDL_SetGPUSwapchainParameters` and never reads its result (`Window.cpp:96`), so a failed switch is still written to the CSV as the mode used (`Application.cpp:123`).

### 4.5 Namespace, input ids, SDL lifetime, Physics headers (carried over)

Most of Runtime is still global (`Window`, `Renderer`, `Camera`, `Clock`, `AppConfig`, `Game`, `Run`, and the new `RunInfo`, `Hitch`, `FrameStats`, `GPUScope` and `GPUDebugGroup`). Only `BlueJay::GPU`, `BlueJay::Stats`, `BlueJay::Memory` and `BlueJay` (the version functions) use the project namespace, and `InputSystem` is its own top-level namespace; last week's report named only the first two. `SCREEN_WIDTH`/`SCREEN_HEIGHT` are still in an anonymous namespace in a header (`Window.h:14-17`), now read on 14 lines across `Window.cpp`, `Application.cpp` and the example. Input ids are still `int` with a public table (`InputSystem.h:117`), SDL's lifetime is still split between `Window` (`Window.cpp:32,182`) and the input singleton (`InputSystem.cpp:41`, `Application.cpp:137`), and the Physics header problems from last week are unchanged (`PhysicsWorld.h:11`, `Physics.h:9-13`).

## 5. Build-file hygiene

- `CMakeLists.txt:21-22` now default both tests and examples to `ON`, while the comment at `CMakeLists.txt:18-19` still says importing BlueJay adds only the library. A game that does `add_subdirectory(BlueJay)` now builds the tests and the windowed example. Default both to `${PROJECT_IS_TOP_LEVEL}`; the presets already turn tests on (`CMakePresets.json:31`).
- `examples/CMakeLists.txt:5-7` registers a windowed 10-second flythrough as a CTest test. With examples on by default, a plain `ctest` on a CI machine without a display runs and fails it. Exclude the `benchmark` label by default or register it only when asked.
- `CMakeLists.txt:51-58` reads the git commit at configure time only. After new commits without a reconfigure, the CSV rows (`Application.cpp:120`) carry a stale hash. Use a build-time step, or accept it and write "configure-time commit" in the CSV header.
- The comments still describe the old default. `examples/CMakeLists.txt:1-2` says examples are "enabled from the root build with `-DBLUEJAY_BUILD_EXAMPLES=ON`", and the comment at `CMakeLists.txt:208` calls them "opt-in", while `CMakeLists.txt:22` turns them on by default.
- `examples/SimpleRenderer.zip` (181 KB) is committed next to `examples/SimpleRenderer/`. It is a snapshot of a folder named "SimpleRenderer - Copy" that contains a `cmake-build-debug/` tree with `CMakeCache.txt`, compiler-id `.exe` and `.obj` files. It duplicates the source, goes stale on the next edit, and carries build output. Delete it and add `cmake-build-*/` to `.gitignore`, which has no such entry.
- `CMakeLists.txt:10` (`PRODUCTION_BUILD ... FORCE`), `CMakeLists.txt:72` (`BLUEJAY_ENABLE_PROFILING` read before it is declared) and `CMakeLists.txt:82-83` (the unused, malformed `RUNTIME` variable) are unchanged from last week.

## 6. Unchanged since 2026-12-09

These files have no changes on `main` since `eff9a83`, so earlier findings stand with the same line numbers: the Veil verbs in the input enum (`InputSystem.h:35-68`), the Rendering/InputSystem module cycle (`CameraController.cpp:3,19-21`, `BindingHotkeys.cpp:4`), the two math vocabularies (`Core.h:9-52`, `Physics.h:9-10`), the `Color4` unsigned subtraction (`Core.h:135-142`), `Clear` doubling as frame start (`Renderer.cpp:35`), the unused `Clock::DeltaTime` (`Clock.h:12`), and the Veil editor in `Source/Editor`. Earlier reports: `reviews/codebase/2026-12-14/` in the project files.

## 7. Found on re-read (code unchanged, earlier reviews missed these)

### 7.1 The pyramid ignores the interpolation that the scene sets up for everything else

`SpinningShapes::Render` computes an interpolated `angle` from the last two fixed ticks (`SpinningShapes.cpp:70-72`) and uses it for the first cube (`SpinningShapes.cpp:75`) and the row of cubes (`SpinningShapes.cpp:81`). The pyramid uses the raw `angle_` (`SpinningShapes.cpp:77`), so it advances in 60 Hz steps while everything beside it is smoothed, and it stutters visibly whenever the frame rate is above or off the fixed rate. Use `angle` there too. This is a one-token fix, and the example exists to demonstrate `FixedAlpha`.

### 7.2 The renderer's arena has a fixed 1 MiB size and an uncaught throw

`Renderer` builds its per-frame arena with a hard-coded `1u << 20` bytes (`Renderer.h:15`). `DrawMesh` takes `vertices * 16` bytes from it on every call (`Renderer.cpp:47-48`) and nothing frees until the next `Clear`. At 16 bytes per clip vertex that is 65,536 vertices per frame in total (the demo scene uses about 1.5 KB), and `Arena::allocate` throws `std::bad_alloc` when it runs out (`ArenaAllocator.h:36`). `Run` has no handler, so a scene that crosses the limit terminates the process mid-frame. Either take the clip vertices from a reusable `std::vector<ClipVertex>` member that grows to the largest mesh drawn (the arena then holds nothing the frame needs), or size the arena from the scene and turn the failure into a logged skip of that draw, not an exception through the frame loop.

### 7.3 `DrawMesh` re-transforms each triangle's vertices

The loop at `Renderer.cpp:50-54` already transforms each vertex into clip space. The triangle loop then transforms the same three vertices again with `modelView` (`Renderer.cpp:66-68`) to get the face normal, so a mesh with `V` vertices and `T` triangles costs `V + 3T` transforms instead of `2V`. For a cube that is 8 + 36 against 16. Keep each vertex's view-space position from the first pass (one transform by `modelView`, then one by `proj`) and read the normal's inputs from that array. This is the loop the CPU rasterizer spends its time in, and Tracy will show it once the meshes grow.

### 7.4 `Renderer.h` has a stray token after `#endif`

`Renderer.h:35` reads `#endif RENDERER_H`, which GCC and Clang warn about ("extra tokens at end of #endif directive") and MSVC reports as C4067. The whole class is also indented one tab (`Renderer.h:8-33`) while the other headers are not. Neither matters to behaviour. Rendering is not in `BLUEJAY_MODULES`, so no header test compiles this file alone (finding 4.1); that is why it has gone unseen. Write `#endif // RENDERER_H`.

### 7.5 `isEntityActive` is dead and two panels have no hotkey

`WorldEditor.h:77` declares `isEntityActive`; nothing else in `Source/Editor` reads or writes it (a grep finds that one line). The Stalker and UI panels have checkboxes (`WorldEditor.cpp:73-74`) but no Ctrl+N shortcut (`EditorViewport.cpp:146-155` stops at `KEY_EIGHT`). Delete the flag. The panel flags are the same state-per-window pattern as finding 3.3; the real fix is the panel list, not more flags.

### 7.6 Two inputs are bound to the same pad button by default

`ACTION_USE_ARTIFACT` and `ACTION_UI_BACK` both default to `SDL_GAMEPAD_BUTTON_BACK` (`InputSystem.cpp:233,251`). Sharing a key on purpose is documented for Jump and Editor Up (`InputSystem.h:151`), but this pair is a menu action and a gameplay action, so one press does both. The shared-binding rule needs one place that says which pairs are allowed, or a check in `CreateAction`.

### 7.7 `Window::Init` and `InputSystem::Init` both initialise the gamepad subsystem

`Window::Init` calls `SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)` (`Window.cpp:32`) and `InputSystem::Init` calls `SDL_InitSubSystem(SDL_INIT_GAMEPAD)` again (`InputSystem.cpp:41`). SDL reference-counts subsystems, so this works, but the pairing with `Shutdown` (`InputSystem.cpp:46`) and `SDL_Quit` (`Window.cpp:182`) is what the comment at `Application.cpp:137` has to explain. One owner for SDL's lifetime removes the comment (architecture candidate 1).

## 8. New this run (code unchanged since 2026-12-13, earlier reviews missed these)

### 8.1 `Physics.h` closes its namespace after its include guard

`Physics.h:385` opens `namespace Physics2D {`. The header then ends with `#endif` at line 482 and the closing `}` of that namespace at line 483, after the guard. The first inclusion parses by accident, because the brace is outside the guard but still reaches the compiler. Every later inclusion in the same translation unit skips the guarded body and keeps a lone `}`, which is a syntax error. `PhysicsWorld.h:11` includes it by a bare name (`<Physics.h>`, not `<Physics/Physics.h>`), so a file that includes both `Physics.h` and `PhysicsWorld.h` reads it twice and fails. Move the brace above the `#endif`. Nothing compiles this header today (`Physics.h` has no `.cpp` and `Physics` is not in `BLUEJAY_MODULES`, `CMakeLists.txt:43`), which is why it has gone unseen; it will surface the day Physics is added.

### 8.2 The Editor and Physics headers include files that exist only as `.backup`

`Source/Editor/WorldEditor.h:5-7` includes `<SceneManager.h>`, `<Player.h>` and `<helpers.h>`. The tree has no such headers: there are 14 `.backup` files under `Source/Runtime/` (Audio 2, Lighting 2, ParticleSystem 2, SaveSystem 4, SceneManagement 4, about 3,400 lines in all), and `SceneManager.h.backup` is the nearest thing to `SceneManager.h`. `Physics.h:13` includes `<Collider.h>`, which exists nowhere, and `Physics.h:9-10` need raylib and raymath, which are not among the vendored libraries (`nlohmann` json is vendored, under `Source/ThirdParty/json-3.12.0`). So three groups of files (`Source/Editor`, `Source/Runtime/Physics`, the `.backup` modules) are Project Veil code kept in the tree in a state that cannot compile, and the header checks and docs sync cannot tell the difference between them and live modules. Fix: one `legacy/` folder outside `Source/` (architecture candidate 6), so that everything under `Source/Runtime` is a module that builds.

### 8.3 The Placement panel stages primitive collider shapes

`PlacementPanel.cpp:108-122` shows a "Collider Shape" combo over `COLLIDER_SHAPE_COUNT` and writes it to `stagingObject.rigidBody3D.collider.shape`. Kuma's 2026-12-12 rule is that all colliders, for physics and rendering, come from the loaded mesh, with no primitive collider types. The editor code is not compiled, so nothing breaks today, but it is the file a mesh-collider editor would be started from. Treat the shape enum (8 references across `Source/Editor`) as a thing to delete, not port.

### 8.4 One 247-line function in the object browser

`WorldEditor::showGameObject` runs from `ObjectBrowser.cpp:146` to line 392, and the file is 521 lines. It is one ImGui function holding every GameObject field editor, so a new property means another block in the middle of it. The sibling functions `showInteractableObject` (`ObjectBrowser.cpp:43`) and `showEntity` (`ObjectBrowser.cpp:94`) are about 50 lines each. This is Veil code that is not compiled, so the cost is future porting: split by property group (transform, physics, state, lifetime) before any of it is brought across.

### 8.5 `Core.h` holds each primitive twice, and three of four builders are unused

`MakeCube()` (`Core.h:146-159`) and the six-colour `MakeCube(...)` (`Core.h:160-178`) repeat the same eight vertices and twelve triangles, and `MakePyramid` does the same at `Core.h:180-200`. Only the two no-argument versions are used (`SpinningShapes.h:18-19`). The no-argument version should call the coloured one with its default palette, which leaves one vertex and triangle table per shape. `Core.h` is also a 201-line global header that holds math, `Mesh`, `Color4` and the primitive tables (architecture candidate 3).

### 8.6 `InputSystem` rebuilds a key list that nothing reads

`Update` scans the whole keyboard state every frame into `heldKeys` (`InputSystem.cpp:122-127`) and the header exposes it through `GetHeldKeys` (`InputSystem.h:141`). No file in `Source`, `examples` or the tests calls `GetHeldKeys`, and `IsActionDown` ignores it and reads live SDL state (`InputSystem.cpp:173-177`). Delete the list, or make `IsActionDown` read it so that down, pressed and released come from the same snapshot (finding 3.3).

### 8.7 The fixed-step contract has no test

`FixedTimestep` (`Clock.h:29-55`) is the piece that `Application.h:26-48` promises behaviour for: catch-up capped at five steps, an alpha in 0..1, a step rate clamped to at least 1. `Source/Tests/CMakeLists.txt:2,6,10` registers three executables (version, memory, frame stats) and none includes `Clock.h`. The pure arithmetic is the easiest code in the engine to test, and the frame-order bug in 3.1 is exactly what a loop-level test would catch. Add one test file for `FixedTimestep` now; it needs no window.


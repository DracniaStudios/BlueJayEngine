# Source code reference

One page per module folder under `Source/`, generated from the code by the weekly docs sync. Each page covers purpose, public API from the headers, dependencies and known gaps. For per-type API pages in the Unity Scripting API style, see the [Documentation index](../README.md). For plans, see the [Game Engine Roadmap](../Game%20Engine%20Roadmap.md).

Last synced: 2026-12-14, at commit `71489ae`.

## Runtime

| Module | Status | Summary |
| --- | --- | --- |
| [Application](Runtime/Application.md) | Active | `Run()` main loop with fixed-step `Game::FixedUpdate`, frame stats and hitch CSVs, benchmark exit code and Tracy zones. |
| [Core](Runtime/Core.md) | Active, in `BLUEJAY_MODULES` | Math, primitive meshes, `Clock`/`FixedTimestep`, `FrameStats` with hitch log, `Arena` and `PoolAllocator`. |
| [InputSystem](Runtime/InputSystem.md) | Active | SDL3 action-based keyboard, mouse and gamepad input with rebinding and F-key hotkeys. |
| [Rendering](Runtime/Rendering.md) | Active | Software rasteriser, first-person `Camera` and fly controller, SDL3 `Window` presenting through SDL GPU, `BlueJay::GPU` creation wrappers and debug scopes. |
| [Physics](Runtime/Physics.md) | Unported (raylib/Veil) | Box rigid bodies and a contact solver; declared but not implemented here. |
| [Audio](Runtime/Audio.md) | Parked (backup only) | FMOD audio manager from Veil. |
| [Lighting](Runtime/Lighting.md) | Parked (backup only) | raylib lighting system from Veil. |
| [ParticleSystem](Runtime/ParticleSystem.md) | Parked (backup only) | raylib particle emitter. |
| [SaveSystem](Runtime/SaveSystem.md) | Parked (backup only) | JSON save stores and save participants. |
| [SceneManagement](Runtime/SceneManagement.md) | Parked (backup only) | Veil scene and scene manager. |
| Networking (`Client/`, `Server/`) | Empty | Only `.gitkeep` files. |
| UI | Empty | Only `.gitkeep`. |

## Other folders

| Page | Summary |
| --- | --- |
| [Editor](Editor.md) | Veil world editor (ImGui panels, gizmo, picking, undo); not built. |
| [Tests](Tests.md) | Version, memory and frame-stats tests, the fly-through benchmark, and public-header rules for `Core`. |
| [Version](Version.md) | `Version.h.in`, `Version.cpp` and the `BlueJay.h` umbrella header. |
| [ThirdParty](ThirdParty.md) | Vendored libraries from `VERSIONS.md` and which ones the code uses. |

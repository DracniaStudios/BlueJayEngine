# Codebase review 2026-12-09

Reviewed commit: `eff9a83bff5474f56eb4dd9e9a9529046b851988` on `origin/main` ("Rename Engine To PascalCase", 2026-12-06). Review by reading only; nothing was built.

| Report | Skill | Status |
|---|---|---|
| [code-quality.md](code-quality.md) | `thermo-nuclear-code-quality-review` | Ran |
| [architecture.html](architecture.html), [architecture.md](architecture.md) | `improve-codebase-architecture` | Ran, unattended: all six candidates written up, no grilling |

The skill's sub-agent exploration step was done inline: the in-scope code is about 6,500 lines, and all of it was read directly.

## Top five findings

1. **The build compiles every Runtime module but declares only Core.** `CMakeLists.txt:96-103` globs all of `Source/Runtime` into the library, while `CMakeLists.txt:42` lists only Core for install and header tests. Application, Rendering and InputSystem ship uninstalled and unchecked, and Physics will be compiled the day it gains a `.cpp`.
2. **`BLUEJAY_HEADLESS` has no code behind it.** No file reads the macro; `Application.cpp:18-20`, `Window.cpp:10` and `InputSystem.cpp:56,124` all require SDL video and keyboard. The fix is a platform seam with an SDL adapter and a null adapter (architecture candidate 1, the top recommendation).
3. **Two math vocabularies with the same global names.** `Core.h:9-45` and raylib via `Physics.h:9-10,16-201` both define `Vector2`/`Vector3`, and handedness is stated differently in `Core.h:81` and `Physics.h:226-227`. That is the Roadmap's coordinate contract being decided twice by accident (architecture candidate 3).
4. **The engine's InputSystem ships Project Veil's actions.** `InputSystem.h:35-68` hard-codes Artifact, Flashlight and Item actions, and the example has to repurpose them (`examples/SimpleRenderer/main.cpp:31-39`). "Down" reads live SDL state while "Pressed" reads the frame snapshot (`InputSystem.cpp:53-58,111-151`) (architecture candidate 2).
5. **The frame loop contradicts its interface.** `Application.h:32` documents FixedUpdate, then Update; `Application.cpp:59-69` runs Update, then FixedUpdate. Nothing can test it because `Run` creates its own clock and window (architecture candidate 4).

## Changes since last week

There is no earlier week's folder. An earlier run today wrote only this README, recording that neither skill could be loaded; both loaded on this run, so this version replaces it. `origin/main` is unchanged since that run (`eff9a83`).

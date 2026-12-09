# Codebase review 2026-12-09

Reviewed commit: `eff9a83bff5474f56eb4dd9e9a9529046b851988` on `origin/main` ("Rename Engine To PascalCase", 2026-12-06). Review by reading only; nothing was built.

| Report | Skill | Status |
|---|---|---|
| [code-quality.md](code-quality.md) | `thermo-nuclear-code-quality-review` | Ran |
| [architecture.html](architecture.html), [architecture.md](architecture.md) | `improve-codebase-architecture` | Ran, unattended: all six candidates written up, no grilling |

Both skills loaded as `anthropic-skills:*`. The architecture skill's sub-agent exploration step was done inline: the in-scope code is about 6,500 lines, and all of it was read directly.

## Top five findings

1. **The build compiles every Runtime module but declares only Core.** `CMakeLists.txt:96-103` globs all of `Source/Runtime` into the library, while `CMakeLists.txt:42` lists only Core for install and the header rules. Application, Rendering and InputSystem ship uninstalled and unchecked, and Physics will be compiled the day it gains a `.cpp` (code-quality 1.1).
2. **`BLUEJAY_HEADLESS` has no code behind it.** No file reads the macro; `Application.cpp:20`, `Window.cpp:10` and `InputSystem.cpp:56,124` all require SDL video and keyboard. The fix is a platform seam with an SDL adapter and a null adapter (code-quality 1.2, architecture candidate 1, the top recommendation).
3. **The engine's InputSystem ships Project Veil's verbs, and it is tangled with Rendering.** `InputSystem.h:35-68` hard-codes Artifact, Flashlight and Item actions, and "Down" reads live SDL state while "Pressed" reads the frame snapshot (`InputSystem.cpp:53-58,111-151`). `CameraController.cpp:19-21` (Rendering) reads those actions, and `BindingHotkeys.cpp:4` (InputSystem) includes `Window`, so the two modules depend on each other (code-quality 1.3, 2.1, 3.1; architecture candidate 2).
4. **Two math vocabularies with the same global names.** `Core.h:9-52` and raylib via `Physics.h:9-10` both define `Vector2`/`Vector3`, and handedness is stated differently in `Core.h:81` and `Physics.h:226-227`. That is the Roadmap's coordinate contract being decided twice by accident (code-quality 1.4, architecture candidate 3).
5. **The frame loop contradicts its interface.** `Application.h:32` documents FixedUpdate, then Update; `Application.cpp:59-69` runs Update, then FixedUpdate. Nothing can test it because `Run` creates its own clock and window (code-quality 3.2, architecture candidate 4).

## Changes since the last review

There is no earlier dated folder in `Reviews/`; the previous version of this same folder (commit `fbd5f5b`, run earlier today) is the baseline. `origin/main` is unchanged since then (`eff9a83`), so the code findings carry over. This run re-read the code and added what the first pass missed: the Rendering/InputSystem module cycle (`CameraController`, `BindingHotkeys`), the latent unsaved gamepad rebind in `BindingHotkeys`, the dead `isEntityActive` panel flag, the unused `Clock::DeltaTime`, the wrong reuse comment in `PoolAllocator.h`, and `BLUEJAY_ENABLE_PROFILING` being read before it is declared. Architecture candidate 2 now covers the module cycle; the other five candidates are unchanged in substance.

## Report check

Every `path:line` citation in the four files was extracted by script, opened against `eff9a83` and compared with the claim by reading the cited lines. That is 163 citations, counted per line or range: 109 in `code-quality.md`, 19 in `architecture.md`, 5 in `architecture.html` and 30 in this README (the last includes the superseded line numbers quoted below). Two citations written during this run were wrong and fixed before delivery (`EditorViewport.cpp:146-155` and `PlacementPanel.cpp:256-310` had been narrowed too far). Corrections made to the earlier version of this folder:

- `WorldEditor.cpp:316-325`, `:335-344` and `:434-453` pointed past the end of the 184-line file. The panel draw list is at `WorldEditor.cpp:46-55`, the checkboxes at `:65-74`, and the three `getActive*` functions at `:164-183`.
- The twelve panel booleans are at `WorldEditor.h:71-82`, not `:69-82` (lines 69-70 are the master switch and mouse-capture flag). Only eight panels have Ctrl+number hotkeys (`EditorViewport.cpp:146-155`), not all twelve, and `isEntityActive` has neither a hotkey nor a checkbox.
- The spawn branch on object kind is `PlacementPanel.cpp:256-310` (the whole `switch`), not `:264-303`. `EditorGizmo`'s class starts at `EditorGizmo.h:53`, not `:54`.
- "180 lines of operators" in `Physics.h:16-201` was stated as unconditional; the block is compiled only when `RAYMATH_DISABLE_CPP_OPERATORS` is defined, and the reports now say so.
- `CMakeLists.txt:125-126` is now `:125-127` (the full `if` block), `:156` is `:156-160`, and the comment range `:37-40` is `:37-39`. `Source/Tests/CMakeLists.txt:15,28` is now `:14,27` (the `foreach` lines that read `BLUEJAY_MODULES`).
- `Application.cpp:18-20` narrowed to `:20`, the line that returns 1 on window failure.
- "About 575 lines across the four SDL-touching modules" in the top recommendation is now "about 530 lines across the four `.cpp` files", the count measured on this run.

`architecture.md` and `architecture.html` were compared heading by heading: both list the same six candidates in the same order with the same strengths, and both name candidate 1 as the top recommendation. The top five above match sections of `code-quality.md` and the architecture candidates as cross-referenced.

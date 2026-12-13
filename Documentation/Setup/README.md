# Setup

How to set up each part of BlueJay, which files and functions make it work, and why it is built that way. Read the pages in order the first time: each one assumes the parts above it are working.

For what each type's API looks like, see the [Scripting API index](../README.md). For what each module contains, see the [Source code reference](../Source/README.md).

| # | Page | What you set up |
| --- | --- | --- |
| 1 | [Build](Build.md) | CMake, presets, build options and the generated version header. |
| 2 | [Third-party libraries](ThirdParty.md) | The vendored libraries and the one target the engine links. |
| 3 | [Application loop](Application.md) | `Run()`, `AppConfig` and the `Game` class a game implements. |
| 4 | [Window and GPU device](WindowAndGPU.md) | The SDL3 window, the SDL3 GPU device and the present path. |
| 5 | [GPU object creation and debug labels](GPUDebugging.md) | The counted, named `Create*` wrappers and the debug groups for captures. |
| 6 | [CPU renderer and camera](Rendering.md) | The software rasteriser, `Camera` and `CameraController`. |
| 7 | [Input](Input.md) | Actions, bindings, rebinding hotkeys and `bindings.cfg`. |
| 8 | [Profiling and benchmarks](Profiling.md) | Tracy, `FrameStats`, the CSV files and the fly-through benchmark. |
| 9 | [Tests](Tests.md) | CTest, the unit tests and the public-header rules. |
| 10 | [Using BlueJay from a game](UsingFromAGame.md) | Linking `BlueJay::Engine` into a game repo such as Project Veil. |

Physics, Editor and the modules parked in `.backup` files are not covered: they do not compile inside BlueJay yet.

Last checked against `main` at commit `d54bb8a` (Step 1 of the renderer plan merged).

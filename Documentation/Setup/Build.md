# Build

BlueJay is one CMake project that builds a static library, `bluejay_engine` (alias `BlueJay::Engine`), plus the examples and tests. It needs CMake 3.25+, a C++23 compiler and, on Windows, MSVC with Ninja.

## Set it up

1. Clone the repo with `Source/ThirdParty/` present (the vendored libraries are committed).
2. Pick a preset and configure: `cmake --preset x64-debug` (or open the folder in Visual Studio, which reads `CMakePresets.json`).
3. Build: `cmake --build out/build/x64-debug`. Executables land in `out/build/<preset>/Build/`.

## Presets

| Preset | Build type | Tracy | GPU debug | Use it for |
| --- | --- | --- | --- | --- |
| `x64-debug` | Debug | Off | On | Day-to-day work and stepping through code. |
| `x64-release` | Release | Off | Off | What players would run. |
| `x64-profile` | RelWithDebInfo | On | Off | Frame-time measurements and Tracy captures. |
| `x86-debug` / `x86-release` | Debug / Release | Off | On / Off | 32-bit checks only. |
| `linux-debug` / `macos-debug` | Debug | Off | On | Non-Windows hosts (picked by `condition`). |

All presets build into `out/build/<preset>/` with the Ninja generator.

## Files and why

| File | What it does | Why |
| --- | --- | --- |
| `CMakeLists.txt` | Defines the options, globs `Source/Runtime/**/*.cpp` into `bluejay_engine`, links `BlueJay::ThirdParty`, adds `examples/` and `Source/Tests/`. | One target keeps the build simple while modules are still being ported; the folder layout already matches a later per-module split. |
| `CMakePresets.json` | The presets above. | Every machine configures the same way, and Visual Studio picks them up without extra setup. |
| `Source/Version.h.in` | Template for the generated `Core/Version.h`: version numbers and `BLUEJAY_GIT_COMMIT`. | `configure_file` fills it in, so the version and commit come from CMake instead of being typed by hand. |
| `Source/Version.cpp` | `BlueJay::VersionString()`. | Calling it proves the program linked the same library its headers came from. |
| `Source/Runtime/BlueJay.h` | Umbrella header. | A game can include one header, or individual `<Module/...>` headers. |

## Options

| Option | Default | What it does |
| --- | --- | --- |
| `BLUEJAY_BUILD_TESTS` | ON | Builds `Source/Tests/` and calls `enable_testing()` at the root, which CTest needs. |
| `BLUEJAY_BUILD_EXAMPLES` | ON | Builds `examples/` (`simple_renderer`). |
| `BLUEJAY_INSTALL` | ON when top level | Install rules and `find_package(BlueJay)` files. |
| `BLUEJAY_HEADLESS` | OFF | Defines `BLUEJAY_HEADLESS=1` for builds without window, audio or input (servers, CI). |
| `BLUEJAY_GPU_DEBUG` | ON | Becomes the macro `BLUEJAY_GPU_DEBUG`, 1 unless the option is off or the config is Release. Turns on SDL GPU validation and debug labels. |
| `BLUEJAY_ENABLE_PROFILING` | OFF | Sets `TRACY_ENABLE`, so the Tracy macros compile to real zones. Defined in `Source/ThirdParty/CMakeLists.txt`. |

Two more definitions are set without an option. `BLUEJAY_BUILD_CONFIG` is `"$<CONFIG>"` (for example `"RelWithDebInfo"`), and `BLUEJAY_GIT_COMMIT` comes from `git rev-parse --short HEAD` at configure time, or `"Unknown"` without git. Both are written into the benchmark CSV so rows can be compared later; re-run configure after a commit to refresh the hash.

`BLUEJAY_MODULES` (currently `Core`) lists the modules that are installed and covered by the header tests. Add a module to it once its code compiles inside BlueJay without Veil code.

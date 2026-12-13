# Third-party libraries

Every library is vendored as pruned source under `Source/ThirdParty/` and built as a static library. The engine links one umbrella target, `BlueJay::ThirdParty`, privately, so no backend type leaks into a public header.

## Set it up

Nothing to download: the root `CMakeLists.txt` calls `add_subdirectory(Source/ThirdParty)`. To update a library, replace its folder, prune it the same way, and update its row in `Source/ThirdParty/VERSIONS.md`.

## Files and why

| File | What it does | Why |
| --- | --- | --- |
| `Source/ThirdParty/CMakeLists.txt` | Adds each library with its tests, samples and install rules off (`_tp_set`), collects the targets (`_tp_register`) and exposes `BlueJay::ThirdParty`. | One place controls every library's options, and builds stay reproducible without a package manager. |
| `Source/ThirdParty/VERSIONS.md` | Pinned version and what was removed from each library. | Shows what is vendored and how to update it safely. |
| `cmake/CheckPublicHeaders.cmake` | Fails if a public header includes a backend header. Run by the tests. | Keeps SDL, EnTT and friends behind the engine's own types, so the backend can change (SDL3 GPU to Vulkan) without breaking games. |

## Libraries in use today

| Library | Used by | Why |
| --- | --- | --- |
| SDL3 (3.4.x) | `Window`, `InputSystem`, `Application` | Window, input, gamepads and the SDL3 GPU device that prototypes the renderer before Vulkan 1.4. |
| Tracy | `Application`, `Renderer`, `Window`, `GPUScope.h` | CPU zones, plots and messages for frame profiling. |

The rest (mimalloc, quill, Sentry Native, EnTT, Flecs, Jolt, box3d, Recast, ozz, ACL, fastgltf, meshoptimizer, FreeType, HarfBuzz, ImGui, KTX, GameNetworkingSockets, efsw) is built and linked but not called yet. They are there for later roadmap steps.

## Options

| Option | Default | What it does |
| --- | --- | --- |
| `BLUEJAY_ENABLE_PROFILING` | OFF | Turns Tracy on (`TRACY_ENABLE`). The `x64-profile` preset sets it. |
| `BLUEJAY_ENABLE_NETWORKING` | AUTO | Builds GameNetworkingSockets when Protobuf (and OpenSSL off Windows) is found. |
| `BLUEJAY_IMGUI_BACKEND_*` | OFF | Extra ImGui backends (Vulkan, OpenGL3, DX11, DX12). SDL3, SDL_Renderer and SDL_GPU are always built. |

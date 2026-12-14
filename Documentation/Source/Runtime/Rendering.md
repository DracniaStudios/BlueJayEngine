# Rendering

Source: `Source/Runtime/Rendering/` (`Camera.h`, `CameraController.h`, `CameraController.cpp`, `GPUCreate.h`, `GPUCreate.cpp`, `GPUScope.h`, `GPUScope.cpp`, `Renderer.h`, `Renderer.cpp`, `Window.h`, `Window.cpp`)

## Purpose

A CPU software rasteriser for flat-shaded meshes, a first-person camera, and an SDL3 window that presents the CPU framebuffer through the SDL GPU API. The window owns an `SDL_GPUDevice`, uploads the CPU pixels to a GPU texture each frame and blits them to the swapchain. This is the interim renderer; the planned GPU renderer is described in the Roadmap and "Clustered Forward Hybrid Renderer Steps.md".

## Public API

All types are in the global namespace except the `BlueJay::GPU` creation wrappers.

### `class Camera` (`Camera.h`, header-only)

| Member | Description |
| --- | --- |
| `position` | Default `{0, 0, 7}`. |
| `yaw`, `pitch` | Radians. Yaw 0 looks down -Z; positive pitch looks up. |
| `Forward()`, `Right()` | Direction vectors from yaw and pitch. |
| `Look(deltaYaw, deltaPitch)` | Adds to yaw and pitch; pitch is clamped to ±1.55 rad. |
| `ToViewSpace(direction)` | Rotates a world direction into view space (no translation). |
| `View()` | View matrix: `RotationX(-pitch) * RotationY(-yaw) * Translation(-position)`. |

### `class CameraController`

Fly camera. `Update(Camera&, InputSystem::InputSystem&, float dt) const` reads mouse delta and right stick for look, move actions and left stick for movement, `ACTION_EDITOR_UP/DOWN` for vertical, and `ACTION_MOVE_SPRINT` for speed. Tunables: `moveSpeed` (4), `sprintMultiplier` (2), `mouseSens` (0.0025 rad/count), `stickLookSpeed` (2.5 rad/s).

### `class Renderer`

| Member | Description |
| --- | --- |
| `Renderer(int w, int h)` | Allocates colour and depth buffers and a 1 MiB per-frame `BlueJay::Memory::Arena`. |
| `Clear(uint32_t argb)` | Fills colour, resets depth to 1.0, resets the arena. |
| `DrawMesh(mesh, model, view, proj, lightDir)` | Transforms vertices into the arena, culls back faces, applies ambient 0.2 + diffuse 0.8 flat lighting, clips against the near plane, and fills triangles with a depth test. |
| `Pixels()` | Pointer to the ARGB8888 framebuffer. |

Colours are packed with a gamma 2.0 approximation of sRGB.

### `class Window`

SDL types are only forward-declared in `Window.h`; every SDL call is in `Window.cpp`. Not copyable.

| Member | Description |
| --- | --- |
| `title` | Window title string. Default `"BlueJay - Window (Version)"`. |
| `Init()` | `SDL_Init` for video and gamepad. Returns `false` on failure. |
| `InitRenderer()` | Creates a resizable window at 2x the logical size, sets `SDL_HINT_GPU_DRIVER` to `"vulkan"`, creates an `SDL_GPUDevice` for SPIR-V or DXIL shaders (debug mode when `BLUEJAY_GPU_DEBUG` is 1) and claims the window for it. |
| `InitTexture()` | Creates the 640x320 `B8G8R8A8_UNORM` framebuffer texture and an upload transfer buffer, both through the `BlueJay::GPU` wrappers. |
| `Shutdown()` | Waits for the GPU, releases the texture, transfer buffer and window claim, destroys the device and window, and calls `SDL_Quit`. Safe to call twice; the destructor calls it. |
| `Present(const uint32_t* pixels, uint64_t frameIndex)` | Copies a `SCREEN_WIDTH` x `SCREEN_HEIGHT` ARGB8888 framebuffer into the transfer buffer, uploads it in a copy pass, and blits it to the swapchain at the largest whole-number scale that fits, centred, with nearest filtering. With `BLUEJAY_GPU_DEBUG` it inserts a `"Frame <n>"` debug label. |
| `UseBenchmarkPresentMode()` | Switches the swapchain to immediate, else mailbox, else keeps vsync. |
| `PresentModeName()` | `"vsync"`, `"immediate"` or `"mailbox"`. |
| `DriverName()` | `SDL_GetGPUDeviceDriver`, or `"none"` without a device. |
| `SetTitle(const char*)`, `SetMouseCaptured(bool)` | Title and relative mouse mode. |

`SCREEN_WIDTH` (640) and `SCREEN_HEIGHT` (320) are constants in an anonymous namespace in `Window.h`.

### SDL GPU creation wrappers (`GPUCreate.h`, `BlueJay::GPU`)

Every SDL GPU object should be created through these, so it carries a debug name for RenderDoc / Nsight / RGP captures and the `BlueJay::Stats` counters cannot be skipped. The header only forward-declares SDL types. Each wrapper copies the caller's `props` into a temporary property set and adds the name; names appear only on a device created with debug mode on.

| Function | Wraps | Counter |
| --- | --- | --- |
| `CreateShader(device, info, name)` | `SDL_CreateGPUShader` | None |
| `CreateGraphicsPipeline(device, info, name)` | `SDL_CreateGPUGraphicsPipeline` | `shaderCompiles` |
| `CreateComputePipeline(device, info, name)` | `SDL_CreateGPUComputePipeline` | None |
| `CreateBuffer(device, info, name)` | `SDL_CreateGPUBuffer` | `bufferReallocs` |
| `CreateTexture(device, info, name)` | `SDL_CreateGPUTexture` | None (render targets are recreated on resize) |
| `CreateTransferBuffer(device, info, name)` | `SDL_CreateGPUTransferBuffer` | None |

`class GPUDebugGroup(commandBuffer, name)` (global namespace, same header) is a scope guard around `SDL_PushGPUDebugGroup` / `SDL_PopGPUDebugGroup`. Not copyable.

### GPU debug scopes (`GPUScope.h`)

| Name | Description |
| --- | --- |
| `struct GPUScope(commandBuffer, name)` | Pushes and pops an SDL GPU debug group, but only when `BLUEJAY_GPU_DEBUG` is 1; otherwise it does nothing. |
| `BLUEJAY_GPU_SCOPE(commandBuffer, name)` | Opens a Tracy `ZoneScopedN(name)` and a `GPUScope` for the enclosing block. `name` must be a string literal. Used in `Window::Present`. |

`BLUEJAY_GPU_DEBUG` is a public compile definition of `bluejay_engine`: 1 when the CMake option `BLUEJAY_GPU_DEBUG` is `ON` (default) and the config is not Release, else 0.

## Dependencies

- [Core](Core.md): math types, `Mesh`, `Arena`, `BlueJay::Stats` (`GPUCreate.cpp`).
- [InputSystem](InputSystem.md): `CameraController` only.
- ThirdParty: SDL3 (`Window.cpp`, `GPUCreate.cpp`, `GPUScope.h`), Tracy (zones in `Renderer.cpp`, `Window.cpp` and `GPUScope.h`).

## Known gaps

- `Renderer.h` ends with `#endif RENDERER_H`; the trailing token is non-standard and draws a compiler warning.
- `Window.h` declares `SCREEN_WIDTH`/`SCREEN_HEIGHT` in an anonymous namespace inside a header, so every translation unit gets its own copy, and the size cannot change at run time.
- `DrawMesh` allocates from the 1 MiB arena per mesh per frame and throws `std::bad_alloc` once a frame's vertices exceed it.
- No textures, per-vertex attributes, far-plane or side clipping (triangles are only clipped to the screen rectangle during fill).
- `InitRenderer` pins `SDL_HINT_GPU_DRIVER` to `"vulkan"`, so the DXIL shader format it requests is never used, and a machine without Vulkan gets no device.
- `Present` does not check the results of `SDL_AcquireGPUCommandBuffer` or `SDL_MapGPUTransferBuffer` before using them.
- Two debug-group helpers exist: `GPUDebugGroup` (always active, unused) and `GPUScope` (compiled out without `BLUEJAY_GPU_DEBUG`). `GPUScope.cpp` only includes its header.
- `GPUScope.h` includes `<SDL3/SDL_gpu.h>` and `<tracy/Tracy.hpp>`, unlike `Window.h` and `GPUCreate.h`, which keep SDL out of the header. The public-header check does not catch it because Rendering is not in `BLUEJAY_MODULES`.
- `CreateShader`, `CreateGraphicsPipeline`, `CreateComputePipeline` and `CreateBuffer` have no callers yet; only `CreateTexture` and `CreateTransferBuffer` are used, by `Window`.
- No `BLUEJAY_HEADLESS` guard: `Window` always needs a display and GPU.

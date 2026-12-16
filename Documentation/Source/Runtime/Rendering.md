# Rendering

Source: `Source/Runtime/Rendering/` (`Camera/Camera.h`, `Camera/CameraController.h`, `Camera/CameraController.cpp`, `Frame/FramePacket.h`, `Frame/FramePipeline.h`, `Frame/FramePipeline.cpp`, `GPU/GPUCreate.h`, `GPU/GPUCreate.cpp`, `GPU/GPUScope.h`, `GPU/GPUScope.cpp`, `MeshLibrary.h`, `Renderer.h`, `Renderer.cpp`, `Window.h`, `Window.cpp`)

## Purpose

A CPU software rasteriser for flat-shaded meshes, a first-person camera, and an SDL3 window that presents the CPU framebuffer. This is the interim renderer; the planned GPU renderer is described in the Roadmap and the project's renderer plan.

## Public API

All types are in the global namespace.

### `class Camera` (`Camera/Camera.h`, header-only)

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

| Member | Description |
| --- | --- |
| `title` | Window title string. |
| `Init()`, `InitRenderer()`, `InitTexture()` | Call in order; each returns `false` on failure. Creates a resizable window at 2x the logical size with letterboxed logical presentation. |
| `Shutdown()` | Destroys SDL objects and calls `SDL_Quit`. Safe to call twice; the destructor calls it. |
| `Present(const uint32_t* pixels)` | Uploads a `SCREEN_WIDTH` x `SCREEN_HEIGHT` framebuffer and presents it with nearest filtering. |
| `SetTitle(const char*)`, `SetMouseCaptured(bool)` | Title and relative mouse mode. |

`SCREEN_WIDTH` (640) and `SCREEN_HEIGHT` (320) are constants in an anonymous namespace in `Window.h`.

### SDL GPU creation wrappers (`GPU/GPUCreate.h`)

Instrumentation for the planned GPU renderer: every SDL GPU object is created through these, so it carries a debug name for RenderDoc / Nsight / RGP captures and the `BlueJay::Stats` counters cannot be skipped. The header only forward-declares SDL types. Each wrapper copies the caller's `props` and adds the name; names appear only on a device created with debug mode on.

| Member | Description |
| --- | --- |
| `CreateGraphicsPipeline(device, info, name)` | `SDL_CreateGPUGraphicsPipeline` with a name. Bumps `shaderCompiles`. |
| `CreateBuffer(device, info, name)` | `SDL_CreateGPUBuffer` with a name. Bumps `bufferReallocs`. |
| `CreateTexture(device, info, name)` | `SDL_CreateGPUTexture` with a name. Not counted, because render targets are recreated on resize. |
| `class GPUDebugGroup(commandBuffer, name)` | Scope guard around `SDL_PushGPUDebugGroup` / `SDL_PopGPUDebugGroup`, to label a pass in a capture. Not copyable. |

## Dependencies

- [Core](Core.md): math types, `Mesh`, `Arena`, `BlueJay::Stats` (`GPUCreate.cpp`).
- [InputSystem](InputSystem.md): `CameraController` only.
- ThirdParty: SDL3 (`Window.cpp`, `GPUCreate.cpp`), Tracy (zones in `Renderer.cpp` and `Window.cpp`).

## Known gaps

- `Renderer.h` ends with `#endif RENDERER_H`; the trailing token is non-standard and draws a compiler warning.
- `Window.h` declares `SCREEN_WIDTH`/`SCREEN_HEIGHT` in an anonymous namespace inside a header, so every translation unit gets its own copy, and the size cannot change at run time.
- `DrawMesh` allocates from the 1 MiB arena per mesh per frame and throws `std::bad_alloc` once a frame's vertices exceed it.
- No textures, per-vertex attributes, far-plane or side clipping (triangles are only clipped to the screen rectangle during fill).
- Nothing calls the `GPUCreate` wrappers yet: there is no `SDL_GPUDevice`, so they are compiled but not exercised at run time.

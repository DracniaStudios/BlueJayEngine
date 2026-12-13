# Window and GPU device

`Window` creates the SDL3 window and an SDL3 GPU device, then shows the CPU renderer's pixels by uploading them to a GPU texture and blitting that to the swapchain. The CPU rasteriser is temporary; the device is what the clustered forward renderer will build on.

## Set it up

`Run()` already calls these in order; a game does not touch `Window` directly.

1. `Init()`: `SDL_Init(VIDEO | GAMEPAD)`.
2. `InitRenderer()`: window at 2x the framebuffer size, `SDL_HINT_GPU_DRIVER = "vulkan"`, `SDL_CreateGPUDevice(SPIRV | DXIL, BLUEJAY_GPU_DEBUG, nullptr)`, `SDL_ClaimWindowForGPUDevice`.
3. `InitTexture()`: the 640x320 `"CPU Framebuffer"` texture and the `"Framebuffer Upload"` transfer buffer, both through `BlueJay::GPU::Create*`.
4. Optional: `UseBenchmarkPresentMode()` when `benchmarkSeconds > 0`.

Vulkan needs a GPU driver with Vulkan support. With `BLUEJAY_GPU_DEBUG` on, install the Vulkan SDK to get validation messages; without it SDL logs "Validation layers not found" and carries on.

## Files and functions

| File | Function | What it does | Why |
| --- | --- | --- | --- |
| `Source/Runtime/Rendering/Window.h` | `SCREEN_WIDTH`, `SCREEN_HEIGHT` | 640x320 framebuffer size. | The CPU rasteriser's fixed resolution. |
| same | members `device`, `frameBuffer`, `upload`, `presentModeName` | The GPU objects the window owns. | SDL types are forward declared only, so the header stays backend-free. |
| `Source/Runtime/Rendering/Window.cpp` | `InitRenderer()` | Creates the window and device and claims the window. | Vulkan is forced because it is the shipping API, and on D3D12 SDL's debug labels need `WinPixEventRuntime.dll`. |
| same | `InitTexture()` | Creates the BGRA texture and upload buffer. | The rasteriser packs `0xAARRGGBB`, which sits in memory as B, G, R, A, so `B8G8R8A8_UNORM` needs no swizzle. |
| same | `Present(pixels, frameIndex)` | Maps the upload buffer, copies pixels, uploads to the texture in a copy pass, acquires the swapchain and blits with letterboxing. | The smallest GPU path that shows the CPU image and gives a real command buffer to label. A minimised window returns no swapchain texture, so the blit is skipped but the command buffer is still submitted. |
| same | `LetterboxRect()` (file-local) | Largest whole-number scale that fits the window, centred. | Replaces `SDL_SetRenderLogicalPresentation` from the old `SDL_Renderer` path and keeps pixels square. |
| same | `UseBenchmarkPresentMode()` | Immediate, else mailbox, else VSYNC; stores the name. | VSYNC caps every frame at 16.67 ms and hides headroom in benchmark numbers. |
| same | `DriverName()`, `PresentModeName()` | Strings for the CSV. | Rows from different drivers or present modes should not be compared blindly. |
| same | `Shutdown()` | Waits for the GPU, releases the buffer and texture, releases the window, destroys the device, then the window. | Destroying in reverse order avoids use-after-free inside the driver. Safe to call twice. |

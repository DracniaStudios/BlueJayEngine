# GPU object creation and debug labels

Every SDL GPU object is created through a `BlueJay::GPU::Create*` wrapper that gives it a debug name and, for pipelines and buffers, bumps a counter. Debug groups name each part of a frame so RenderDoc or Nsight captures read like the code.

## Set it up

1. Never call `SDL_CreateGPU*` directly; call the matching wrapper with a name. Check with `git grep -n "SDL_CreateGPU" -- Source examples ':!Source/Runtime/Rendering/GPUCreate.cpp' ':!Source/ThirdParty'`.
2. Wrap each pass in `BLUEJAY_GPU_SCOPE(cmd, "Name");` inside its own `{ }` block.
3. To see names and groups in a capture, build with `BLUEJAY_GPU_DEBUG` on (`x64-debug`), launch the exe from RenderDoc or Nsight Graphics and capture a frame.

## Files and functions

| File | Function or type | What it does | Why |
| --- | --- | --- | --- |
| `Source/Runtime/Rendering/GPUCreate.h/.cpp` | `CreateShader`, `CreateComputePipeline`, `CreateTexture`, `CreateTransferBuffer` | Create the object with a `SDL_PROP_GPU_*_CREATE_NAME_STRING` name. Not counted. | Named at creation, which is thread safe, unlike `SDL_SetGPUTextureName`. Textures are not counted because render targets are recreated on resize. |
| same | `CreateGraphicsPipeline` | Same, and bumps `BlueJay::Stats::shaderCompiles`. | A pipeline built mid-game is a hitch; the counter makes it visible. |
| same | `CreateBuffer` | Same, and bumps `BlueJay::Stats::bufferReallocs`. | A buffer created or grown mid-game is a hitch too. |
| `GPUCreate.cpp` | `NamedProps` (file-local) | Copies the caller's property set and adds the name, then destroys it. | The caller's own properties are kept and never modified. |
| `Source/Runtime/Rendering/GPUScope.h` | `GPUScope`, `BLUEJAY_GPU_SCOPE(cmd, name)` | Opens a Tracy zone and an SDL GPU debug group with the same name; the group pops at the end of the block. | CPU and GPU captures line up by name. In builds where `BLUEJAY_GPU_DEBUG` is 0 the GPU half compiles away. |
| `Window.cpp` | labels in `Present()` | Groups "Frame", "Upload CPU Framebuffer", "Blit To Swapchain" plus a `"Frame N"` label. | `N` matches `frame_index` in `hitches.csv`, so a slow frame can be found in a capture. |

Push and pop a group in the same pass, or fully around it; SDL scopes a group pushed inside a pass to that pass on some backends. The VSYNC wait happens inside `SDL_WaitAndAcquireGPUSwapchainTexture`, so it shows up under "Blit To Swapchain", not as a slow blit.

## Known gaps

`GPUCreate.h` also declares a `GPUDebugGroup` class that does the same job as `GPUScope` without the Tracy zone and is not used; keep one of them. The `x64-profile` preset sets `BLUEJAY_GPU_DEBUG` OFF, so profile builds have Tracy but no GPU labels; use `x64-debug` for labelled captures, or turn it on in the profile preset.

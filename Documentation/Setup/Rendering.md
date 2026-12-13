# CPU renderer and camera

`Renderer` is a software rasteriser that draws flat-shaded, z-buffered, back-face-culled meshes into a 640x320 ARGB buffer. It stands in for the GPU renderer until the clustered forward passes exist, and will be retired rather than extended.

## Set it up

In `Game::Render`, call `renderer.Clear(argb)` once, then `renderer.DrawMesh(mesh, model, view, proj, lightDir)` per mesh. `Run()` hands `renderer.Pixels()` to `Window::Present`. `examples/SimpleRenderer/SpinningShapes.cpp` is the reference scene.

## Files and functions

| File | Function or type | What it does | Why |
| --- | --- | --- | --- |
| `Source/Runtime/Rendering/Renderer.h/.cpp` | `Clear`, `DrawMesh`, `Pixels` | Clears colour and depth, transforms and rasterises triangles, exposes the buffer. | Gives the loop, camera and instrumentation something real to drive before the GPU renderer. |
| same | `FillTriangle`, `Pack` (private) | Bounding-box fill using edge functions, with a depth test; packs a 0..1 colour to `0xAARRGGBB`. | `Pack`'s layout is why the GPU texture is `B8G8R8A8_UNORM`. |
| `Source/Runtime/Core/Core.h` | `Vector3`, `Matrix4x4`, `Perspective`, `Translation`, `RotationX/Y`, `TransformPoint`, `MakeCube`, `MakePyramid` | Math and test meshes. Right-handed, camera looks down -Z, clip depth 0..1. | Self-contained math with no backend; depth 0..1 matches Vulkan and SDL GPU. |
| `Source/Runtime/Rendering/Camera.h` | `Camera` (`position`, `yaw`, `pitch`, `View`, `Look`, `ToViewSpace`) | First-person camera; pitch clamped just under 90 degrees. | `View()` is the inverse of the camera's transform, so the renderer only needs matrices. |
| `Source/Runtime/Rendering/CameraController.h/.cpp` | `CameraController::Update` | Mouse or right stick looks, move actions or left stick move, sprint multiplier. | Keeps input handling out of `Camera`, so the fly-through can drive the same camera. |
| `examples/SimpleRenderer/SpinningShapes.h/.cpp` | `SpinningShapes`, `FollowPath` | Demo scene: a spinning cube and pyramid with a row of 10 cubes behind them; `EnableFlyThrough` follows fixed waypoints for 30 s. | A repeatable scene for benchmarks. The spin advances in `FixedUpdate` and is blended with `FixedAlpha()`. |

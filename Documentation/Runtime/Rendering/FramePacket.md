# FramePacket

struct in `BlueJay::Render` / Implemented in: [`Rendering/Frame/FramePacket.h`](../../../Source/Runtime/Rendering/Frame/FramePacket.h)

## Description

Everything the renderer knows about one frame of the game world.

[Game.Extract](../Application/Game.md#gameextract) fills a `FramePacket` once per frame. From then on the renderer reads only the packet, never the game or its ECS. The test `bluejay.rendering_reads_packet_only` fails the build if any file under `Source/Runtime/Rendering` includes an EnTT or flecs header.

The packet is plain data. Its [draws](#framepacketdraws) span points into the frame's arena, so the packet is only valid until that arena is reset, [FramesInFlight](#framesinflight) frames later.

```cpp
void MyGame::Extract(BlueJay::Render::FramePacket& packet,
                     BlueJay::Memory::Arena& frameArena, float fixedAlpha) {
    using namespace BlueJay::Render;

    packet.view.view = camera.ViewMatrix();
    packet.view.projection = camera.ProjectionMatrix();
    packet.view.lightDirection = sunDirectionView;

    packet.draws = BlueJay::Memory::AllocateArray<DrawItem>(frameArena, shapes.size());
    for (size_t i = 0; i < shapes.size(); ++i) {
        packet.draws[i] = { shapes[i].mesh, shapes[i].ModelAt(fixedAlpha) };
    }
}
```

Additional resources: [FramePipeline](FramePipeline.md), [MeshLibrary](MeshLibrary.md), [Game](../Application/Game.md), [Arena](../Core/Arena.md).

## Properties

| Property | Description |
| --- | --- |
| [frameIndex](#framepacketframeindex) | Number of the frame this packet is for. |
| [view](#framepacketview) | Camera and light for the frame. |
| [draws](#framepacketdraws) | Meshes to draw this frame. |

## Related Types

| Type | Description |
| --- | --- |
| [ViewData](#viewdata) | Camera matrices, light direction and clear color. |
| [DrawItem](#drawitem) | One mesh and where to draw it. |

## Constants

| Constant | Description |
| --- | --- |
| [FramesInFlight](#framesinflight) | Frames that can be in flight at once. |

---

## FramePacket.frameIndex

### Declaration

```cpp
uint64_t frameIndex = 0;
```

### Description

Number of the frame this packet is for.

[Run](../Application/Game.md#run) sets it before it calls `Extract`. It counts up by one per rendered frame, so `frameIndex % FramesInFlight` picks the frame's arena.

---

## FramePacket.view

### Declaration

```cpp
ViewData view;
```

### Description

Camera and light for the frame. See [ViewData](#viewdata).

---

## FramePacket.draws

### Declaration

```cpp
std::span<DrawItem> draws;
```

### Description

Meshes to draw this frame, in any order.

Allocate the items from the frame arena passed to `Extract`, for example with [AllocateArray](../Core/Arena.md#allocatearray). [PrepareFrame](FramePipeline.md#prepareframe) sorts them, so the order you write them in does not matter.

---

## ViewData

### Declaration

```cpp
struct ViewData {
    Matrix4x4 view;
    Matrix4x4 projection;
    Vector3 lightDirection;
    uint32_t clearColor = 0xFF000000;
};
```

### Fields

| Field | Description |
| --- | --- |
| `view` | World space to view space. The camera looks down -Z. |
| `projection` | View space to clip space. |
| `lightDirection` | Direction toward the light, in view space, normalized. |
| `clearColor` | Background color, packed ARGB8888. Defaults to opaque black. |

---

## DrawItem

### Declaration

```cpp
struct DrawItem {
    MeshId mesh = 0;
    Matrix4x4 model;
};
```

### Fields

| Field | Description |
| --- | --- |
| `mesh` | Which mesh to draw, as returned by [MeshLibrary.Add](MeshLibrary.md#meshlibraryadd). |
| `model` | Object space to world space, already blended between the last two fixed ticks for this frame. |

---

## FramesInFlight

### Declaration

```cpp
inline constexpr uint32_t FramesInFlight = 2;
```

### Description

Frames that can be in flight at once: the GPU works on frame N while the CPU builds frame N+1.

`Run` keeps one frame arena per frame in flight and resets an arena only when the packet it held is `FramesInFlight` frames old. `Window` passes the same value to `SDL_SetGPUAllowedFramesInFlight`.

# FramePipeline

functions in `BlueJay::Render` / Implemented in: [`Rendering/Frame/FramePipeline.h`](../../../Source/Runtime/Rendering/Frame/FramePipeline.h)

## Description

The two renderer stages that run after [Game.Extract](../Application/Game.md#gameextract): prepare, then record.

Each frame [Run](../Application/Game.md#run) calls `Extract`, then [PrepareFrame](#prepareframe), then [RecordFrame](#recordframe). Neither stage sees the game or its ECS. They read only the [FramePacket](FramePacket.md) and the [MeshLibrary](MeshLibrary.md).

`PrepareFrame` works out the draw order and puts it in the frame arena. `RecordFrame` draws in that order. Keeping them apart means the order can be tested without a window, and later steps can add culling to the prepare stage without changing the record stage.

```cpp
BlueJay::Render::FramePacket packet;
packet.frameIndex = frameIndex;
game.Extract(packet, frameArena, simulation.Alpha());

const auto order = BlueJay::Render::PrepareFrame(packet, frameArena);
BlueJay::Render::RecordFrame(packet, order, meshes, renderer);
```

Additional resources: [FramePacket](FramePacket.md), [Jobs](../Core/Jobs.md), [Renderer](Renderer.md).

## Functions

| Function | Description |
| --- | --- |
| [PrepareFrame](#prepareframe) | Returns the packet's draws sorted front to back. |
| [RecordFrame](#recordframe) | Draws the prepared list in order. |

## Related Types

| Type | Description |
| --- | --- |
| [PreparedDraw](#prepareddraw) | One draw and its sort key. |

---

## PreparedDraw

### Declaration

```cpp
struct PreparedDraw {
    uint32_t drawIndex = 0;
    float viewDepth = 0.0f;
};
```

### Fields

| Field | Description |
| --- | --- |
| `drawIndex` | Index into [FramePacket.draws](FramePacket.md#framepacketdraws). |
| `viewDepth` | Distance of the draw's origin in front of the camera. This is the sort key. |

---

## PrepareFrame

### Declaration

```cpp
std::span<PreparedDraw> PrepareFrame(const FramePacket& packet, Memory::Arena& frameArena);
```

### Parameters

| Parameter | Description |
| --- | --- |
| `packet` | The packet `Extract` filled this frame. |
| `frameArena` | The frame's arena. The returned list is allocated from it. |

### Returns

**std::span\<PreparedDraw\>** One entry per draw in the packet, sorted front to back.

### Description

Returns the packet's draws sorted front to back.

The sort key is the view-space depth of each draw's origin, which is `-z` because the camera looks down -Z. Keys are computed with [ParallelFor](../Core/Jobs.md#parallelfor) in chunks of 64, and each chunk writes only its own entries. Draws at the same depth keep their packet order, so every run sorts the same way.

Drawing front to back lets the depth test reject hidden pixels early. The list lives in the frame arena and is valid until that arena is reset.

---

## RecordFrame

### Declaration

```cpp
void RecordFrame(const FramePacket& packet, std::span<const PreparedDraw> order,
                 const MeshLibrary& meshes, Renderer& renderer);
```

### Parameters

| Parameter | Description |
| --- | --- |
| `packet` | The packet the list was prepared from. |
| `order` | The list [PrepareFrame](#prepareframe) returned. |
| `meshes` | The library the packet's mesh ids point into. |
| `renderer` | The renderer to draw into. |

### Description

Draws the prepared list in order.

Clears the renderer to [ViewData.clearColor](FramePacket.md#viewdata), then calls [Renderer.DrawMesh](Renderer.md#rendererdrawmesh) once per entry with the packet's view, projection and light direction.

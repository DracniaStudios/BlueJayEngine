# MeshLibrary

class in `BlueJay::Render` / Implemented in: [`Rendering/MeshLibrary.h`](../../../Source/Runtime/Rendering/MeshLibrary.h)

## Description

Holds every mesh the game loads, so a frame refers to a mesh by a 4-byte [MeshId](#meshid).

[Run](../Application/Game.md#run) creates one library and passes it to [Game.Load](../Application/Game.md#gameload) before the first frame. The game adds its meshes there and keeps the ids. Each frame it writes those ids into the [DrawItem](FramePacket.md#drawitem)s of the frame packet, and [RecordFrame](FramePipeline.md#recordframe) looks the meshes up again.

Meshes are only added, never removed, so an id stays valid for the whole run.

```cpp
void MyGame::Load(BlueJay::Render::MeshLibrary& meshes) {
    cubeMesh = meshes.Add(LoadMesh("Assets/Models/cube.obj"));
    sphereMesh = meshes.Add(LoadMesh("Assets/Models/sphere.obj"));
}
```

Additional resources: [FramePacket](FramePacket.md), [Mesh](../Core/Mesh.md).

## Public Methods

| Method | Description |
| --- | --- |
| [Add](#meshlibraryadd) | Stores a mesh and returns its id. |
| [Get](#meshlibraryget) | Returns the mesh for an id. |
| [Count](#meshlibrarycount) | Number of meshes stored. |

## Related Types

| Type | Description |
| --- | --- |
| [MeshId](#meshid) | Index of a mesh in the library. |

---

## MeshId

### Declaration

```cpp
using MeshId = uint32_t;
```

### Description

Index of a mesh in the library. It is plain data, so it can sit in a frame packet and be copied freely.

---

## MeshLibrary.Add

### Declaration

```cpp
MeshId Add(Mesh mesh);
```

### Parameters

| Parameter | Description |
| --- | --- |
| `mesh` | The mesh to store. It is moved into the library. |

### Returns

**MeshId** The id of the new mesh. Ids start at 0 and count up in the order meshes are added.

### Description

Stores a mesh and returns its id.

---

## MeshLibrary.Get

### Declaration

```cpp
const Mesh& Get(MeshId id) const;
```

### Parameters

| Parameter | Description |
| --- | --- |
| `id` | An id returned by [Add](#meshlibraryadd). |

### Returns

**const Mesh&** The mesh stored under `id`.

### Description

Returns the mesh for an id. An id that was never returned by `Add` triggers an `assert` in debug builds and is undefined behaviour in release builds.

The reference can move when a later `Add` grows the library, so do not keep it across calls to `Add`.

---

## MeshLibrary.Count

### Declaration

```cpp
size_t Count() const;
```

### Returns

**size_t** Number of meshes stored. Every id below this number is valid.

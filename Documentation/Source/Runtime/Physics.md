# Physics

Source: `Source/Runtime/Physics/` (`Physics.h`, `PhysicsWorld.h`)

## Purpose

Box-based rigid bodies and a pairwise collision solver carried over from Project Veil. The code has not been ported to BlueJay yet: it still depends on raylib types and on headers that only exist in Veil. Unchanged since 2026-11-14.

## Public API

### `namespace Physics3D` (`Physics.h`)

| Type | Description |
| --- | --- |
| `Transform3D : Transform` | `translation`/`scale` with edge helpers (`getCenter`, `getTop`, `getBottomRight`, ...), `getAABB()` and direction vectors (`forward`, `right`, `up`, ...). `Transform` is not defined in this repo; it is expected from Veil's `Collider.h`. |
| `RigidBody3D : Transform3D` | Oriented-box body with gravity (`appliedGravity`, `useGravity`), `drag`, `maxSpeed`, `lastPosition`, and `UpdateForce(dt)` / `Update(dt)` steps. |

### `namespace Physics2D` (`Physics.h`)

| Type | Description |
| --- | --- |
| `Transform2D : Transform` | 2D edge helpers, `getAABB()`, `intersectPoint`, `intersectTransform`. |
| `RigidBody2D : Transform2D` | Simple screen-space body with `teleport` and movement helpers. |

### `namespace Physics3D` (`PhysicsWorld.h`)

| Type | Description |
| --- | --- |
| `PhysicsBody` | `uint64_t id` plus a `RigidBody3D*`. |
| `ContactPhase` | `Enter`, `Exit`. |
| `ContactEvent` | Pair ids `a`, `b` (lower first), `phase`, `isTrigger`, and on `Enter` the `normal`, `closingSpeed` and `faster` id. |
| `PhysicsWorld` | `std::vector<ContactEvent> Solve(std::span<const PhysicsBody>, int iterations = 8)`, `bool IsTouching(a, b) const`, `void Reset()`. |

`Physics.h` also declares the free function `DrawOrientedBoxWires(center, size, rotation, color)`.

## Dependencies

- ThirdParty: raylib (`raylib.h`, `raymath.h`), nlohmann/json.
- Project Veil: `Collider.h` (expected to define `Transform` and `MakeColliderVolume`).
- No dependency on other BlueJay modules; it uses raylib's `Vector3` rather than [Core](Core.md)'s.

## Known gaps

- raylib is not vendored in `Source/ThirdParty`, and `Collider.h` is not in the repo, so these headers cannot compile.
- The root `CMakeLists.txt` globs every `.h`/`.cpp` under `Source/Runtime` into `bluejay_engine`, so these headers are part of the library target even though `Physics` is not in `BLUEJAY_MODULES`.
- There is no `.cpp` for this module: `PhysicsWorld::Solve`, `PhysicsWorld::IsTouching`, `RigidBody3D::Update`, `RigidBody3D::UpdateForce` and `DrawOrientedBoxWires` are declared but not defined anywhere in the repo.
- `Physics.h` includes `<Collider.h>` and `PhysicsWorld.h` includes `<Physics.h>` without the module prefix used elsewhere (`<Core/...>`).
- The vendored Jolt Physics and Box3D libraries are not used yet.

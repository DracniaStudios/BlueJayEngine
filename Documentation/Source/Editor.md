# Editor

Source: `Source/Editor/` (`WorldEditor.h/.cpp`, `EditorGizmo.h/.cpp`, `EditorPicking.h/.cpp`, `EditorCamera.cpp`, `EditorViewport.cpp`, and the panel files `AssetInspector.cpp`, `CameraInspector.cpp`, `LightingInspector.cpp`, `MiniGameInspector.cpp`, `ObjectBrowser.cpp`, `PlacementPanel.cpp`, `PlayerInspector.cpp`, `StalkerInspector.cpp`, `UIInspector.cpp`, `WorldSettings.cpp`)

## Purpose

The in-game world editor carried over from Project Veil: an ImGui hub with inspector panels, mouse picking, a translate/rotate/scale gizmo, point-and-place spawning and an undo stack. It is not part of any CMake target and has not been ported off raylib or Veil's gameplay types. Unchanged since 2026-11-14.

## Public API

### `namespace Editor` (`WorldEditor.h`)

| Type | Description |
| --- | --- |
| `EditorCamera : Camera3D` | Fly camera for the editor viewport: `Update(Camera3D*)`, `SyncFrom(const Camera3D&)`, `FocusOn(target, distance)`. Implemented in `EditorCamera.cpp`. |
| `EditorEdit` | One undo step; `Kind` is `EDIT_TRANSFORM` or `EDIT_SPAWN`. |
| `WorldEditor` | Singleton (`getInstance()`); `update(SceneManagement::Scene&)` runs the editor each frame. Holds panel toggles, the selection by object id, the gizmo, `simulationPaused`, and an undo stack capped at `UNDO_LIMIT` (128). Private helpers drive each panel (`ShowWorldSettings`, `ShowObjectBrowser`, `ShowPlacementPanel`, `ShowPlayerData`, `ShowLightingData`, ...) and selection actions (`Undo`, `DeleteSelection`, `DuplicateSelection`, `FocusOnSelection`, `SnapSelectionToGrid`). |

### Gizmo (`EditorGizmo.h`, global namespace)

| Type / function | Description |
| --- | --- |
| `GizmoMode` | `GIZMO_SELECT`, `GIZMO_TRANSLATE`, `GIZMO_ROTATE`, `GIZMO_SCALE`. |
| `GizmoHandle` | `GIZMO_HANDLE_NONE`, `_X`, `_Y`, `_Z`, `_UNIFORM` (scale only). |
| `GizmoTransform` | `position`, `rotation` (quaternion), `scale`. A value type so the gizmo never holds a scene pointer. |
| `EditorGizmo` | `mode`, `localSpace`; `Update(camera, transform, canStartDrag)`, `Draw(camera, transform)`, `Cancel()`, `IsDragging()`, `IsHovered()`, `DragBegan()`, `DragEnded()`, `DragStartTransform()`. |
| `GizmoAxisColor(axis, highlighted)` | Axis colour helper. |

### Picking (`EditorPicking.h`, global namespace)

| Function / type | Description |
| --- | --- |
| `PickFilter`, `PickResult` | What a scene ray may hit, and what it hit. |
| `GetEditorMouseRay(camera)` | Ray from the mouse through the viewport. |
| `PickSceneObject(scene, ray, filter, ignoreId)` | Nearest scene object along a ray. |
| `RayPlane`, `RayGroundPlane`, `ClosestPointOnAxis`, `RayAxisDistance`, `RayPointDistance` | Ray geometry helpers. |
| `SnapValue`, `SnapVector`, `SanitizeScale`, `SafeRotation` | Snapping and transform repair. |

## Dependencies

- ThirdParty: raylib (`raylib.h`, `raymath.h`, `rlgl.h`), ImGui.
- Parked BlueJay modules: [SceneManagement](Runtime/SceneManagement.md), [SaveSystem](Runtime/SaveSystem.md), [Lighting](Runtime/Lighting.md); unported [Physics](Runtime/Physics.md) (`DrawOrientedBoxWires`).
- Project Veil only: `Player.h`, `helpers.h`, `Collider.h`, `AI/Stalker.h`, `Perception/SoundField.h`, `UIEngine.h`, `AssetManager`.

## Known gaps

- No CMake target builds `Source/Editor`, and many of its includes do not exist in this repo.
- Includes mix styles: `<WorldEditor.h>`, `"WorldEditor.h"` and `<Editor/WorldEditor.h>` all appear.
- Inspector panels (`PlayerInspector`, `StalkerInspector`, `MiniGameInspector`) are Veil gameplay tools, not engine features.
- The editor uses raylib's `Camera3D`, not BlueJay's [Rendering](Runtime/Rendering.md) `Camera`.

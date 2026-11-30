# SceneManagement

Source: `Source/Runtime/SceneManagement/`

**Status: parked (backup only).** The folder holds only `*.backup` files and no compiled code.

## Parked files

- `Scene.h.backup`, `Scene.cpp.backup`
- `SceneManager.h.backup`, `SceneManager.cpp.backup`

## Purpose of the parked code

Project Veil's scene and scene manager (`namespace SceneManagement`).

## Known gaps

- `Scene.h.backup` includes many Veil-only headers (`Player.h`, `gameMap.h`, `AI/Director.h`, `Settings.h`, ...) plus raylib and ImGui.
- [Editor](../Editor.md) still includes `<SceneManager.h>`, so it cannot compile until this module is restored or replaced.

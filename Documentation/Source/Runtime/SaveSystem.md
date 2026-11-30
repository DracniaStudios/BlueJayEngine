# SaveSystem

Source: `Source/Runtime/SaveSystem/`

**Status: parked (backup only).** The folder holds only `*.backup` files and no compiled code.

## Parked files

- `SaveStore.h.backup`, `SaveStore.cpp.backup`
- `SaveSystem.h.backup`, `SaveSystem.cpp.backup`

## Purpose of the parked code

JSON save storage from Project Veil: an abstract `SaveStore` with `FileSaveStore` and `MemorySaveStore`, and a `SaveSystem` that collects `SaveParticipant` callbacks.

## Known gaps

- Depends on nlohmann/json, Veil's `GameObject` and `SceneManagement::Scene`.

# Audio

Source: `Source/Runtime/Audio/`

**Status: parked (backup only).** The folder holds only `*.backup` files and no compiled code.

## Parked files

- `AudioManager.h.backup`, `AudioManager.cpp.backup`

## Purpose of the parked code

An FMOD Studio audio manager from Project Veil (`namespace AudioManager`, `AudioManager`, `AudioDetails`), tied to Veil's `GameObject` and `SceneManagement::Scene`.

## Known gaps

- FMOD is not vendored in `Source/ThirdParty`, and no audio library is listed in `VERSIONS.md`.

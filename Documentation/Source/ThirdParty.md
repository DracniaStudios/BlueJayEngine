# Third-party dependencies

Source: `Source/ThirdParty/VERSIONS.md` (authoritative). This page is a short summary; the libraries themselves are not documented here.

All libraries are vendored source-only and built from `Source/ThirdParty/CMakeLists.txt` into `BlueJay::ThirdParty`, which `bluejay_engine` links privately.

| Folder | Pinned | Role | Used by engine code today |
| --- | --- | --- | --- |
| `acl` | v2.1.0 | Animation compression | No |
| `box3d` | v0.1.0 | 3D physics (alpha) | No |
| `crashpad` | `f3769d9` | Crash reporter, source only (GN build) | No |
| `efsw` | 1.7.3 | File watching | No |
| `entt` | v4.0.0 | ECS | No |
| `fastgltf` | v1.0.1 | glTF import | No |
| `flecs` | v4.2.0 | ECS | No |
| `freetype` | VER-2-15-0 | Font rasterisation | No |
| `gamenetworkingsockets` | v1.6.1 | Networking (needs Protobuf, not vendored) | No |
| `harfbuzz` | 15.2.0 | Text shaping | No |
| `imgui` | v1.93.0 | Debug/editor UI | Editor only (not built) |
| `joltphysics` | v5.7.0 | 3D physics | No |
| `ktx` | v4.4.2 | KTX2 textures | No |
| `meshoptimizer` | v1.3 | Mesh cooking | No |
| `mimalloc` | v3.7.0 | Allocator | No |
| `ozz-animation` | 0.17.0 | Skeletal animation | No |
| `quill` | v13.1.0 | Logging | No |
| `recastnavigation` | v1.6.0 | Navmesh | No |
| `sdl` | release-3.4.20 | Platform layer (SDL3) | Yes: Application, InputSystem, Rendering |
| `sentry-native` | 0.17.6 | Crash reporting | No |
| `tracy` | v0.15.0 | Profiler client | Yes: Application, Rendering. Enabled with `BLUEJAY_ENABLE_PROFILING` (sets `TRACY_ENABLE`) |

## Not in `VERSIONS.md`

- `json-3.12.0/` (nlohmann/json) is present in `Source/ThirdParty/` but has no row in `VERSIONS.md` and is not referenced by `Source/ThirdParty/CMakeLists.txt`. The unported Physics headers and parked SaveSystem include `<nlohmann/json.hpp>`.
- raylib is included by Physics and Editor but is not vendored.

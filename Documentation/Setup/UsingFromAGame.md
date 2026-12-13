# Using BlueJay from a game

A game repo (Project Veil) gets the engine through `cmake/ImportBlueJay.cmake` and links exactly one target, `BlueJay::Engine`. The same game build works with a local checkout, a pinned Git tag or an installed package.

## Set it up

1. Copy `cmake/ImportBlueJay.cmake` to `<game>/cmake/`.
2. In the game's root `CMakeLists.txt`, after `project()`: `include(cmake/ImportBlueJay.cmake)` and `target_link_libraries(<game-exe> PRIVATE BlueJay::Engine)`.
3. Pick the source with `-DBLUEJAY_SOURCE=LOCAL|GIT|PACKAGE` (default `LOCAL`, a sibling `../BlueJayEngine` folder).

## Files and why

| File | What it does | Why |
| --- | --- | --- |
| `cmake/ImportBlueJay.cmake` | `LOCAL` adds a checkout as a subdirectory (`BLUEJAY_LOCAL_DIR` to override); `GIT` uses FetchContent at `BLUEJAY_GIT_TAG`; `PACKAGE` calls `find_package(BlueJay CONFIG)`. | Local development, CI or Docker, and prebuilt installs all need a different source, but the game's code should not change. |
| `cmake/BlueJayConfig.cmake.in` | Template for the installed `BlueJayConfig.cmake`. | Makes `find_package(BlueJay)` work for `PACKAGE` mode. |
| root `CMakeLists.txt` | Turns install rules on only when BlueJay is top level (`PROJECT_IS_TOP_LEVEL`). | A game that imports the engine does not install BlueJay's files with its own. |

`BLUEJAY_BUILD_TESTS` and `BLUEJAY_BUILD_EXAMPLES` now default to ON, so a game should set both OFF before the `include`. Otherwise the game's build also builds BlueJay's tests and `simple_renderer`.

Installed packages do not carry the vendored libraries yet; they are linked through `BUILD_INTERFACE` only. `LOCAL` and `GIT` modes are the ones that work end to end today.

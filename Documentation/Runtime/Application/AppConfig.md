# AppConfig

struct in global namespace / Implemented in: [`Application/Application.h`](../../../Source/Runtime/Application/Application.h)

## Description

Settings for the application that [Run](Game.md#run) creates.

Fill in an `AppConfig` and pass it to `Run` along with your [Game](Game.md). Every field has a default, so a default-constructed `AppConfig` is enough to get a window on screen.

```cpp
#include <Application/Application.h>
#include <InputSystem/InputSystem.h>

int main() {
    namespace Inp = InputSystem;

    AppConfig config;
    config.title = "My Game";
    config.bindingsFile = "controls.cfg";
    config.rebindable = { Inp::ACTION_MOVE_FORWARD,     // F1
                          Inp::ACTION_MOVE_BACKWARD,    // F2
                          Inp::ACTION_MOVE_JUMP };      // F3
    config.captureMouse = true;

    MyGame game;
    return Run(config, game);
}
```

Additional resources: [Game](Game.md), [BindingHotkeys](../InputSystem/BindingHotkeys.md), [InputSystem](../InputSystem/InputSystem.md).

## Properties

| Property | Description |
| --- | --- |
| [title](#appconfigtitle) | Text in the window's title bar. |
| [bindingsFile](#appconfigbindingsfile) | File the input bindings are loaded from and saved to. |
| [rebindable](#appconfigrebindable) | Actions that F1, F2, F3 and so on start rebinding, in order. |
| [captureMouse](#appconfigcapturemouse) | Whether the window captures the mouse in relative mode. |
| [statsFile](#appconfigstatsfile) | CSV file a summary row of frame times is appended to. |
| [hitchFile](#appconfighitchfile) | CSV file each hitch of the run is written to. |
| [runName](#appconfigrunname) | Label written with every row, to tell runs apart. |
| [benchmarkSeconds](#appconfigbenchmarkseconds) | Length of a timed run after warmup. 0 runs until quit. |
| [warmupSeconds](#appconfigwarmupseconds) | Seconds at startup that are not measured. |
| [fixedUpdateRate](#appconfigfixedupdaterate) | Fixed simulation ticks per second. |
| [frameRateLimit](#appconfigframeratelimit) | Frames per second cap. 0 is no cap. |
| [uncapped](#appconfiguncapped) | Benchmark mode with no frame cap and no VSync. |
| [headless](#appconfigheadless) | Runs the server loop: no window, GPU or local input. |
| [maxFixedTicks](#appconfigmaxfixedticks) | Quits after this many fixed ticks and prints the simulation hash. |
| [frameArenaBytes](#appconfigframearenabytes) | Size of each frame arena. |

---

## AppConfig.title

### Declaration

```cpp
std::string title = "BlueJay";
```

### Description

Text in the window's title bar.

While a rebind started by [BindingHotkeys](../InputSystem/BindingHotkeys.md) is waiting for a key, the title shows a prompt instead, and switches back to this text when the rebind finishes.

---

## AppConfig.bindingsFile

### Declaration

```cpp
std::string bindingsFile = "bindings.cfg";
```

### Description

File the input bindings are loaded from and saved to.

[Run](Game.md#run) calls [InputSystem.LoadBindings](../InputSystem/InputSystem.md#inputsystemloadbindings) with this path at startup. A missing file is not an error: the default bindings stay in place. After every rebind, [BindingHotkeys](../InputSystem/BindingHotkeys.md) saves all bindings back to this path. A relative path is resolved against the working directory.

---

## AppConfig.rebindable

### Declaration

```cpp
std::vector<int> rebindable;
```

### Description

Actions that F1, F2, F3 and so on start rebinding, in order.

Each entry is an [ActionType](../InputSystem/InputAction.md#actiontype) value. Pressing F1 starts a rebind for the first entry, F2 for the second, and so on. The next key the player presses becomes that action's key, and Esc cancels. Leave the list empty to turn rebinding hotkeys off.

Keep the list to 12 entries at most. See [BindingHotkeys](../InputSystem/BindingHotkeys.md) for why.

---

## AppConfig.captureMouse

### Declaration

```cpp
bool captureMouse = true;
```

### Description

Whether the window captures the mouse in relative mode.

When `true`, the cursor is hidden and confined to the window, and [InputSystem.GetMouseDelta](../InputSystem/InputSystem.md#inputsystemgetmousedelta) reports unbounded motion, which suits a mouse-look camera. Set it to `false` for games that need a visible cursor.

---

## AppConfig.statsFile

### Declaration

```cpp
std::string statsFile = "frametimes_v2.csv";
```

### Description

CSV file a summary row of frame times is appended to.

When the windowed loop ends, [Run](Game.md#run) appends one row for the measured part of the run, with the build configuration, git commit, GPU driver and resolution. Rows from earlier runs are kept, so one file can compare many runs. A relative path is resolved against the working directory.

---

## AppConfig.hitchFile

### Declaration

```cpp
std::string hitchFile = "hitches.csv";
```

### Description

CSV file each hitch of the run is written to.

A hitch is a measured frame that takes more than twice the 60 fps budget (over 33.3 ms, `FrameStats::HitchMs`). Each one is also logged and sent to Tracy as a red message while the game runs.

---

## AppConfig.runName

### Declaration

```cpp
std::string runName = "manual";
```

### Description

Label written with every row of [statsFile](#appconfigstatsfile) and [hitchFile](#appconfighitchfile), to tell runs apart. Benchmark scripts set it to the scene or test name.

---

## AppConfig.benchmarkSeconds

### Declaration

```cpp
float benchmarkSeconds = 0.0f;
```

### Description

Length of a timed run after warmup.

When it is above 0, the windowed loop quits on its own once [warmupSeconds](#appconfigwarmupseconds) plus this many seconds have passed. At 0 the game runs until it quits. The CSV row is written either way.

---

## AppConfig.warmupSeconds

### Declaration

```cpp
float warmupSeconds = 1.0f;
```

### Description

Seconds at startup that are not measured.

Frames before this point are not recorded in the frame stats, so loading and first-use costs do not count against the run. Measuring starts on the first frame after it.

---

## AppConfig.fixedUpdateRate

### Declaration

```cpp
int fixedUpdateRate = 60;
```

### Description

Fixed simulation ticks per second, independent of the frame rate.

[Game.FixedUpdate](Game.md#gamefixedupdate) runs this many times per second on average: zero or more times per frame, as the elapsed time pays for them. The headless loop also wakes once per tick at this rate.

---

## AppConfig.frameRateLimit

### Declaration

```cpp
float frameRateLimit = 60.0f;
```

### Description

Frames per second cap for the windowed loop. 0 is no cap.

A [FrameLimiter](FrameLimiter.md) waits at the top of each frame to hold this rate. It is ignored when [uncapped](#appconfiguncapped) is set.

---

## AppConfig.uncapped

### Declaration

```cpp
bool uncapped = false;
```

### Description

Benchmark mode with no frame cap and no VSync, to measure the raw cost of a frame.

When `true`, the frame limiter is off and the window switches to a present mode that does not wait for the display. The chosen present mode is logged at startup. Frame times from such a run show cost, not pacing.

---

## AppConfig.headless

### Declaration

```cpp
bool headless = false;
```

### Description

Runs the server loop: no window, GPU or local input, only fixed ticks.

[Run](Game.md#run) calls [Game.Load](Game.md#gameload), then ticks [ApplyCommand](Game.md#gameapplycommand) and [FixedUpdate](Game.md#gamefixedupdate) at [fixedUpdateRate](#appconfigfixedupdaterate). `Update` and `Extract` never run. A build with `BLUEJAY_HEADLESS` defined (the server build) always runs this loop, whatever this field says.

---

## AppConfig.maxFixedTicks

### Declaration

```cpp
uint32_t maxFixedTicks = 0;
```

### Description

Quits after this many fixed ticks and prints the simulation hash. 0 means no limit.

On quit, [Run](Game.md#run) prints one line such as `SimulationHash: c74773e7c195ebe5 after 120 ticks (headless)`. Headless and windowed runs share the same tick code, so the same number of ticks must give the same hash. The tests `headless_runs` and `headless_matches_windowed` check this.

---

## AppConfig.frameArenaBytes

### Declaration

```cpp
size_t frameArenaBytes = 1u << 20;
```

### Description

Size of each frame arena, in bytes. Defaults to 1 MiB.

`Run` creates one [Arena](../Core/Arena.md) per [frame in flight](../Rendering/FramePacket.md#framesinflight) and passes the frame's arena to [Game.Extract](Game.md#gameextract). Raise it if a frame's packet and prepared list do not fit, which shows up as `std::bad_alloc`.

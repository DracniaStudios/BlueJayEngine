# FrameLimiter

class in global namespace / Implemented in: [`Application/FrameLimiter.h`](../../../Source/Runtime/Application/FrameLimiter.h)

## Description

Caps the frame rate by waiting at the top of each frame.

Call [Wait](#framelimiterwait) once at the start of every frame, before input is read. It returns at a steady period, so frames start on an even beat and input is as fresh as possible when the frame begins. The wait uses `SDL_DelayPrecise`, which sleeps for most of the time and spins for the last stretch.

[Run](Game.md#run) uses one limiter at [AppConfig.frameRateLimit](AppConfig.md#appconfigframeratelimit), or none when [uncapped](AppConfig.md#appconfiguncapped) is set. The headless loop uses another at [fixedUpdateRate](AppConfig.md#appconfigfixedupdaterate) to wake once per fixed tick.

```cpp
#include <Application/FrameLimiter.h>

FrameLimiter limiter(60.0f);
while (running) {
    limiter.Wait();
    PollInput();
    UpdateAndDraw();
}
```

Additional resources: [AppConfig](AppConfig.md), [Game](Game.md).

## Constructors

| Constructor | Description |
| --- | --- |
| [FrameLimiter](#framelimiterframelimiter) | Creates a limiter at the given rate. |

## Public Methods

| Method | Description |
| --- | --- |
| [SetRate](#framelimitersetrate) | Changes the rate and restarts the beat. |
| [Wait](#framelimiterwait) | Waits until the next frame is due. |

---

## FrameLimiter.FrameLimiter

### Declaration

```cpp
explicit FrameLimiter(float framesPerSecond = 60.0f);
```

### Parameters

| Parameter | Description |
| --- | --- |
| `framesPerSecond` | Frames per second to hold. 0 or less turns the limiter off. |

### Description

Creates a limiter at the given rate. Same as calling [SetRate](#framelimitersetrate).

---

## FrameLimiter.SetRate

### Declaration

```cpp
void SetRate(float framesPerSecond);
```

### Parameters

| Parameter | Description |
| --- | --- |
| `framesPerSecond` | Frames per second to hold. 0 or less turns the limiter off. |

### Description

Changes the rate and restarts the beat. The period is kept in whole nanoseconds. The next [Wait](#framelimiterwait) returns at once and starts a new beat from that moment.

---

## FrameLimiter.Wait

### Declaration

```cpp
void Wait();
```

### Description

Waits until the next frame is due.

Frame start times are kept on a fixed grid, one period apart, so a short wait after a slow frame makes up the time and the average rate holds. If a frame ends more than one full period late, the limiter does not try to catch up with a burst of frames: it returns at once and starts a new grid from now. The first call after construction or `SetRate` also starts a new grid.

Does nothing when the limiter is off. Shows up as the "Frame Limiter" zone in Tracy.

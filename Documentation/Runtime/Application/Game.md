# Game

abstract class in global namespace / Implemented in: [`Application/Application.h`](../../../Source/Runtime/Application/Application.h)

## Description

Base class for a game that the engine's main loop drives.

Derive from `Game`, implement [Update](#gameupdate), [FixedUpdate](#gamefixedupdate) and [Extract](#gameextract), and pass an instance to [Run](#run). `Run` owns the window, the input system, the [Renderer](../Rendering/Renderer.md) and the loop. Your game decides what happens each frame and fills a frame packet describing what to draw; it never touches the renderer.

Before the first frame, `Run` calls your [Load](#gameload). Then each frame it does the following, in this order:

1. Waits for the frame limiter (`AppConfig::frameRateLimit`, off when `uncapped`).
2. Handles window and input events. A quit request ends the loop, and every event goes to [BindingHotkeys](../InputSystem/BindingHotkeys.md), which forwards it to the [InputSystem](../InputSystem/InputSystem.md).
3. Measures the frame time with a [Clock](../Core/Clock.md).
4. Calls [InputSystem.Update](../InputSystem/InputSystem.md#inputsystemupdate), then your `Update(dt)`. Returning `false` ends the loop after this frame.
5. Runs the fixed ticks the frame time pays for: [ApplyCommand](#gameapplycommand) then [FixedUpdate](#gamefixedupdate), 0..n times.
6. Calls your [Extract](#gameextract) to fill this frame's packet.
7. Sorts the packet's draws front to back and draws them into the renderer.
8. Shows the renderer's pixels in the window.

A headless run (`AppConfig::headless`, or a `BLUEJAY_HEADLESS` build) opens no window and only does step 5, once per tick.

```cpp
#include <Application/Application.h>
#include <InputSystem/InputSystem.h>
#include <Rendering/Camera/Camera.h>
#include <Rendering/Window.h>

class MyGame : public Game {
public:
    void Load(BlueJay::Render::MeshLibrary& meshes) override {
        cube_ = meshes.Add(MakeCube());
    }

    bool Update(float dt) override {
        auto& input = InputSystem::InputSystem::getInstance();
        return !input.IsActionPressed(InputSystem::ACTION_UI_PAUSE);   // Esc quits
    }

    void FixedUpdate(float fixedDt) override {
        prevAngle_ = angle_;
        angle_ += fixedDt;
    }

    void Extract(BlueJay::Render::FramePacket& packet, BlueJay::Memory::Arena& frameArena,
                 float fixedAlpha) override {
        packet.view.view = camera_.View();
        packet.view.projection = proj_;
        packet.view.lightDirection = camera_.ToViewSpace(Normalize({ 0.4f, 0.8f, 0.6f }));
        packet.view.clearColor = 0xFF101418;

        const float angle = prevAngle_ + (angle_ - prevAngle_) * fixedAlpha;
        packet.draws = BlueJay::Memory::AllocateArray<BlueJay::Render::DrawItem>(frameArena, 1);
        packet.draws[0] = { cube_, RotationY(angle) };
    }

private:
    const Matrix4x4 proj_ = Perspective(1.05f, float(SCREEN_WIDTH) / SCREEN_HEIGHT, 0.1f, 100.0f);
    Camera camera_;
    BlueJay::Render::MeshId cube_ = 0;
    float angle_ = 0.0f;
    float prevAngle_ = 0.0f;
};

int main() {
    MyGame game;
    return Run(AppConfig{}, game);
}
```

Additional resources: [AppConfig](AppConfig.md), [Renderer](../Rendering/Renderer.md), [InputSystem](../InputSystem/InputSystem.md), [FramePacket](../Rendering/FramePacket.md), [FramePipeline](../Rendering/FramePipeline.md), [FrameLimiter](FrameLimiter.md).

## Public Methods

| Method | Description |
| --- | --- |
| [Load](#gameload) | Adds meshes before the first frame. Optional. |
| [Update](#gameupdate) | Advances the game by one frame. Return `false` to quit. |
| [ApplyCommand](#gameapplycommand) | Applies the input commands for one fixed tick. Optional. |
| [FixedUpdate](#gamefixedupdate) | Advances the simulation by one fixed step. |
| [Extract](#gameextract) | Fills the frame packet the renderer draws. |
| [EnableFlyThrough](#gameenableflythrough) | Switches to a scripted camera for benchmark runs. Optional. |
| [SimulationHash](#gamesimulationhash) | Hashes the simulated state for determinism checks. Optional. |

## Related Functions

| Function | Description |
| --- | --- |
| [Run](#run) | Creates the window and runs the main loop until the game quits. |

---

## Game.Load

### Declaration

```cpp
virtual void Load(BlueJay::Render::MeshLibrary& meshes);
```

### Description

Called once before the first frame, in windowed and headless runs alike. Add your meshes to `meshes` and keep the `MeshId` each `Add` returns; draw items refer to meshes by that id. The default does nothing.

---

## Game.Update

### Declaration

```cpp
virtual bool Update(float deltaTime) = 0;
```

### Parameters

| Parameter | Description |
| --- | --- |
| `deltaTime` | Seconds since the previous frame. |

### Returns

**bool** `true` to keep running, `false` to quit.

### Description

Advances the game by one frame.

Called once per frame, after input has been updated, so [InputSystem.IsActionPressed](../InputSystem/InputSystem.md#inputsystemisactionpressed) and the other input queries already describe this frame. Use it for input and camera work, scaled by `deltaTime`. Headless runs never call it.

When it returns `false`, `Run` still runs this frame's fixed ticks and [Extract](#gameextract), then exits.

---

## Game.ApplyCommand

### Declaration

```cpp
virtual void ApplyCommand(uint32_t tick);
```

### Description

Called before every [FixedUpdate](#gamefixedupdate) with the number of the tick about to run. Apply the input commands stamped for that tick here, so that a headless server and a client simulate the same ticks. The default does nothing.

---

## Game.FixedUpdate

### Declaration

```cpp
virtual void FixedUpdate(float fixedDeltaTime) = 0;
```

### Description

Advances the simulation by one step of `1 / AppConfig::fixedUpdateRate` seconds. It runs 0..n times per frame, so don't read "pressed this frame" input here. Keep the previous step's state as well as the current one, so [Extract](#gameextract) can blend between them.

---

## Game.Extract

### Declaration

```cpp
virtual void Extract(BlueJay::Render::FramePacket& packet, BlueJay::Memory::Arena& frameArena,
                     float fixedAlpha) = 0;
```

### Parameters

| Parameter | Description |
| --- | --- |
| `packet` | The frame packet to fill: the view (camera, projection, light, clear colour) and the draw list. |
| `frameArena` | This frame's arena. Allocate the packet's arrays from it with `BlueJay::Memory::AllocateArray`. |
| `fixedAlpha` | 0..1: how far this frame is between the last two fixed ticks. |

### Description

The only place that reads game state for drawing. The packet is all the renderer sees, so every draw item carries a `MeshId` from [Load](#gameload) and a model matrix that is already interpolated for this frame: blend the previous and current simulated state by `fixedAlpha`.

Arrays allocated from `frameArena` stay valid for `FramesInFlight` frames; don't keep pointers into them any longer. Headless runs never call it.

---

## Game.EnableFlyThrough

### Declaration

```cpp
virtual void EnableFlyThrough();
```

### Description

Switches the game to a scripted camera so benchmark runs are repeatable. `Run` never calls it; call it yourself when setting up a benchmark. The default does nothing.

---

## Game.SimulationHash

### Declaration

```cpp
virtual uint64_t SimulationHash() const;
```

### Description

Returns a hash of the simulated state, the state that [FixedUpdate](#gamefixedupdate) advances. When `AppConfig::maxFixedTicks` is set, `Run` prints it after the last tick in the same format for headless and windowed runs, so two runs can be compared line for line. The default returns 0.

---

## Run

### Declaration

```cpp
int Run(const AppConfig& config, Game& game);
```

### Parameters

| Parameter | Description |
| --- | --- |
| `config` | Window, input, frame pacing, benchmark and headless settings. See [AppConfig](AppConfig.md). |
| `game` | The game to drive. |

### Returns

**int** The process exit code: `0` after a normal quit, `1` if the window, renderer or framebuffer texture could not be created, `2` if shaders were compiled or buffers reallocated after warmup.

### Description

Creates the window and runs the main loop until the game quits.

`Run` sets up the following before the first frame:

* A [Window](../Rendering/Window.md) titled `config.title`, with mouse capture set from `config.captureMouse`.
* The [InputSystem](../InputSystem/InputSystem.md), with bindings loaded from `config.bindingsFile`.
* [BindingHotkeys](../InputSystem/BindingHotkeys.md) for the actions in `config.rebindable`.
* The mesh library, filled by [Load](#gameload).
* A [Renderer](../Rendering/Renderer.md) of `SCREEN_WIDTH` x `SCREEN_HEIGHT` (640 x 320) pixels.
* One frame arena of `config.frameArenaBytes` per frame in flight.

The loop ends when the window is closed, [Update](#gameupdate) returns `false`, a benchmark run's time is up, or `config.maxFixedTicks` ticks have run. `Run` then writes the stats CSV, shuts the input system down and destroys the window, which shuts SDL down. Return its result from `main`.

With `config.headless` set, `Run` instead calls [Load](#gameload) and then runs fixed ticks at `config.fixedUpdateRate` until `config.maxFixedTicks` is reached.

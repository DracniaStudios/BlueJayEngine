# Input

`InputSystem` maps keyboard scancodes and SDL gamepad buttons to named actions, so game code asks "is Move Forward down" instead of "is W down". Bindings are saved as plain text and can be changed at runtime.

## Set it up

`Run()` already does this: `InputSystem::getInstance().Init()`, `LoadBindings(config.bindingsFile)`, every event through `BindingHotkeys::ProcessEvent`, and `Update()` once per frame before `Game::Update`. In game code, call `IsActionDown`, `IsActionPressed` or `IsActionReleased` with an `ActionType`. List actions in `AppConfig::rebindable` to rebind them with F1, F2 and so on.

## Files and functions

| File | Function or type | What it does | Why |
| --- | --- | --- | --- |
| `Source/Runtime/InputSystem/InputSystem.h/.cpp` | `ActionType`, `InputAction` | The action list and each action's key and gamepad button. | Game code depends on actions, so rebinding needs no code change. |
| same | `getInstance()` | Singleton. | One input state for the whole process; it outlives SDL, so `Run()` calls `Shutdown()` first. |
| same | `ProcessEvent`, `Update` | Events fill pending lists; `Update` publishes them for the frame. | "Pressed this frame" stays stable for the whole frame. |
| same | `IsActionDown/Pressed/Released`, `GetStick`, `GetMouseDelta` | Queries. Sticks have a radial deadzone. | Covers keyboard, mouse and gamepad through one interface. |
| same | `BeginRebind`, `SaveBindings`, `LoadBindings`, `SetDefaultActions` | Next key or button becomes the binding; text file `Name = Key | button`. | Players and testers can rebind without a menu; a missing file falls back to defaults. |
| `Source/Runtime/InputSystem/BindingHotkeys.h/.cpp` | `BindingHotkeys::ProcessEvent` | F1..Fn start rebinding the listed actions, shows the prompt in the window title, saves on pick or Esc. Forwards events to `InputSystem`. | Rebinding works before any UI exists. |

Keys are SDL scancodes, so bindings follow physical key positions on any keyboard layout. Gamepads go through SDL's mapping, so every controller has the same standard layout; triggers are exposed as `GAMEPAD_TRIGGER_LEFT/RIGHT` pseudo-buttons.

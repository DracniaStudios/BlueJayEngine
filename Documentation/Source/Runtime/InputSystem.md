# InputSystem

Source: `Source/Runtime/InputSystem/` (`InputSystem.h`, `InputSystem.cpp`, `BindingHotkeys.h`, `BindingHotkeys.cpp`)

## Purpose

Action-based keyboard, mouse and gamepad input on top of SDL3. Game code queries named actions; each action has one key (SDL scancode) and one gamepad button. SDL types are only forward-declared in the headers, and every SDL call lives in the `.cpp` files.

## Public API

Everything is in namespace `InputSystem`.

### Constants and types

| Name | Description |
| --- | --- |
| `KEY_NULL` (0), `kMaxKeys` (512) | No key bound; size of the key range. |
| `GAMEPAD_BUTTON_NONE` (-1), `kMaxButtons` (128) | No button bound; size of the button range. |
| `GAMEPAD_TRIGGER_LEFT` (100), `GAMEPAD_TRIGGER_RIGHT` (101) | Analog triggers as pseudo-buttons (pressed above 0.5). |
| `enum ActionType` | `NO_ACTION`, move actions (`ACTION_MOVE_FORWARD`..`ACTION_MOVE_JUMP`), artifact, item, editor (`ACTION_EDITOR_UP/DOWN`), UI (`ACTION_UI_BACK`, `ACTION_UI_PAUSE`), `MAX_ACTION`. |
| `struct InputAction` | `name`, `isEnabled`, `id`, `key`, `button`. |

### `class InputSystem` (singleton)

| Member | Description |
| --- | --- |
| `static InputSystem& getInstance()` | The single instance. Not copyable or movable. |
| `Init()`, `Shutdown()` | Call after `SDL_Init` and before `SDL_Quit`; they start and stop the SDL gamepad subsystem. Default bindings are set in the constructor. |
| `ProcessEvent(const SDL_Event&)`, `Update()` | Feed every event, then publish them once per frame. Handles gamepad hotplug (first pad wins). |
| `IsActionDown`, `IsActionPressed`, `IsActionReleased` | Query an action by id. |
| `GetAction`, `SetAction`, `CreateAction`, `SetDefaultActions`, `ResetToDefaults` | Read and edit the action table (`inputActions`, indexed by `ActionType`). |
| `GetPressedKeys`, `GetHeldKeys`, `GetLastPressedKey`, `GetLastPressedButton` | Raw key and button state for this frame. |
| `GetStick(bool rightStick, float& x, float& y)` | Stick with a 0.15 radial deadzone; y is up-positive. |
| `GetMouseDelta(float& dx, float& dy)`, `HasGamepad()` | Mouse motion this frame; gamepad presence. |
| `BeginRebind`, `CancelRebind`, `IsRebinding`, `GetRebindAction` | The next key or button pressed becomes the action's binding; Esc cancels. |
| `SaveBindings(path)`, `LoadBindings(path)` | Plain text, one line per action: `Move Forward = W \| dpup`. |
| `static KeyName(int)`, `static ButtonName(int)` | Display names. |

### `class BindingHotkeys`

`BindingHotkeys(std::vector<int> actions, std::string bindingsFile)` maps F1, F2, ... to the listed actions. `ProcessEvent(const SDL_Event&, Window&)` replaces `InputSystem::ProcessEvent` (it forwards the event), shows the rebind prompt in the window title, and saves the bindings file when the rebind ends.

## Default bindings

Defined in `InputSystem::SetDefaultActions()`. Space is bound to both Jump and Editor_Up on purpose. Gamepad Back is bound to both `ACTION_USE_ARTIFACT` and `ACTION_UI_BACK`.

## Dependencies

- [Rendering](Rendering.md): `Window` (for `BindingHotkeys` only).
- ThirdParty: SDL3.

## Known gaps

- `ActionType` still names Project Veil actions (artifact, flashlight, items); there is no way for a game to register its own action ids beyond `MAX_ACTION`.
- `BindingHotkeys` computes the action index as `scancode - SDL_SCANCODE_F1`, which is only contiguous for F1-F12. More than 12 rebindable actions would map to PrintScreen, ScrollLock and so on.
- Only one gamepad is supported, and there is no input context or action-set layer.

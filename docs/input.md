# Using the engine input system in the client

The input module lives in `engine/modules/input` and is built only when
`ENGINE_BUILD_GRAPHICS` is `ON` (it needs Raylib; the game sets it from
`RTYPE_BUILD_CLIENT`).

## 1. Overview

| Piece | Role |
| --- | --- |
| `Keyboard` | Enum of every keyboard key, independent of the graphics library. |
| `PadButton` | Enum of the gamepad buttons, named by position (`South` is A on Xbox, Cross on PlayStation); the left stick reads as four buttons. |
| `keyName` / `keyFromName` | Name of a key (`"SPACE"`, `"NUMPAD 1"`...) to show or store it, and back. |
| `ActionId` | Identifier of an action of the game. The engine knows no action: the game declares its own as an enum (`enum class Action : ActionId`), usable directly with every method of `InputSystem`. |
| `IInput` | Abstract device: `isKeyDown`, `isKeyPressed`, `isKeyReleased`, and for the gamepad `isGamepadConnected`, `isButtonDown`, `isButtonPressed`, `isButtonReleased`. |
| `RaylibInput` | Raylib implementation of `IInput` (keys Raylib does not know always read as "not pressed"; the first gamepad plugged in, even during the game). |
| `InputSystem` | ECS system binding keys and gamepad buttons to actions and computing their state every tick. |

## 2. Usage

```cpp
#include "InputSystem.hpp"
#include "RaylibInput.hpp"

enum class Action : ActionId { Jump, Fire };   // the actions of the game

RaylibInput input;
InputSystem &actions = engine.scheduler().add<InputSystem>(Phase::Input, input);
actions.bind(Action::Jump, Keyboard::Space);
actions.bind(Action::Jump, PadButton::South);
```

A new `InputSystem` binds nothing. R-Type declares its actions and binds its
default keys in `games/rtype/client/src/Controls/Controls.cpp`: arrows or WASD
to move, space to shoot, Enter to select, Escape to go back, F11 for
fullscreen, V to talk on the voice chat; on a gamepad the d-pad or the left stick to move, South / West /
right trigger to shoot, South to select, East or Start to go back. Change
bindings with `bind(action, key)`, `bind(action, button)` and
`unbind(action)` (removes both), or replace only the keys of an action with
`setKeys(action, {keys...})`; `keys(action)` gives them. Read the result with
`isActionDown()`, `isActionPressed()` and `isActionReleased()`: an action is
held while any of its keys or buttons is.

To let the player choose a key (a controls screen), wait for
`pressedKey()`: the key that went down this tick, if any.

For screens that read the keyboard themselves (a text field, where W and S
are letters): `isKeyPressed(key)` gives a key whatever its action (repeated
while held), and `typedText()` the characters typed, following the keyboard
layout.

Raylib refreshes the keyboard when the frame ends, so the `RaylibRenderer`
window must be open for the states to change. Its presses and typed
characters only last one frame, and a frame may run no tick: call
`input.poll()` once per frame (the client does it in `Core::run()`), it keeps
them until the next tick.

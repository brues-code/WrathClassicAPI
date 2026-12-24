# Frames

## `Frame:SetPropagateKeyboardInput(propagate)` / `Frame:GetPropagateKeyboardInput()`

A frame with an `OnKeyDown`, `OnKeyUp` or `OnChar` script normally keeps
every key it gets. Movement keys and key bindings stop working while it is
shown. When `propagate` is true, the frame's scripts still run, and then the
key also goes to the frames below it and to the key bindings.

```lua
local watcher = CreateFrame("Frame", nil, UIParent)
watcher:EnableKeyboard(true)
watcher:SetScript("OnKeyDown", function(self, key)
    -- Keep ESCAPE; let every other key through.
    self:SetPropagateKeyboardInput(key ~= "ESCAPE")
    if key == "ESCAPE" then
        CloseMyPanel()
    end
end)
```

The frame reads the setting after its `OnKeyDown` or `OnChar` script runs,
so the script can decide about the key it was given.

`propagate` is required. A value other than `false` and `nil` counts as
true. `GetPropagateKeyboardInput()` returns `true` or `false`.

The frame keeps the key up for a key that it kept, and only for that key.
A protected frame always keeps its keys. An edit box passes on its key
presses but never the text that is typed into it.

In XML, use the frame attribute `propagateKeyboardInput="true"`.

## `Frame:SetClipsChildren(clipsChildren)` / `Frame:DoesClipChildren()`

When `clipsChildren` is true, the frame's own textures and font strings, and
every frame under it, draw only inside the frame's rect. The mouse reaches
them only there. A list or panel can hold content that is larger than the
panel and show only the part inside it.

```lua
local viewport = CreateFrame("Frame", nil, UIParent)
viewport:SetSize(200, 120)
viewport:SetPoint("CENTER")
viewport:SetClipsChildren(true)

local content = CreateFrame("Frame", nil, viewport)
content:SetSize(200, 400)
content:SetPoint("TOPLEFT")
-- Rows below the first 120 pixels are hidden until content moves up.
```

`clipsChildren` is required. A value other than `false` and `nil` counts as
true. `DoesClipChildren()` returns `true` or `false`.

The clipped frames keep their own strata and levels. A frame clipped by more
than one frame draws only where all of their rects meet. The rect is the
frame's hit rect, so `SetHitRectInsets` also changes the clip.

In XML, use the frame attribute `clipChildren="true"`.

## Script bindings: `Frame:GetScript(scriptType [, bindingType])` / `Frame:HookScript(scriptType, handler [, bindingType])`

Each frame script has three bindings, run in this order when the script
fires:

| Constant | Value | Binding |
|---|---|---|
| `LE_SCRIPT_BINDING_TYPE_INTRINSIC_PRECALL` | `0` | The frame type's own handler that runs first. |
| `LE_SCRIPT_BINDING_TYPE_EXTRINSIC` | `1` | The handler that `SetScript` and XML `<Scripts>` set. |
| `LE_SCRIPT_BINDING_TYPE_INTRINSIC_POSTCALL` | `2` | The frame type's own handler that runs last. |

Only frames of an [intrinsic type](XMLTemplates.md#intrinsictrue) (such as
`EventFrame`) have the precall and postcall handlers. Each handler gets the
same arguments, and an error in one does not stop the others.

`SetScript(scriptType, handler)` sets the extrinsic handler and keeps the
other two. `SetScript(scriptType, nil)` clears only the extrinsic handler.

`GetScript(scriptType)` returns the extrinsic handler. With `bindingType`,
it returns that binding's handler, or `nil` when the binding is empty or
`bindingType` names no binding.

`HookScript(scriptType, handler)` adds `handler` after the extrinsic
handler, so it runs before the postcall handler. It returns `true`. With
`bindingType`, it hooks that binding instead: it returns `true` when the
binding has a handler, and `false` (and adds nothing) when the binding is
empty or `bindingType` names no binding.

```lua
local frame = CreateFrame("EventFrame")
frame:SetScript("OnShow", function() print("extrinsic") end)
frame:GetScript("OnShow", LE_SCRIPT_BINDING_TYPE_INTRINSIC_POSTCALL)   -- EventFrame's own OnShow
frame:HookScript("OnShow", function() print("after the postcall") end,
    LE_SCRIPT_BINDING_TYPE_INTRINSIC_POSTCALL)                          -- true
```

## `Frame:SetUsingParentLevel(usingParentLevel)` / `Frame:IsUsingParentLevel()`

A frame is normally one frame level above its parent. When
`usingParentLevel` is true, the frame moves to its parent's frame level and
stays there. Its own child frames move with it, so they are at the parent's
level + 1.

```lua
local overlay = CreateFrame("Frame", nil, button)
overlay:SetAllPoints()
overlay:SetUsingParentLevel(true)
-- overlay:GetFrameLevel() == button:GetFrameLevel()
```

While the setting is on, the frame follows its parent: a change of the
parent's level also changes the frame's level, and so does `SetParent`.
`SetFrameLevel` on the frame keeps the parent's level.
`SetUsingParentLevel(false)` moves the frame to one level above its parent,
also when the setting was already off.

`usingParentLevel` is required (`Usage: self:SetUsingParentLevel(usingParentLevel)`).
A value other than `false` and `nil` counts as true. `IsUsingParentLevel()`
returns `true` or `false`.

In XML, use the frame attribute `useParentLevel="true"`.

## Mouse clicks and mouse motion

A frame takes two kinds of mouse input, and each can be turned on or off on
its own:

- **Clicks:** `OnMouseDown`, `OnMouseUp`, `OnClick` and drags.
- **Motion:** `OnEnter`, `OnLeave`, tooltips on hover, and `GetMouseFocus()`.

Hover goes to the top frame under the cursor whose motion is on. A click goes
to the top frame under the cursor whose clicks are on, even when another
frame holds the hover. A frame that takes neither lets the click through to
the frames below it, or to the world.

| Method | Description |
|---|---|
| `Frame:SetMouseClickEnabled([enabled])` | Turns clicks on or off. Missing counts as `false`. |
| `Frame:SetMouseMotionEnabled([enabled])` | Turns motion on or off. Missing counts as `false`. |
| `Frame:EnableMouseMotion([enable])` | The same as `SetMouseMotionEnabled`. |
| `Frame:IsMouseClickEnabled()` | Returns `true` when the frame takes clicks. |
| `Frame:IsMouseMotionEnabled()` | Returns `true` when the frame takes motion. |
| `Frame:SetPropagateMouseClicks(propagate)` | When `true`, a click on the frame also goes to the next frame under the cursor that takes clicks. `propagate` is required. |
| `Frame:CanPropagateMouseClicks()` | Returns `true` when the frame passes its clicks on. |
| `Frame:SetPassThroughButtons([button, ...])` | Names the mouse buttons the frame lets through. A click with one of them goes to the frame below it, or to the world. With no names, the frame takes every button again. |

`EnableMouse(enable)` turns both halves on or off together. `IsMouseEnabled()`
returns `1` only when both halves are on.

```lua
-- A highlight that shows a tooltip but lets clicks reach the button under it.
overlay:SetMouseMotionEnabled(true)
overlay:SetMouseClickEnabled(false)

-- A list row that handles left clicks and lets right clicks reach the list.
row:SetPassThroughButtons("RightButton")

-- A frame that reacts to a click and lets the frame below handle it too.
watcher:EnableMouse(true)
watcher:SetPropagateMouseClicks(true)
```

Button names are `LeftButton`, `RightButton`, `MiddleButton`, and `Button4`
to `Button31`. A name that is not a button is ignored. An argument that is
not a string raises an error.

When a click propagates, each frame gets `OnMouseDown`, then `OnMouseUp`
when the button is released, in order from the top. Each frame can start its
own drag.

When a frame's clicks are turned off during a press, it gets no `OnMouseUp`
for that press. When its motion is turned off while the cursor is over it,
it gets `OnLeave`.

During combat, addon code cannot change these settings on a protected frame,
as with `EnableMouse`. The attempt raises `ADDON_ACTION_BLOCKED`.

In XML, use these frame attributes:

| Attribute | Effect |
|---|---|
| `enableMouseClicks="true"` | Turns clicks on. |
| `enableMouseMotion="true"` | Turns motion on. |
| `propagateMouseInput="Clicks"` (or `"Both"`) | Passes clicks on. |
| `propagateMouseInputMask="Clicks"` (or `"Both"`) | Stops the frame from passing clicks on, even after `SetPropagateMouseClicks(true)`. |
| `passThroughButtons="LeftButton, RightButton"` | Lets those buttons through. |

## Mouse motion through stacked frames

A frame can pass mouse motion on to the frame under it. Then both frames have
the hover at the same time: both get `OnEnter` and `OnLeave`, and both show
their tooltips and highlights. The frame below can pass motion on again, so
any number of stacked frames can share the hover.

| Function | Description |
|---|---|
| `Frame:SetPropagateMouseMotion(propagate)` | When `true`, the next frame under the cursor that takes motion also gets the hover. `propagate` is required. The hover changes at the next mouse move. |
| `Frame:CanPropagateMouseMotion()` | Returns `true` when the frame passes motion on. |
| `Frame:IsMouseMotionFocus()` | Returns `true` when the frame has the hover. |
| `GetMouseFoci()` | Returns a table of the frames that have the hover, from the top down. The table is empty when no frame has it. |

`GetMouseFocus()` returns the top frame of `GetMouseFoci()`.

When the cursor moves, the frames that lose the hover get `OnLeave` first,
from the top down. Then the frames that get the hover get `OnEnter`, from the
top down. A frame that keeps the hover gets neither. A frame that is hidden,
or whose motion is turned off, gets `OnLeave` at once.

```lua
-- A glow over an action button: it reacts to the hover, and the button
-- still shows its tooltip and takes its clicks.
glow:SetMouseClickEnabled(false)
glow:SetMouseMotionEnabled(true)
glow:SetPropagateMouseMotion(true)
glow:SetScript("OnEnter", function(self) self.texture:Show() end)
glow:SetScript("OnLeave", function(self) self.texture:Hide() end)
```

During combat, addon code cannot call `SetPropagateMouseMotion` on a protected
frame. The attempt raises `ADDON_ACTION_BLOCKED`.

In XML, `propagateMouseInput="Motion"` (or `"Both"`) passes motion on.
`propagateMouseInputMask="Motion"` (or `"Both"`) stops the frame from passing
motion on, even after `SetPropagateMouseMotion(true)`.

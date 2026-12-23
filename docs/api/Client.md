# Client

## `CopyToClipboard(text [, removeMarkup])`

Puts `text` on the system clipboard and returns its length in bytes.
`text` must be a string or a number.

With `removeMarkup` set to `true`, escape codes are removed first, the
same way Ctrl+C in an edit box removes them: colors and link markers go,
and the visible text stays. The returned length is then the length of the
text without the codes.

```lua
CopyToClipboard("Hello")                         -- 5
local link = select(2, GetItemInfo(6948))        -- "|cffffffff|Hitem:6948:...|h[Hearthstone]|h|r"
CopyToClipboard(link, true)                      -- clipboard gets "[Hearthstone]"
```

## `FlashClientIcon([briefly])`

Flashes the game's taskbar button to get the player's attention. Nothing
happens when the game window is already in the foreground, or when the
`EnableBlinkApplicationIcon` cvar is `0` (it is `1` by default).

- `briefly` `false` or omitted: the button flashes until the player
  brings the game to the front.
- `briefly` `true`: the button flashes a few times, then stops.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CHAT_MSG_WHISPER")
f:SetScript("OnEvent", function() FlashClientIcon() end)
```

## `IsKeyDown(keyOrMouseName [, excludeCurrentBindingState])`

Returns `true` when the key or mouse button is held and `false` when it is
not. A name that is neither a key nor a mouse button returns nothing. A first
argument that is not a string raises
`Usage: IsKeyDown(keyOrMouseName [, excludeCurrentBindingState])`.

- Keys: one character (`"A"`, `"1"`, `";"`), `LSHIFT`, `RSHIFT`, `LCTRL`,
  `RCTRL`, `LALT`, `RALT`, `SPACE`, `ESCAPE`, `ENTER`, `BACKSPACE`, `TAB`,
  `LEFT`, `UP`, `RIGHT`, `DOWN`, `INSERT`, `DELETE`, `HOME`, `END`, `PAGEUP`,
  `PAGEDOWN`, `CAPSLOCK`, `NUMLOCK`, `PRINTSCREEN`, `NUMPAD0` to `NUMPAD9`,
  `NUMPADPLUS`, `NUMPADMINUS`, `NUMPADMULTIPLY`, `NUMPADDIVIDE`,
  `NUMPADDECIMAL`, `NUMPADEQUALS` and `F1` to `F19`. Case is ignored, except
  in a single character and in the `F` of a function key. Letters are held as
  capitals, so `IsKeyDown("a")` is always `false`.
- `LMETA`, `RMETA`, `OEMCOMMA`, `OEMPERIOD` and `OEM1` to `OEM8` are always
  `false`. Use the key's character instead, such as `IsKeyDown(",")`.
- There is no `SHIFT`, `CTRL` or `ALT`. Use `IsShiftKeyDown()` and the
  others for either side.
- Mouse buttons: `LeftButton` or `Button1`, `RightButton` or `Button2`,
  `MiddleButton` or `Button3`, and `Button4` to `Button31`. Case is ignored.

While a key binding runs, the modifier keys of that binding read as not held,
as they do for `IsShiftKeyDown()`. Set `excludeCurrentBindingState` to `true`
to read them as they are.

```lua
if IsKeyDown("LALT") then print("left Alt") end
IsKeyDown("SHIFT")   -- nothing: not a key name
```

## `GetCursorDelta()`

Returns `deltaX, deltaY`: how far the cursor moved since the last frame, in
`GetCursorPosition` units. Both are `0` when it did not move. Every handler
in a frame gets the same values.

```lua
frame:SetScript("OnUpdate", function()
    local dx, dy = GetCursorDelta()
    if dx ~= 0 then model:SetFacing(model:GetFacing() + dx * 0.01) end
end)
```

## `GetCursorInfo()` spell IDs

When the cursor holds a spell, `GetCursorInfo` returns two more values
after `"spell", spellIndex, bookType`: the `spellID`, then `baseSpellID`,
which is always `nil` because no spell overrides another. A companion
(`"companion", index, "CRITTER"` or `"MOUNT"`) and every other cursor
type return the same values as before.

```lua
local kind, index, bookType, spellID = GetCursorInfo()
if kind == "spell" then
    print("dragging " .. GetSpellInfo(spellID))
end
```

## Copy and paste keep every character

Ctrl+C, Ctrl+X and Ctrl+V in edit boxes, and `CopyToClipboard`, keep
every character, whatever the language of Windows: Cyrillic, Chinese,
Korean, accented letters and symbols copy and paste as they are, not as
`?`.

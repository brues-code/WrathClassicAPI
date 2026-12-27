# Cooldown

A `Cooldown` frame draws a dark sweep over its frame while a cooldown
runs, a flash when it ends, and, if you turn them on, countdown numbers.
Create one with `CreateFrame("Cooldown")` or a `<Cooldown>` XML element.

```lua
local cd = CreateFrame("Cooldown", nil, button)
cd:SetAllPoints()
cd:SetScript("OnCooldownDone", function(self) print("ready") end)
cd:SetCooldown(GetTime(), 8)
```

Times you pass in are in seconds, on the `GetTime()` clock. Times the
getters return are in milliseconds.

## `Cooldown` frame methods

A `Cooldown` has every `Frame` method. The flag setters read `true`,
`false`, numbers, and the strings XML uses (`"true"`, `"1"`). Called with
no argument, they turn the flag off. `SetPaused` needs its argument.

| Method | Description |
|---|---|
| `SetCooldown(start, duration [, modRate])` | Starts a cooldown of `duration` seconds at `start`, and shows the frame. `modRate` (default `1`) scales the end flash and `GetCooldownDisplayDuration`. The sweep still ends at `start + duration`. A `modRate` that is not more than `0` counts as `1`. Calling it again with the cooldown the shown frame already runs does nothing. |
| `SetCooldownDuration(duration [, modRate])` | Starts a cooldown now. |
| `SetCooldownFromExpirationTime(expirationTime, duration [, modRate])` | Starts a cooldown that ends at `expirationTime`. |
| `Clear()` | Ends the cooldown and hides the frame, without the flash or `OnCooldownDone`. |
| `GetCooldownTimes()` | Returns `start, duration` in milliseconds. While the end flash plays, they are the flash's. After `Clear`, both are `0`. |
| `GetCooldownDuration()` | Returns the duration from `GetCooldownTimes`. |
| `GetCooldownDisplayDuration()` | Returns that duration divided by `modRate`. |
| `Pause()` / `Resume()` / `SetPaused(paused)` / `IsPaused()` | Stops the sweep and the flash where they are. Resuming continues from there. |
| `SetReverse(reverse)` / `GetReverse()` | A reverse sweep covers the part that has passed, so the frame darkens as the cooldown runs. At the end it stays fully covered, with no flash, until you hide it. |
| `SetDrawSwipe(draw)` / `GetDrawSwipe()` | Draws the dark sweep. Default on. |
| `SetDrawEdge(draw)` / `GetDrawEdge()` | Draws a bright line along the sweep's edge. Default off. |
| `SetDrawBling(draw)` / `GetDrawBling()` | Plays the flash when the cooldown ends. Default on. With it off, the frame hides at the end. |
| `SetSwipeColor(r, g, b [, a])` | The sweep's colour. Default black at alpha `0.63`. |
| `SetEdgeColor(r, g, b [, a])` | The edge line's colour. Default white. |
| `SetSwipeTexture(file [, r, g, b [, a]])` | The sweep's texture, stretched over the frame. |
| `SetEdgeTexture(file [, r, g, b [, a]])` | The edge line's texture. It turns with the sweep. |
| `SetBlingTexture(file [, r, g, b [, a]])` | The end flash's texture. Default colour `(0.31, 0.63, 1)`. |
| `SetRotation(radians)` / `GetRotation()` | Where the sweep starts, clockwise from 12 o'clock. Default `0`. |
| `GetCountdownFontString()` | Returns the `FontString` that shows the countdown numbers. |
| `SetHideCountdownNumbers(hide)` / `GetHideCountdownNumbers()` | Hides this frame's countdown numbers. Default on: pass `false` to show them. |
| `SetCountdownAbbrevThreshold(seconds)` / `GetCountdownAbbrevThreshold()` | Between one minute and one hour, time left under this shows as `m:ss`, and above it as whole minutes. Default `120`. |
| `SetCountdownMillisecondsThreshold(seconds)` / `GetCountdownMillisecondsThreshold()` | Time left under this shows tenths, such as `4.3`. Default `0`. |
| `SetMinimumCountdownDuration(milliseconds)` / `GetMinimumCountdownDuration()` | Only a cooldown longer than this shows numbers. It is compared with the whole duration, not the time left. Default `2000`. |
| `SetCountdownFormatter([formatter])` / `GetCountdownFormatter()` | Lets a formatter from [`C_StringUtil.CreateNumericRuleFormatter`](StringUtil.md#c_stringutilcreatenumericruleformatter), [`CreateAbbreviatedNumberFormatter`](StringUtil.md#c_stringutilcreateabbreviatednumberformatter) or [`CreateSecondsFormatter`](StringUtil.md#c_stringutilcreatesecondsformatter) write the numbers from the seconds left. `nil` goes back to the built-in numbers. |

The three texture setters take a file path, or `""` for a solid colour.
Without `r, g, b` the colour stays as it was. A file that does not load
draws nothing.

`OnCooldownDone(self)` runs once when a cooldown ends, as the flash
starts. It does not run after `Clear`, or for a cooldown of zero length.
A frame shown again after its cooldown ended hides itself, except a
reverse one, which stays covered.

## Countdown numbers

A frame's numbers are hidden by default. Turn them on with
`SetHideCountdownNumbers(false)` or `hideCountdownNumbers="false"` in XML.
Then the numbers show while the sweep runs, if the cooldown is longer than
the frame's minimum duration:

```lua
cd:SetHideCountdownNumbers(false)
```

The action bars follow the `countdownForCooldowns` CVar. It is `0` by
default, which hides their numbers:

```lua
SetCVar("countdownForCooldowns", "1")   -- numbers on the action bars
```

`ActionButton_UpdateCooldownNumberHidden(button)` applies the CVar to a
button's cooldown. The stock action buttons call it whenever their cooldown
updates, and again when the CVar changes, however it changes.

The time left is rounded up: `57`, `1:56`, `3m`, `2h`, `2d`, and `4.3`
under the milliseconds threshold. The font string is `Fonts\FRIZQT__.TTF`
at size 16 with an outline, centred on the frame. Change it with the font
string's own methods. On a small frame, make the font smaller:

```lua
local fs = cd:GetCountdownFontString()
fs:SetFont("Fonts\\FRIZQT__.TTF", 9, "OUTLINE")
```

A countdown formatter gets the seconds left without rounding, and writes
the whole text. The frame shares the formatter, so later changes to its
breakpoints show. A format error shows no numbers.
`GetCountdownFormatter()` returns a new object for the same formatter
each time. The object is a `NumericFormatter`, which has only
`FormatNumber`.

```lua
local tenths = C_StringUtil.CreateNumericRuleFormatter()
tenths:AddBreakpoint({ threshold = 0, format = "|cffff8000%.1f|r" })
cd:SetCountdownFormatter(tenths)
```

## `<Cooldown>` XML

Attributes: `reverse`, `drawEdge`, `drawSwipe`, `drawBling`,
`hideCountdownNumbers`, `minimumCountdownDuration` (milliseconds) and
`rotation` (degrees). Child elements: `<SwipeTexture>`, `<EdgeTexture>` and
`<BlingTexture>`, each with a `file` attribute and an optional `<Color>`.

```xml
<Cooldown name="$parentCooldown" drawEdge="true" rotation="90">
    <Anchors><Anchor point="TOPLEFT"/><Anchor point="BOTTOMRIGHT"/></Anchors>
    <SwipeTexture file="Interface\Buttons\WHITE8X8">
        <Color r="0" g="0" b="0" a="0.7"/>
    </SwipeTexture>
    <Scripts>
        <OnCooldownDone>print("ready")</OnCooldownDone>
    </Scripts>
</Cooldown>
```

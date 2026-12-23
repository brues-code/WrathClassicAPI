# StatusBar

## `StatusBar` fill methods

| Method | Description |
|---|---|
| `SetReverseFill(isReverseFill)` / `GetReverseFill()` | Fills the bar from the right, or from the top when it is vertical. The same setting as the fill style: `SetReverseFill(true)` sets `Reverse` and `SetReverseFill(false)` sets `Standard`; `GetReverseFill()` is `true` while the style is `Reverse`. Default `false`. |
| `SetFillStyle(fillStyle)` / `GetFillStyle()` | How the bar fills as its value grows: an `Enum.StatusBarFillStyle` value, or its name (`"Standard"`, `"StandardNoRangeFill"`, `"Center"`, `"Reverse"`; any case). Default `Standard`. |
| `SetColorFill(r, g, b [, a])` | Fills the bar texture with a solid colour. A bar with no texture gets one. |
| `SetStatusBarDesaturation(desaturation)` / `GetStatusBarDesaturation()` | How much colour the bar texture loses, from `0` (full colour) to `1` (grey): [`SetDesaturation`](Textures.md#texturesetdesaturationamount--texturegetdesaturation) on the bar texture. A new bar image starts with full colour. |
| `SetStatusBarDesaturated(desaturated)` / `IsStatusBarDesaturated()` | Sets the desaturation to `1` or `0`. `IsStatusBarDesaturated` returns `true` while it is more than `0`. |
| `SetRotatesTexture(rotates)` | Draws the bar texture turned a quarter. A bar with no texture keeps the setting. |

A bar with no texture ignores the desaturation setters, and its getters
return `0` and `false`.

`Enum.StatusBarFillStyle`:

| Name | Value | Fill |
|---|---|---|
| `Standard` | `0` | From the left, or from the bottom when vertical. |
| `StandardNoRangeFill` | `1` | As `Standard`, but a bar whose minimum equals its maximum shows full, unless both are `0`. |
| `Center` | `2` | From the middle out to both ends. |
| `Reverse` | `3` | As `SetReverseFill(true)`. |

The bar texture is stretched over the filled part, and hidden while the
bar is empty.

```lua
local bar = CreateFrame("StatusBar", nil, UIParent)
bar:SetSize(200, 16)
bar:SetPoint("CENTER")
bar:SetColorFill(0.8, 0.1, 0.1)
bar:SetFillStyle(Enum.StatusBarFillStyle.Center)
bar:SetMinMaxValues(0, 100)
bar:SetValue(40)
```

XML attributes: `reverseFill` and `fillStyle` (one of the names above).
When an element has both, `fillStyle` wins.

```xml
<StatusBar name="MyBar" reverseFill="true" minValue="0" maxValue="100">
    <BarTexture file="Interface\TargetingFrame\UI-StatusBar"/>
</StatusBar>
```

## `StatusBar` easing

`SetValue` and `SetMinMaxValues` take an optional `interpolation`, an
`Enum.StatusBarInterpolation`. With `ExponentialEaseOut` the fill slides
to its new place over a few tenths of a second instead of jumping there.

| Method | Description |
|---|---|
| `SetValue(value [, interpolation])` | Sets the value. With `ExponentialEaseOut`, the fill eases from where it is shown now. `GetValue` returns the new value at once, and `OnValueChanged` runs once, with it. |
| `SetMinMaxValues(min, max [, interpolation])` | Sets the range. With `ExponentialEaseOut`, the fill keeps the part of the bar it shows, then eases to its place in the new range. |
| `GetInterpolatedValue()` | Returns the value the fill shows now: while easing, a value between the old one and the new one. |
| `IsInterpolating()` | Returns `true` while the fill eases. |
| `SetToTargetValue()` | Ends the ease and shows the value at once. |

`Enum.StatusBarInterpolation`: `Immediate` (`0`, the default) and
`ExponentialEaseOut` (`1`). Any other value, except `nil`, raises the
usage error. A `SetValue` or `SetMinMaxValues` without `ExponentialEaseOut`
ends an ease. A hidden bar holds its ease until it is shown again.

```lua
bar:SetValue(UnitHealth("target"), Enum.StatusBarInterpolation.ExponentialEaseOut)
```

## `StatusBar` timer

| Method | Description |
|---|---|
| `SetTimerDuration(duration [, interpolation [, direction]])` | Makes the bar fill by itself from a duration object, on each frame. |
| `GetTimerDuration()` | Returns a new duration object for the bar's timer, or `nil` when the bar has no timer. |

`direction` is an `Enum.StatusBarTimerDirection`: `ElapsedTime` (`0`, the
default) fills the bar as the time goes, and `RemainingTime` (`1`) empties
it. After the end, the bar stays full or empty and keeps its timer. With
the `interpolation` `Enum.StatusBarInterpolation.ExponentialEaseOut`, the
fill eases from where it is shown now to the timer's place, then follows
the timer.

The bar keeps the duration object you give it, not a copy. A change you
make to the object later shows on the next frame. The object that
`GetTimerDuration` returns is the same span: a change to it also changes
the bar.

While the timer runs, `GetValue` and `GetMinMaxValues` return `0`, and
`OnValueChanged` does not run. `SetValue` does not stop the timer.
`SetMinMaxValues` stops it. A hidden bar does not move; it shows the
correct fill on the first frame it is shown again.

```lua
local d = UnitCastingDuration("player")
if d then
    castBar:SetTimerDuration(d)
end
```

# Color

`C_ColorUtil` — color-space conversions and text-color-code helpers. The
`ColorMixin` from `CreateColor` uses
these for its `:GenerateHexColor`, `:GetHSL`, and `:WrapTextInColorCode` methods.

Conventions: hue is in **degrees** `[0, 360)`; saturation / value / lightness are
`[0, 1]`. `ConvertRGBToHSV` returns hue `-1` for a gray.

Every conversion takes three numbers and clamps them: hue to `[0, 360]`, the
others to `[0, 1]`. So a hue of `-1` reads as `0`, and an RGB component of `2`
reads as `1`. A color table needs numeric `r`, `g` and `b`; its alpha is not
read. A missing or non-numeric argument raises the call's usage error, for
example
`bad argument #1 to '?' (Usage: local h, s, v = C_ColorUtil.ConvertRGBToHSV(rgb))`.

## `C_ColorUtil.ConvertRGBToHSV` / `ConvertHSVToRGB`

`ConvertRGBToHSV(r, g, b)` returns `h, s, v`; `ConvertHSVToRGB(h, s, v)` is the
inverse, returning `r, g, b`. RGB components are `[0, 1]`.

```lua
C_ColorUtil.ConvertRGBToHSV(1, 0, 0)       -- 0, 1, 1        (red)
C_ColorUtil.ConvertHSVToRGB(0, 1, 1)       -- 1, 0, 0
C_ColorUtil.ConvertRGBToHSV(0.5, 0.5, 0.5) -- -1, 0, 0.5     (gray -> hue -1)
```

## `C_ColorUtil.ConvertHSVToHSL` / `ConvertHSLToHSV`

Convert between the two cylindrical models. `ConvertHSVToHSL(h, s, v)` returns
`h, s, l`; `ConvertHSLToHSV(h, s, l)` returns `h, s, v`. Hue passes through
unchanged.

```lua
local h, s, l = C_ColorUtil.ConvertHSVToHSL(C_ColorUtil.ConvertRGBToHSV(1, 0, 0))
-- 0, 1, 0.5   (the ColorMixin:GetHSL path)
```

## `C_ColorUtil.ConvertHSLToRGB`

A WrathClassicAPI addition. `ConvertHSLToRGB(h, s, l)` returns `r, g, b`. There is no direct RGB→HSL call —
chain `ConvertHSVToHSL(ConvertRGBToHSV(...))`, as `ColorMixin:GetHSL` does.

## `C_ColorUtil.GenerateTextColorCode(color)`

Returns the bare 8-digit `"AARRGGBB"` hex string for a `color` table (any
`{ r, g, b }` shape, e.g. a `ColorMixin`). Each component is rounded to the
nearest of 256 steps. Alpha is always `ff`.

```lua
C_ColorUtil.GenerateTextColorCode({ r = 1, g = 0, b = 0 })  -- "ffff0000"
CreateColor(1, 0, 0):GenerateHexColor()                     -- "ffff0000"
```

## `C_ColorUtil.WrapTextInColor` / `WrapTextInColorCode`

`WrapTextInColor(text, color)` wraps `text` using a color table;
`WrapTextInColorCode(text, colorCode)` wraps using an existing `"AARRGGBB"`
string. Both return `"|c<code><text>|r"`. `text` must be a string or a number.

```lua
C_ColorUtil.WrapTextInColor("Hi", { r = 1, g = 0, b = 0 })  -- "|cffff0000Hi|r"
C_ColorUtil.WrapTextInColorCode("Hi", "ffff0000")           -- "|cffff0000Hi|r"
```

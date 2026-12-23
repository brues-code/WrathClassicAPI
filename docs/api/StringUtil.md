# StringUtil

## `C_StringUtil.CreateNumericRuleFormatter()`

Returns a `NumericRuleFormatter`, which turns numbers into text by rules
for ranges of values. Each rule is a breakpoint, and
`formatter:FormatNumber(value)` uses the breakpoint with the largest
`threshold` that is equal to or less than `value`.

```lua
local f = C_StringUtil.CreateNumericRuleFormatter()
local Up, Down = Enum.NumericRuleFormatRounding.Up, Enum.NumericRuleFormatRounding.Down
f:SetBreakpoints({
    { threshold = 0, format = "%d", step = 1, rounding = Up },
    { threshold = 60, format = "%d:%02d", components = {
        { div = 60, step = 1, rounding = Down },  -- minutes
        { mod = 60, step = 1, rounding = Down },  -- seconds
    } },
})
f:FormatNumber(4.2)  -- "5"
f:FormatNumber(125)  -- "2:05"
f:FormatNumber(-3)   -- "-3": below every threshold
```

A breakpoint is a table:

| Field | Description |
|---|---|
| `threshold` | Required. The smallest value that the breakpoint applies to. |
| `format` | Required. A format, with one specifier, or one for each component. See the notes on the format below. |
| `step` | Rounds the value to a multiple of this first. `0` or less rounds nothing. |
| `rounding` | How `step` rounds: an `Enum.NumericRuleFormatRounding`. Default `Nearest`. |
| `min` / `max` | Then raise a smaller value to `min`, and lower a larger one to `max`. |
| `components` | A list of components. Each one makes one format argument from the value. Without components, the value is the one argument. |

A component is a table of `div` (divide by this), then `mod` (take the
remainder of a division by this, with the sign of the value: `-65` with
`mod = 60` gives `-5`), then `step` and `rounding`, as above. Each field is
optional. A `div` or `mod` of `0` or less does nothing. Each component starts
from the value after the `step`, `min` and `max` of its breakpoint.

Each number field must be a finite number. `rounding` cuts a fraction to a
whole number, so `1.7` is `Up`.

`Enum.NumericRuleFormatRounding`:

| Name | Value | Description |
|---|---|---|
| `Nearest` | `0` | To the nearest multiple. A positive value halfway between two multiples goes up: `2.5` gives `3`. A negative value goes to the multiple nearer to zero: `-2.5` and `-2.6` give `-2`. |
| `Up` | `1` | To the next larger multiple. |
| `Down` | `2` | To the next multiple nearer to zero: `2.5` gives `2`, and `-2.5` gives `-2`. |

The formatter selects the breakpoint before it rounds: with breakpoints at
`0` (`step = 1`, `Up`) and at `60`, `59.5` uses the first one and gives
`"60"`.

Notes on the format:

- It takes `%d`, `%i`, `%o`, `%u`, `%x`, `%X`, `%c`, `%e`, `%E`, `%f`, `%g`,
  `%G`, `%s` and `%%`. `%t`, `%F` and `%T` are the same as `%f`. Any other
  option is an error.
- `%1$` to `%9$` select a value by its position, for example `"%2$d %1$d"`.
- `%d` cuts a fraction: `4.7` gives `"4"`. `%s` writes a number as
  `tostring` does. Color codes such as `"|cffff3333%d|r"` pass through.
- The text stops at 1023 characters, and at a zero byte from `%c`.

| Method | Description |
|---|---|
| `AddBreakpoint(breakpoint)` | Adds a breakpoint, after every breakpoint with the same or a larger threshold. |
| `SetBreakpoints(breakpoints)` | Replaces every breakpoint with the list, sorted from the largest threshold to the smallest. If any entry is wrong, none change. With more than 32 breakpoints, the order of equal thresholds is not known. |
| `GetBreakpoints()` | Returns new tables for the breakpoints, largest threshold first. `step` and `rounding` are `0` when not set, and `components` is an empty table. `min` and `max` are there only when set. |
| `ClearBreakpoints()` | Removes every breakpoint. |
| `Copy()` | Returns a new formatter with the same breakpoints. |
| `FormatNumber(value)` | Returns the text for `value`, which must be a finite number. Below every threshold, `value` is written as `tostring` writes it. |

A wrong breakpoint field raises an error that names the field, such as
`Current Field: [components,div]`. A format that asks for more values than
the breakpoint gives, or has an option that is not in the list, raises an
error that starts `NumericFormatter:FormatNumber(): `.
`tostring(formatter)` gives `"NumericRuleFormatter: <address>"`, and
`getmetatable(formatter)` is `false`. You can store your own values on a
formatter, except under its method names, which are read-only. `Copy` does
not copy them. Two values of the same formatter are equal (`==`).
`Cooldown:SetCountdownFormatter` takes a formatter; see
[Countdown numbers](Cooldown.md#countdown-numbers).

## `C_StringUtil.CreateAbbreviatedNumberFormatter()`

Returns an `AbbreviatedNumberFormatter`, which shortens numbers with an
abbreviation as [`AbbreviateNumbers`](Numbers.md#abbreviatenumbersnumber-options)
does. Its breakpoints are tables of the same five fields. A new formatter
has the default breakpoints for the client's language.

```lua
local formatter = C_StringUtil.CreateAbbreviatedNumberFormatter()
formatter:FormatNumber(1234)    -- "1.2K"
formatter:FormatNumber(12345)   -- "12K"
formatter:FormatNumber(999)     -- "999"
formatter:SetBreakpoints({
    { breakpoint = 100, abbreviation = "h", significandDivisor = 10, fractionDivisor = 10,
      abbreviationIsGlobal = false },
})
formatter:FormatNumber(1234)    -- "12.3h"
```

| Method | Description |
|---|---|
| `AddBreakpoint(breakpoint)` | Adds a breakpoint, after every breakpoint with the same or a larger `breakpoint`. |
| `SetBreakpoints(breakpoints)` | Replaces every breakpoint with the list, sorted from the largest `breakpoint` to the smallest. If any entry is wrong, none change. |
| `GetBreakpoints()` | Returns new tables for the breakpoints, largest first, with all five fields. |
| `ClearBreakpoints()` | Removes every breakpoint. |
| `ResetBreakpoints()` | Puts back the default breakpoints for the client's language. |
| `Copy()` | Returns a new formatter with the same breakpoints. |
| `FormatNumber(value)` | Returns the text for `value`, which must be a finite number, as `AbbreviateNumbers` writes it. |

`breakpoint`, `significandDivisor` and `fractionDivisor` must be more than
`0`. If one is not, `AddBreakpoint` and `SetBreakpoints` raise an error
that starts `AbbreviatedNumberFormatter:`. You can store your own values on
the formatter, as on a `NumericRuleFormatter`. Two values of the same
formatter are equal (`==`). `Cooldown:SetCountdownFormatter` takes this
formatter too.

## `C_StringUtil.CreateSecondsFormatter()`

Returns a `SecondsFormatter`, which writes a number of seconds as a
duration. In a font string, `93` shows as `"1 Minute 33 Seconds"`.

```lua
local A = Enum.SecondsFormatterAbbreviation
local formatter = C_StringUtil.CreateSecondsFormatter()
formatter:Format(93)                 -- "1 |4Minute:Minutes; 33 |4Second:Seconds;"
formatter:Format(93, A.Truncate)     -- "1 |4Min:Min; 33 |4Sec:Sec;"
formatter:Format(93, A.OneLetter)    -- "1 m 33 s"
formatter:Format(3661)               -- 1 hour 1 minute: two units by default
formatter:SetApproximationSeconds(60)
formatter:Format(30)                 -- "< 1 |4Minute:Minutes;"
```

The text comes from the global strings `D_SECONDS`, `D_MINUTES`, `D_HOURS`
and `D_DAYS`, and for the abbreviations from `SECONDS_ABBR` and
`SECOND_ONELETTER_ABBR` and the related strings. Their `|4` codes select
the singular or the plural when the text shows.

How `Format` works:

1. If `seconds` is less than the milliseconds threshold, the text is the
   number with one decimal, for example `"3.1"`. The default threshold is
   `0`, so a negative number gives text such as `"-5.0"`.
2. Otherwise the formatter rounds `seconds` up to a whole number.
3. If the result is `0`, the text is the zero text: `0` of the minimum
   interval.
4. If the result is less than the approximation seconds, the text is
   `"< "` and the count of one unit, rounded up. The unit is minutes or
   larger.
5. Otherwise the formatter writes units from the maximum interval down to
   the minimum interval, and stops after the desired unit count. It rounds
   each count down. With `CanRoundUpLastUnit`, it rounds the last count up.

With `CanRoundUpIntervals`, a count equal to the number of seconds in its
own unit changes to one more of the next unit. As a result, 60 minutes
change to 1 hour, but 1 second also changes to 1 more minute: `61` gives
`"2 Minutes"`.

| Method | Description |
|---|---|
| `Format(seconds [, abbreviation])` | Returns the text. Without `abbreviation`, the formatter uses its default abbreviation. |
| `FormatZero([abbreviation])` | Returns the zero text. |
| `FormatNumber(seconds)` | The same as `Format` with the default abbreviation. |
| `SetDefaultAbbreviation(abbreviation)` / `GetDefaultAbbreviation()` | An `Enum.SecondsFormatterAbbreviation`. The default is `None`. |
| `SetMinInterval(interval)` / `GetMinInterval()` | The smallest unit, an `Enum.SecondsFormatterInterval`. The default is `Seconds`. |
| `SetMaxInterval(interval)` / `GetMaxInterval()` | The largest unit. The default is `Days`. When the minimum interval is larger, the formatter uses the minimum interval. |
| `SetDesiredUnitCount(count)` / `GetDesiredUnitCount()` | The number of units, from `0` to `255`. The default is `2`. |
| `SetMinIntervalCurve(curve)` / `GetMinIntervalCurve()` | Gets the minimum interval from a curve. See below. |
| `SetMaxIntervalCurve(curve)` / `GetMaxIntervalCurve()` | Gets the maximum interval from a curve. |
| `SetDesiredUnitCountCurve(curve)` / `GetDesiredUnitCountCurve()` | Gets the unit count from a curve. |
| `EvaluateMinInterval(seconds)` / `EvaluateMaxInterval(seconds)` / `EvaluateDesiredUnitCount(seconds)` | Return the value that the formatter uses for `seconds`. |
| `SetApproximationSeconds(seconds)` / `GetApproximationSeconds()` | Below this number, the text is `"< "` and one unit. The default is `0`. |
| `CanApproximate(seconds)` | Returns `true` when `seconds` is more than `0` and less than the approximation seconds. |
| `SetMillisecondsThreshold(threshold)` / `GetMillisecondsThreshold()` | Below this number, the text is the number with one decimal. The default is `0`. |
| `SetCanRoundUpLastUnit(canRound)` / `CanRoundUpLastUnit()` | Rounds the last count up. The default is `false`. |
| `SetCanRoundUpIntervals(canRound)` / `CanRoundUpIntervals()` | Changes a full unit to the next unit. The default is `false`. |
| `SetConvertToLower(convert)` / `GetConvertToLower()` | Writes the unit text in lowercase. The default is `false`. |
| `SetStripIntervalWhitespace(strip)` / `GetStripIntervalWhitespace()` | An `Enum.SecondsFormatterIntervalWhitespace`. The default is `Preserve`. |
| `Reset()` | Sets all values to their defaults. |

A setter that ends in `Curve` takes a
[`LuaCurveObject`](Curve.md#c_curveutilcreatecurve). The formatter keeps the curve
itself, not a copy, so a change to the curve changes the formatter. For each
duration, the formatter gets the value of the curve at the number of seconds
and cuts the fraction. An interval past `Days` changes to `Seconds`. While a
curve is set, the getter without `Curve` returns `nil`. A setter without
`Curve` removes the curve. The getter with `Curve` returns a new object of
the same curve, which is equal (`==`) to the curve that you set.

`Strip` removes the spaces in the unit text, but not on German and Russian
clients. `StripIgnoreLocale` always removes them. The spaces between units
stay.

`Enum.SecondsFormatterAbbreviation`: `None` (`0`), `Truncate` (`1`),
`OneLetter` (`2`).
`Enum.SecondsFormatterInterval`: `Seconds` (`0`), `Minutes` (`1`), `Hours`
(`2`), `Days` (`3`).
`Enum.SecondsFormatterIntervalWhitespace`: `Preserve` (`0`), `Strip`
(`1`), `StripIgnoreLocale` (`2`).

You can store your own values on the formatter, as on a
`NumericRuleFormatter`. Two values of the same formatter are equal (`==`).
`Cooldown:SetCountdownFormatter` takes this formatter too.

The functions that follow change text and write numbers as text. Each
function raises an error when an argument has the wrong type. A `text`
argument can also be a number.

## `C_StringUtil.EscapeDecimalNonPrintables(text)`

Returns `text` with each control character written as a decimal escape: a
`\` and three digits. Bytes that are not valid UTF-8 and zero bytes also
change to escapes. Tab, line feed and carriage return do not change.

```lua
C_StringUtil.EscapeDecimalNonPrintables("a\1b\200")  -- the text a\001b\200
C_StringUtil.EscapeDecimalNonPrintables("a\tb")      -- the text does not change
```

## `C_StringUtil.EscapeLuaFormatString(text)`

Returns `text` with each `%` written two times. As a result,
`string.format` writes the text without a change. The text stops at its
first zero byte.

```lua
C_StringUtil.EscapeLuaFormatString("50%")  -- "50%%"
```

## `C_StringUtil.EscapeLuaPatterns(text)`

Returns `text` with a `%` before each character that has a special meaning
in a Lua pattern: `%`, `(`, `)`, `*`, `+`, `-`, `.`, `?`, `[` and `]`. A `^`
gets a `%` only as the first character. A `$` gets a `%` only as the last
character.

```lua
C_StringUtil.EscapeLuaPatterns("1.5 (max)")  -- "1%.5 %(max%)"
```

## `C_StringUtil.EscapeQuotedCodes(text)`

Returns `text` with each `|` written two times. As a result, color codes
and links show as plain text. The text stops at its first zero byte.

```lua
C_StringUtil.EscapeQuotedCodes("|cffff0000Red|r")  -- "||cffff0000Red||r"
```

## `C_StringUtil.FloorToNearestString(number)`

Returns `number` as a whole number in text. The function cuts the fraction,
so a negative number moves toward zero.

```lua
C_StringUtil.FloorToNearestString(2.7)   -- "2"
C_StringUtil.FloorToNearestString(-1.5)  -- "-1"
```

## `C_StringUtil.RoundToNearestString(number)`

Returns `number` rounded to a whole number, in text. A number halfway
between two whole numbers moves away from zero.

```lua
C_StringUtil.RoundToNearestString(2.5)   -- "3"
C_StringUtil.RoundToNearestString(-2.5)  -- "-3"
C_StringUtil.RoundToNearestString(2.4)   -- "2"
```

## `C_StringUtil.TruncateWhenZero(number)`

Returns `number` as a whole number in text, as
[`FloorToNearestString`](#c_stringutilfloortoneareststringnumber) does.
When `number` is between `-0.000001` and `0.000001`, the result is an empty
string.

```lua
C_StringUtil.TruncateWhenZero(12.9)  -- "12"
C_StringUtil.TruncateWhenZero(0)     -- ""
C_StringUtil.TruncateWhenZero(0.5)   -- "0"
```

## `C_StringUtil.RemoveContiguousSpaces(text, maxAllowedSpaces)`

Returns `text` with each series of spaces cut to `maxAllowedSpaces` spaces.
Only the space character counts, not tabs or line feeds.
`maxAllowedSpaces` is a whole number from `0` to `4294967295`. With `0`,
the function removes all spaces.

```lua
C_StringUtil.RemoveContiguousSpaces("a    b  c", 1)  -- "a b c"
```

## `C_StringUtil.WrapString(infix[, prefix, suffix])`

Returns `prefix`, `infix` and `suffix` as one string. When `infix` is
empty, the result is an empty string, without `prefix` and `suffix`.

```lua
C_StringUtil.WrapString("12", "(", ")")  -- "(12)"
C_StringUtil.WrapString("", "(", ")")    -- ""
```

## `C_StringUtil.StripHyperlinks(text[, maintainColor, maintainBrackets, stripNewlines, maintainAtlases, maintainTextures])`

Returns `text` without links and other display codes. All options are
`false` by default.

```lua
local link = "|cff1eff00|Hitem:2589:0:0:0|h[Linen Cloth]|h|r"
C_StringUtil.StripHyperlinks(link)              -- "Linen Cloth"
C_StringUtil.StripHyperlinks(link, true, true)  -- "|cff1eff00[Linen Cloth]|r"
```

| Code | What the function does |
|---|---|
| `\|H...\|h` and the closing `\|h` of a link | Removes them. The function also removes the brackets around the text of the link, unless `maintainBrackets` is `true`. Brackets outside a link do not change. |
| `\|cAARRGGBB` and `\|r` | Removes them, unless `maintainColor` is `true`. |
| `\|A...\|a` | Removes the atlas, unless `maintainAtlases` is `true`. |
| `\|T...\|t` | Removes the texture, unless `maintainTextures` is `true`. |
| `\|W...\|w` | Removes the code and the text between. |
| `\|n` | Removes it only when `stripNewlines` is `true`. |
| `\|\|` | Does not change. |

When a code has no closing code, the function removes the rest of the
text. The text stops at its first zero byte.

## `C_StringUtil.StripTextureMarkupForLooseFiles(text)`

Returns `text` without the `|T...|t` textures that come from loose files.
A loose file is a file on the disk, for example in the folder of an addon,
and not a file in the archives of the game. Other textures and other text
do not change.

```lua
C_StringUtil.StripTextureMarkupForLooseFiles(
    "|TInterface\\Icons\\INV_Misc_QuestionMark:16|t |TInterface\\AddOns\\MyAddon\\icon:16|t")
-- "|TInterface\\Icons\\INV_Misc_QuestionMark:16|t ", when the icon of MyAddon is on the disk
```

For each texture, the function looks for the same files as
`texture:SetTexture`: `X.blp`, then `X.tga`. A texture that the game
cannot find stays in the text. When a `|T` has no closing `|t`, the text
before the `|T` appears two times in the result. The text stops at its
first zero byte.

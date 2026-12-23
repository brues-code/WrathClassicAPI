# Numbers

Functions that write numbers as text, with the separators, words and
abbreviations of the client's language.

## `BreakUpLargeNumbers(number[, natural])`

Returns `number` as text. The `breakUpLargeNumbers` setting changes the
result. It is `0` by default.

When `breakUpLargeNumbers` is `1`, a number from 1000 up (or from -1000
down) gets a separator between each group of three digits, and loses its
fraction. In English the separator is `,`. A smaller number keeps one
decimal when it has a fraction.

When `breakUpLargeNumbers` is `0`, the result has no separators and no
minus sign.

```lua
-- /console breakUpLargeNumbers 1
BreakUpLargeNumbers(1234567)   -- "1,234,567"
BreakUpLargeNumbers(-1234.9)   -- "-1,234"
BreakUpLargeNumbers(5.26)      -- "5.3"
-- /console breakUpLargeNumbers 0
BreakUpLargeNumbers(-1234567)  -- "1234567"
BreakUpLargeNumbers(1234.5)    -- "1234.5"
```

When `natural` is `true`, the function first removes the fraction. Then,
when `breakUpLargeNumbers` is `1`, a number of a million or more becomes a
number word. When the whole part has fewer than three digits, the text
keeps one decimal, cut and not rounded. A decimal of 0 does not show. A
smaller number, and every negative number, is written as above. In Korean
and Chinese, the words count ten thousands and hundred millions. When
`breakUpLargeNumbers` is `0`, the result is the whole number.

```lua
BreakUpLargeNumbers(1234567, true)    -- "1.2 million"
BreakUpLargeNumbers(1050000, true)    -- "1 million"
BreakUpLargeNumbers(123456789, true)  -- "123 million"
BreakUpLargeNumbers(999999, true)     -- "999,999"
```

The result has at most 31 characters. When `number` is not a number, the
function raises `Usage: BreakUpLargeNumbers(number[, natural])`.

## `AbbreviateNumbers(number[, options])`

Returns `number` shortened with an abbreviation. The function uses the
first breakpoint that `number` reaches. It divides `number` by the
breakpoint's `significandDivisor`, rounds the result down, divides it by
`fractionDivisor` and adds the abbreviation. Below every breakpoint, the
result is `number` as `tostring` writes it.

```lua
AbbreviateNumbers(1234)     -- "1.2K"
AbbreviateNumbers(12345)    -- "12K"
AbbreviateNumbers(1999999)  -- "1.9M"
AbbreviateNumbers(-12345)   -- "-12345"
```

The default breakpoints are the ones that
[`C_StringUtil.GetDefaultAbbreviationBreakpoints`](#c_stringutilgetdefaultabbreviationbreakpointslocale)
returns. `options` is an optional table:

| Field | Description |
|---|---|
| `breakpointData` | A list of breakpoints to use in place of the defaults, largest first. An empty list uses no breakpoints. |
| `locale` | Use the defaults of this locale, such as `"zhCN"`. Korean and Chinese have their own. When this field is missing, or names no locale, the client's locale is used. |

A breakpoint is a table:

| Field | Description |
|---|---|
| `breakpoint` | Required. The smallest number that the breakpoint applies to. |
| `abbreviation` | Required. The name of a global string, such as `"FIRST_NUMBER_CAP_NO_SPACE"`, or the text itself. A name with no global string adds nothing. |
| `significandDivisor` | Required. The number is divided by this and rounded down. |
| `fractionDivisor` | Required. The rounded result is divided by this, which gives its decimals. |
| `abbreviationIsGlobal` | `false` to add `abbreviation` as it is. Default `true`. |

```lua
local hours = { breakpoint = 100, abbreviation = "h", significandDivisor = 10,
    fractionDivisor = 10, abbreviationIsGlobal = false }
AbbreviateNumbers(123456, { breakpointData = { hours } })  -- "1234.5h"
```

A field with the wrong type raises an error that names the field, such as
`Current Field: [breakpointData,significandDivisor]`. The `config` field is
not supported: a value other than `nil` raises the usage error.

## `AbbreviateLargeNumbers(number[, options])`

Works as [`AbbreviateNumbers`](#abbreviatenumbersnumber-options), with
other default breakpoints: whole thousands from 100000 and whole millions
from 100 million. The result is rounded to a whole number. In Korean and
Chinese, a breakpoint with a `fractionDivisor` above 1 keeps two decimals.
Below every breakpoint, the result is `BreakUpLargeNumbers(number)`.

```lua
AbbreviateLargeNumbers(123456)     -- "123 K"
AbbreviateLargeNumbers(12345678)   -- "12345 K"
AbbreviateLargeNumbers(123456789)  -- "123 M"
AbbreviateLargeNumbers(1234.5)     -- "1,234" when breakUpLargeNumbers is 1
```

## `C_StringUtil.GetDefaultAbbreviationBreakpoints([locale])`

Returns the default breakpoints of `AbbreviateNumbers`, largest first, for
`locale` or for the client's locale. Each breakpoint is a table with all
five fields. The locales are `enUS`, `koKR`, `frFR`, `deDE`, `zhCN`, `zhTW`,
`esES`, `esMX`, `ruRU`, `ptBR` and `itIT`, in upper or lower case. Another
string raises an error that starts `Invalid locale name`.

```lua
local breakpoints = C_StringUtil.GetDefaultAbbreviationBreakpoints()
-- breakpoints[1]: breakpoint 1e13, abbreviation "FOURTH_NUMBER_CAP_NO_SPACE",
-- significandDivisor 1e12, fractionDivisor 1, abbreviationIsGlobal true
```

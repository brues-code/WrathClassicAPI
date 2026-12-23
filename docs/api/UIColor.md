# UIColor

## `C_UIColor.GetColors()`

Returns a Lua array of color rows from a Blizzard `GlobalColor.dbc`
snapshot:

```lua
{
  [1] = { baseTag = "NORMAL_FONT_COLOR", color = ColorMixin{r=1.0, g=0.82, b=0.0, a=1.0} },
  [2] = { baseTag = "WHITE_FONT_COLOR",  color = ColorMixin{r=1.0, g=1.0, b=1.0, a=1.0} },
  ...
}
```

About 190 named colors. Each `color` is a new table with `r`, `g`, `b`, `a`
and the `ColorMixin` methods. Every call returns new tables.

Each `baseTag` is also a global `ColorMixin` with that name, for example
`NORMAL_FONT_COLOR`, and `<baseTag>_CODE` holds its `|c` markup.
`BAG_ITEM_QUALITY_COLORS` and `PLAYER_FACTION_COLORS` use these colors.

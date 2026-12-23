# Expansion

## `GetClassicExpansionLevel()`

Returns the integer identifying the expansion this client targets.
Fixed at compile time for WrathClassicAPI:

```lua
GetClassicExpansionLevel()  -- always 2 (LE_EXPANSION_WRATH_OF_THE_LICH_KING)
```

## `ClassicExpansionAtLeast(level)`

Returns `true` iff `level <= GetClassicExpansionLevel()`. Useful for
addons that want to guard "this code path is for WotLK or later":

```lua
if ClassicExpansionAtLeast(LE_EXPANSION_WRATH_OF_THE_LICH_KING) then
    -- WotLK-or-newer code path
end
```

## `ClassicExpansionAtMost(level)`

Returns `true` iff `level >= GetClassicExpansionLevel()`. Mirror of
`ClassicExpansionAtLeast` for upper-bound checks.

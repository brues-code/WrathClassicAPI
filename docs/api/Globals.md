# Globals

## `WrathClassicAPI`

Every function that WrathClassicAPI adds is in two places: under its
documented name, and under the same name in the `WrathClassicAPI` table.
A function in a namespace keeps its namespace as a subtable.

```lua
WrathClassicAPI.GetServerTime()                  -- the same function as GetServerTime
WrathClassicAPI.C_Item.IsBound(itemLocation)     -- the same function as C_Item.IsBound
```

The client's interface and every addon load after WrathClassicAPI, and
any of them can replace one of these globals with its own function. No
error shows when that happens. Nothing else writes the `WrathClassicAPI`
table, so you can use it to:

```lua
-- Call the function when its global was replaced
local now = WrathClassicAPI.GetServerTime()

-- Find out whether the global was replaced
if GetServerTime ~= WrathClassicAPI.GetServerTime then
    -- something else replaced GetServerTime
end
```

Use the documented name in normal code. Code that calls `GetServerTime()`
also runs on other clients. Code that calls
`WrathClassicAPI.GetServerTime()` runs only with WrathClassicAPI. Use the
table only for a name that is known to be replaced, or to test for that.

Frame methods (`tooltip:SetItemByID(...)`) are not in the table, and
neither are enums or other values such as `WRATH_CLASSIC_API_VERSION`.

## `LE_EXPANSION_*`

Numeric expansion constants, matching `Enum.ExpansionLevel`:

| Constant | Value |
|----------|-------|
| `LE_EXPANSION_LEVEL_CURRENT` | 2 (Wrath of the Lich King) |
| `LE_EXPANSION_LEVEL_PREVIOUS` | 1 (The Burning Crusade) |
| `LE_EXPANSION_CLASSIC` | 0 |
| `LE_EXPANSION_BURNING_CRUSADE` | 1 |
| `LE_EXPANSION_WRATH_OF_THE_LICH_KING` | 2 |
| `LE_EXPANSION_CATACLYSM` | 3 |
| `LE_EXPANSION_MISTS_OF_PANDARIA` | 4 |
| `LE_EXPANSION_WARLORDS_OF_DRAENOR` | 5 |
| `LE_EXPANSION_LEGION` | 6 |
| `LE_EXPANSION_BATTLE_FOR_AZEROTH` | 7 |
| `LE_EXPANSION_SHADOWLANDS` | 8 |
| `LE_EXPANSION_DRAGONFLIGHT` | 9 |
| `LE_EXPANSION_WAR_WITHIN` | 10 |
| `LE_EXPANSION_MIDNIGHT` | 11 |

Pair with `GetClassicExpansionLevel` / `ClassicExpansionAt*` for
expansion-gated code paths.

## `LE_PARTY_CATEGORY_*`

The `groupType` values for [`IsInGroup`](Group.md#isingroupgrouptype) and
[`IsInRaid`](Group.md#isinraidgrouptype):

| Constant | Value |
|----------|-------|
| `LE_PARTY_CATEGORY_HOME` | 1 |
| `LE_PARTY_CATEGORY_INSTANCE` | 2 |

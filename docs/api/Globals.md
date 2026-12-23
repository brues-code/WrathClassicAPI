# Globals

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

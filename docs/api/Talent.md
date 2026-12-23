# Talent

`GetTalentInfo(tab, idx)` returns `(name, icon, tier, column,
currentRank, maxRank, ...)` but neither the talent's ID nor its spellID,
which addons need for stable identifiers in saved builds, or to chain
into the spell APIs. These two calls give them.

## `GetTalentSpellID(tabIndex, talentIndex[, isInspect, isPet, groupIndex, rank])`

Returns the spellID for the given talent at the requested rank, or
`nil` if an argument is out of range. With no `rank`, an unallocated
talent gives its rank 1 spellID.

The first 5 args mirror the engine's `GetTalentInfo` positional order
exactly. `rank` (position 6) is the WrathClassicAPI extension.

```lua
GetTalentSpellID(1, 5)                          -- player, current rank
GetTalentSpellID(1, 5, false, false, nil, 3)    -- rank 3 specifically
GetTalentSpellID(1, 5, true)                    -- inspect target (after NotifyInspect)
GetTalentSpellID(1, 5, false, true)             -- pet
GetTalentSpellID(1, 5, false, false, 2)         -- player, secondary spec group
GetTalentSpellID(1, 5, false, false, nil, 99)   -- nil (rank > 9)
```

| Arg | Default | Effect |
|---|---|---|
| `isInspect` | `false` | Query the current inspect target's tabs instead of the player's. |
| `isPet`     | `false` | Query the player pet's tabs (mutually exclusive with `isInspect`). |
| `groupIndex`| (active group) | Which dual-spec group to read `currentRank` from. Ignored when `rank` is given explicitly. |
| `rank`      | `currentRank` | Explicit rank slot. If `currentRank` is 0 (talent unallocated), the implicit path falls back to rank 1 so a tooltip preview still has a real spellID. |

Returns `nil` when the explicit `rank` exceeds the talent's maxRank
(the SpellRank slot is zero past that point).

## `GetTalentIDByIndex(tabIndex, talentIndex[, isInspect, isPet, groupIndex])`

Returns the Talent.dbc primary key for the talent at (tab, idx) in
the source selected by `isInspect` / `isPet`, or `nil` for
out-of-range input.

```lua
GetTalentIDByIndex(1, 5)         -- e.g. 1612 (the Talent.dbc row ID, player)
GetTalentIDByIndex(1, 5, true)   -- inspect target's row ID at (1, 5)
GetTalentIDByIndex(1, 5, false, true)  -- pet
```

`groupIndex` is accepted for API symmetry with `GetTalentInfo`'s
shape but doesn't affect the result — talent IDs are class-determined
and identical across dual-spec groups.

Useful as a stable identifier for talent builds in `SavedVariables`
or for build-sharing protocols — survives talent-tree reshuffles
across patches, unlike `(class, tab, tier, column)` encoding.

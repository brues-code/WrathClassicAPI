# UnitAuras

The `C_UnitAuras.*` calls return auras as [`AuraData`](#auradata-table-shape)
tables. `duration`, `expirationTime`, `sourceUnit` and the caster fields
are real data for every unit: player, target, party, raid, mouseover and
the rest.

A missing argument, or one of the wrong type, raises the call's usage
error, for example
`bad argument #1 to 'GetAuraDataByIndex' (Usage: local aura = C_UnitAuras.GetAuraDataByIndex(unit, index [, filter]))`.
A unit token that names no unit is not an error: the call returns `nil`
(or an empty result).

## Filters

A `filter` is a list of tokens separated by spaces or `|`, in any case
(`"HARMFUL|PLAYER"`, `"harmful player"`):

| Token | Keeps |
|---|---|
| `HELPFUL` | Buffs. This is the default when the filter names neither `HELPFUL` nor `HARMFUL`. |
| `HARMFUL` | Debuffs. If both `HELPFUL` and `HARMFUL` are present, the last one wins. |
| `PLAYER` | Auras cast by you, your pet, or a unit you control. |
| `RAID` | Buffs you can cast on others, and debuffs you can dispel. |
| `CANCELABLE` | Auras that can be cancelled. |
| `NOT_CANCELABLE` | Auras that can't be cancelled. |
| `INCLUDE_NAME_PLATE_ONLY` | Accepted; no aura is nameplate-only, so it changes nothing. |
| `HIDDEN` | Also the hidden auras (see below). |

Other tokens are ignored.

```lua
-- Your own debuffs on the target, as a DoT tracker wants them.
local i = 1
local aura = C_UnitAuras.GetAuraDataByIndex("target", i, "HARMFUL|PLAYER")
while aura do
    print(aura.name, aura.expirationTime - GetTime())
    i = i + 1
    aura = C_UnitAuras.GetAuraDataByIndex("target", i, "HARMFUL|PLAYER")
end
```

**Hidden auras.** Secondary-skill tracking (Find Herbs, Track Humanoids,
...) and stance/shapeshift-form auras (Defensive Stance, Battle Stance,
...) are real auras on the unit, but the buff frame never shows an icon
for them, and `UnitBuff`/`UnitDebuff` skip them. Every call that takes a
`filter` skips them too, unless the filter contains `HIDDEN`:

```lua
local d = C_UnitAuras.GetAuraDataByIndex("player", 1, "HELPFUL|HIDDEN")
```

A by-spellID lookup ([`GetUnitAuraBySpellID`](#c_unitaurasgetunitaurabyspellidunit-spellid-filter),
[`GetPlayerAuraBySpellID`](#c_unitaurasgetplayeraurabyspellidspellid))
always finds a hidden aura: naming the exact spell already says you want
it.

## `C_UnitAuras.GetAuraDataByIndex(unit, index[, filter])`

Returns the `index`-th aura on `unit` matching `filter` as an
[`AuraData`](#auradata-table-shape) table, or `nil` if there is no such
aura.

```lua
-- 1st helpful aura on the player
local d = C_UnitAuras.GetAuraDataByIndex("player", 1)
print(d.name, d.spellId, d.duration, d.expirationTime - GetTime())

-- 1st harmful aura on the target
local d = C_UnitAuras.GetAuraDataByIndex("target", 1, "HARMFUL")
```

Auras come in the order the unit holds them (not sorted by name or
priority). Returns `nil` for a token that names no unit, an index below
`1`, or an index past the last matching aura.

## `C_UnitAuras.GetBuffDataByIndex(unit, index[, filter])` / `GetDebuffDataByIndex(unit, index[, filter])`

`GetAuraDataByIndex` with `HELPFUL` or `HARMFUL` forced. The filter's
other tokens still apply, so `GetDebuffDataByIndex("target", 1, "PLAYER")`
is your first debuff on the target.

## `C_UnitAuras.GetAuraSlots(unit[, filter[, maxSlots[, continuationToken]]])`

Returns a continuation token followed by the slot ids of the auras on
`unit` matching `filter`. A slot id is a number naming one aura — pass
it to [`GetAuraDataBySlot` or
`UnitAuraBySlot`](#c_unitaurasgetauradatabyslotunit-slot--unitaurabyslotunit-slot)
to read that aura.

```lua
local token, slot1, slot2 = C_UnitAuras.GetAuraSlots("target", "HARMFUL", 2)
```

Ids come in the same order the by-index getters visit the auras.
`maxSlots` caps how many ids one call returns; leave it `nil` for all of
them. When auras remain past the batch, the first return is a token —
pass it back as `continuationToken` to get the next batch. On the batch
that reaches the last aura, the first return is `nil`.

```lua
-- Every helpful aura on the player, 8 per batch.
local function handle(unit, token, ...)
    for i = 1, select("#", ...) do
        print(C_UnitAuras.UnitAuraBySlot(unit, (select(i, ...))))
    end
    return token
end

local token
repeat
    token = handle("player", C_UnitAuras.GetAuraSlots("player", "HELPFUL", 8, token))
until not token
```

Prefer this over a loop of `GetAuraDataByIndex`: the by-index getters
walk the unit's auras from the start on every call, so such a loop
re-walks them once per index. One `GetAuraSlots` call plus a by-slot
fetch per aura walks them once.

A slot id stays valid until the unit's auras change; re-enumerate on
`UNIT_AURA` rather than storing ids. A token that names no unit returns a
lone `nil` (no ids).

## `C_UnitAuras.GetAuraDataBySlot(unit, slot)` / `UnitAuraBySlot(unit, slot)`

`GetAuraDataBySlot` returns the [`AuraData`](#auradata-table-shape)
table for the aura that `slot` names on `unit`, or `nil` when that slot
no longer holds an aura. Get slot ids from
[`GetAuraSlots`](#c_unitaurasgetauraslotsunit-filter-maxslots-continuationtoken).

```lua
local token, slot = C_UnitAuras.GetAuraSlots("player", "HELPFUL", 1)
if slot then
    local d = C_UnitAuras.GetAuraDataBySlot("player", slot)
    print(d.name, d.applications, d.expirationTime - GetTime())
end
```

`UnitAuraBySlot` returns the same aura as 15 positional values instead
of a table, so a per-frame scan allocates nothing:

```lua
local name, icon, count, dispelType, duration, expirationTime, sourceUnit,
      isStealable, nameplateShowPersonal, spellId, canApplyAura, isBossDebuff,
      castByPlayer, nameplateShowAll, timeMod =
    C_UnitAuras.UnitAuraBySlot("player", slot)
```

The values are the `AuraData` fields under their positional names:
`count` is `applications`, `dispelType` is `dispelName`, and
`castByPlayer` is `isFromPlayerOrPlayerPet`. `nameplateShowPersonal`,
`canApplyAura`, `isBossDebuff`, and `nameplateShowAll` are always
`false`, and `timeMod` is always `1` (see the
[`AuraData` defaults](#auradata-table-shape)). A slot holding no aura
returns a single `nil`.

## `C_UnitAuras.GetUnitAuraBySpellID(unit, spellID[, filter])`

Returns the first aura on `unit` with the given `spellID` as an
[`AuraData`](#auradata-table-shape) table, or `nil` if absent.

```lua
-- Is Renew up on the player?
local d = C_UnitAuras.GetUnitAuraBySpellID("player", 139)
if d then
    print("Renew remaining:", d.expirationTime - GetTime())
end
```

Without `filter` it matches a helpful or a harmful aura. The optional
`filter` is a WrathClassicAPI addition: it applies the
[filter tokens](#filters), so `"HARMFUL|PLAYER"` finds only your own
debuff with that ID.

Spell-ID lookup is exact, not by rank: `139` matches Renew rank 1
only, not the other ranks. Use the spell's max-rank ID (or a rank
table) for "any rank of Renew".

## `C_UnitAuras.GetPlayerAuraBySpellID(spellID)`

Equivalent to `GetUnitAuraBySpellID("player", spellID)`. Saves the
unit-token arg in the very common "is this buff up on me" case.

## `C_UnitAuras.GetUnitAuras(unit, filter[, maxCount[, sortRule[, sortDirection]]])`

Returns an array (1-indexed) of the [`AuraData`](#auradata-table-shape)
tables for the auras on `unit` matching `filter`, in the order the
by-index getters visit them. `filter` is required. `maxCount` caps the
number of auras; leave it `nil` for all of them. `sortRule` and
`sortDirection` are accepted and change nothing.

```lua
for _, aura in ipairs(C_UnitAuras.GetUnitAuras("player", "HARMFUL")) do
    print(aura.name, aura.dispelName)
end
```

Always returns a table — never `nil`. The table is empty when the
unit doesn't exist or has no matching auras.

## `C_UnitAuras.GetAuraDispelTypeColor(type)`

Returns the dispel-type color for an aura's `dispelName`
(`"Magic"`, `"Curse"`, `"Disease"`, `"Poison"`, `"Bleed"`,
`"Enrage"`), or the `NONE` color for unknown / nil types.

```lua
local d = C_UnitAuras.GetUnitAuraBySpellID("target", 27218)
if d and d.dispelName then
    local c = C_UnitAuras.GetAuraDispelTypeColor(d.dispelName)
    print(string.format("%.2f %.2f %.2f", c.r, c.g, c.b))
end
```

Returns `_G["DEBUFF_TYPE_<TYPE>_COLOR"]` when that global is a table (for
example a ColorMixin an addon set up); otherwise a plain
`{r, g, b, a}` table with the game's color for that type.

## `AuraData` table shape

Fields populated with real data:

| Field | Type | Notes |
|-------|------|-------|
| `name` | string | Locale-resolved spell name. |
| `icon` | string | Full texture path (e.g. `Interface\Icons\Spell_Holy_Renew`). |
| `applications` | number | Stack count; `0` for an aura that doesn't stack. |
| `spellId` | number | Spell ID. |
| `dispelName` | string\|nil | `"Magic"`, `"Curse"`, `"Disease"`, `"Poison"`, `"Bleed"`, `"Enrage"`, or `nil` for none. |
| `isHelpful` | boolean | True for buffs. |
| `isHarmful` | boolean | True for debuffs (`= not isHelpful`). |
| `duration` | number | Total duration in seconds, `0` for infinite. |
| `expirationTime` | number | The `GetTime()` value when the aura ends, `0` for infinite. |
| `sourceUnit` | string\|nil | Unit token of the caster (`"player"`, `"target"`, `"partyN"`, `"pet"`, etc.), or `nil` if no token names the caster. |
| `isFromPlayerOrPlayerPet` | boolean | True when a player cast the aura, or a unit a player controls or summoned (a pet, guardian, totem or vehicle) — any player, not only you. |
| `isStealable` | boolean | True when you can Spellsteal this aura off `unit` right now. Always `false` if you have no Spellsteal, and for debuffs, your own auras, and auras on units you can't attack. |
| `isRaid` | boolean | True when the aura passes the `RAID` [filter](#filters): a buff you can cast on others, or a debuff you can dispel. |
| `canActivePlayerDispel` | boolean | True for a debuff you can dispel. |
| `auraInstanceID` | number | The aura's [instance ID](#aura-instance-ids). |

Fields with fixed values:

| Field | Value |
|-------|-------|
| `timeMod` | `1` |
| `points` | `{}` |
| `isBossAura` | `false` |
| `isNameplateOnly` | `false` |
| `nameplateShowAll` | `false` |
| `nameplateShowPersonal` | `false` |
| `hideOnPartyFrames` | `false` |
| `canApplyAura` | `false` |
| `isTankRoleAura`, `isHealerRoleAura`, `isDPSRoleAura` | `false` |

## Aura instance IDs

Every aura on a unit has an instance ID: a number that names that one
application of the aura. The ID stays the same while the aura is on the unit,
also when its stacks or duration change. An aura that is removed and applied
again gets a new ID. IDs are never used twice.

| Function | Description |
|---|---|
| `C_UnitAuras.GetAuraDataByAuraInstanceID(unit, auraInstanceID)` | Returns the [`AuraData`](#auradata-table-shape) of the aura, or `nil` when the unit has no aura with that ID. |
| `C_UnitAuras.GetUnitAuraInstanceIDs(unit, filter[, maxCount[, sortRule[, sortDirection]]])` | Returns a table of the instance IDs of the auras that `GetUnitAuras` returns, in the same order. |
| `C_UnitAuras.IsAuraFilteredOutByInstanceID(unit, auraInstanceID, filter)` | Returns `true` when the aura does not pass the [filter](#filters), or when the unit has no aura with that ID. |

A missing or wrong argument raises a usage error.

## `UNIT_AURA_DELTA`

`UNIT_AURA_DELTA(unitTarget, updateInfo)` tells you which auras changed on a
unit, so you can update only those. It fires at most once per frame for each
unit whose auras changed, after the frame's `OnUpdate` scripts. It fires for
every unit token that names the unit, the same tokens `UNIT_AURA` uses. The
stock `UNIT_AURA` event does not change.

`updateInfo` is a table:

| Field | Type | Description |
|---|---|---|
| `isFullUpdate` | boolean | `true` when you must read all the unit's auras again. Then the other fields are `nil`. |
| `addedAuras` | table\|nil | The [`AuraData`](#auradata-table-shape) of each aura added to the unit. |
| `updatedAuraInstanceIDs` | table\|nil | The instance IDs of the auras whose stacks, duration or other values changed. |
| `removedAuraInstanceIDs` | table\|nil | The instance IDs of the auras removed from the unit. |

A list is `nil` when it would be empty. A unit that comes into view gets an
update with `isFullUpdate` set. All the tokens of one unit get the same
`updateInfo` table in one frame.

```lua
local buffs = {}

local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_AURA_DELTA", "player")
f:SetScript("OnEvent", function(_, _, unit, info)
    if info.isFullUpdate then
        wipe(buffs)
        for _, aura in ipairs(C_UnitAuras.GetUnitAuras(unit, "HELPFUL")) do
            buffs[aura.auraInstanceID] = aura
        end
        return
    end
    for _, aura in ipairs(info.addedAuras or {}) do
        if not C_UnitAuras.IsAuraFilteredOutByInstanceID(unit, aura.auraInstanceID, "HELPFUL") then
            buffs[aura.auraInstanceID] = aura
        end
    end
    for _, id in ipairs(info.updatedAuraInstanceIDs or {}) do
        if buffs[id] then
            buffs[id] = C_UnitAuras.GetAuraDataByAuraInstanceID(unit, id)
        end
    end
    for _, id in ipairs(info.removedAuraInstanceIDs or {}) do
        buffs[id] = nil
    end
end)
```

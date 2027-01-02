# Spell

The `C_Spell` calls that take a `spellIdentifier` accept a spell ID, a
spell name, `"name(subtext)"`, or a spell link. Any other type of argument,
`nil` included, raises the call's usage error, for example
`bad argument #1 to 'GetSpellInfo' (Usage: local spellInfo = C_Spell.GetSpellInfo(spellIdentifier))`.
An identifier that names no spell is not an error: the call returns `nil`
(or `false`).

## `IsPlayerSpell(spellID)`

Returns `true` iff the player has learned `spellID` from any source:
trained class abilities, racials, talent passives, profession recipes
(including those learned from vendors or discovered via trade-skill
crit), or any other path that triggers `SMSG_LEARNED_SPELL` on the
server.

```lua
IsPlayerSpell(133)                  -- Fireball — true if mage
IsPlayerSpell(2657)                 -- Smelt Copper — true if miner
IsPlayerSpell(20580)                -- Forsaken racial — true if undead
IsPlayerSpell(99999)                -- unknown ID — false
```

Broader than `IsSpellKnown`, which checks only the spells the spellbook
shows and so misses profession recipes.

## `C_Spell.DoesSpellExist(spellIdentifier)`

Returns `true` if `spellIdentifier` names a spell the client has data
for, else `false`. `spellIdentifier` is a spell ID, name,
`"name(subtext)"`, or spell link.

```lua
C_Spell.DoesSpellExist(133)             -- true (Fireball)
C_Spell.DoesSpellExist(999999)          -- false
C_Spell.DoesSpellExist("Fireball")      -- true only if Fireball is in your spellbook
```

A name only resolves when the spell is in your (or your pet's)
spellbook, so `false` for a name can just mean you don't know it.

## `C_Spell.CancelSpellByID(spellID)`

Cancels your aura from `spellID`, the same as right-clicking its buff
icon. Returns nothing.

```lua
C_Spell.CancelSpellByID(1126)   -- Mark of the Wild
C_Spell.CancelSpellByID(2383)   -- Find Herbs
```

Does nothing when you don't have the aura or can't cancel it. You can
cancel a helpful aura or a channelled spell; harmful auras can't be
cancelled. Dismissing a mount or companion pet this way works like
clicking its buff.

## `C_Spell.GetSpellInfo(spellIdentifier)`

Returns a table describing a spell, or `nil` if the identifier resolves
to no spell. `spellIdentifier` is a spell ID, name, `name(subtext)`, or
spell link (same forms as `C_Spell.GetSpellTexture`, below) — a localized
name resolves only when the spell is in your (or your pet's) spellbook.

```lua
local info = C_Spell.GetSpellInfo(133)      -- Fireball
-- info.name           = "Fireball"
-- info.iconID         = "Interface\\Icons\\Spell_Fire_FlameBolt"
-- info.originalIconID = "Interface\\Icons\\Spell_Fire_FlameBolt"
-- info.castTime       = 3500   -- ms, your haste included (0 for instant spells)
-- info.minRange       = 0
-- info.maxRange       = 35
-- info.spellID        = 133
-- info.rank           = "Rank 1"
-- info.powerType      = 0      -- 0 = mana, 1 = rage, 3 = energy, -2 = health, …
-- info.isFunnel       = false
```

| Field | Type | Description |
|-------|------|-------------|
| `name` | string | Localized spell name |
| `iconID` | string | Icon texture path — feed to `texture:SetTexture`. Attack, Auto Shot and Shoot show your weapon, as in [`C_Spell.GetSpellTexture`](#c_spellgetspelltexturespellidentifier) |
| `originalIconID` | string | Same path as `iconID` |
| `castTime` | number | Your cast time in milliseconds, with talents and haste; `0` for instant and passive spells |
| `minRange` | number | Your minimum range in yards, `0` if not applicable |
| `maxRange` | number | Your maximum range in yards, with talents; `0` for melee-range spells |
| `spellID` | number | The resolved spell ID |
| `rank` | string | Rank text (`"Rank N"`), or `""` |
| `powerType` | number | Power type the spell is cast from (`0` = mana, `1` = rage, `3` = energy, `-2` = health, …) |
| `isFunnel` | boolean | True for health-funnel spells |

`castTime`, `minRange` and `maxRange` are the values the spellbook
tooltip shows. Before you are in the world, `minRange` and `maxRange`
are `0`.

`iconID` / `originalIconID` are texture **path strings**, and the two are
always the same. `rank`, `powerType` and `isFunnel` are WrathClassicAPI
additions. For the cost, use
[`C_Spell.GetSpellPowerCost`](#c_spellgetspellpowercostspellidentifier).
The data is always available at once; there is no server query.

## `C_Spell.GetSpellName(spellIdentifier)`

Returns the localized spell name, or `nil` if the identifier resolves to no
spell. `spellIdentifier` takes the same forms as `GetSpellInfo` (spell ID,
name, `name(subtext)`, or link).

```lua
C_Spell.GetSpellName(133)   -- "Fireball"
```

## `C_Spell.GetSpellSubtext(spellIdentifier)`

Returns the spell's subtext line — the rank text for ranked spells, an empty
string for spells with none — or `nil` if the identifier resolves to no spell.
Same `spellIdentifier` forms as `GetSpellInfo`. Always available immediately
(no deferred-load `nil`).

```lua
C_Spell.GetSpellSubtext(133)         -- "Rank 1"
C_Spell.GetSpellSubtext("Fireball")  -- subtext of the highest rank you know
C_Spell.GetSpellSubtext(12051)       -- "" (Evocation has no rank)
```

## `C_Spell.GetSpellDescription(spellIdentifier)`

Returns the spell's description — the same text the spell tooltip shows, with
all substitution tokens (damage values, durations, percentages, conditionals)
expanded to their final numbers. Empty string for spells with no description;
`nil` if the identifier resolves to no spell. Same `spellIdentifier` forms as
`GetSpellInfo`. Always available immediately (no deferred-load `nil`).

```lua
C_Spell.GetSpellDescription(133)
-- "Hurls a fiery ball that causes 16 to 25 Fire damage and an additional
--  2 Fire damage over 4 sec."
```

## `C_Spell.GetSpellLink(spellIdentifier[, glyphID])`

Returns the spell hyperlink `|cff71d5ff|Hspell:<id>|h[<name>]|h|r`, or `nil` if
the identifier resolves to no spell. Same `spellIdentifier` forms as
`GetSpellInfo`. The result is a clickable chat link. `glyphID` is accepted and
changes nothing.

```lua
C_Spell.GetSpellLink(133)   -- "|cff71d5ff|Hspell:133|h[Fireball]|h|r"
```

## `C_Spell.GetSpellTexture(spellIdentifier)`

Returns `iconID, originalIconID` — the icon texture path for a spell,
twice (the two are always the same) — or `nil` if the identifier
resolves to no spell (or the spell has no icon). `spellIdentifier` is a
spell ID, name, `name(subtext)`, or spell link:

```lua
C_Spell.GetSpellTexture(133)                 -- by ID → "Interface\\Icons\\Spell_Fire_FlameBolt"
C_Spell.GetSpellTexture("Fireball")          -- by name (highest rank you know)
C_Spell.GetSpellTexture("Fireball(Rank 4)")  -- by name + rank subtext
C_Spell.GetSpellTexture(GetSpellLink(133))   -- by link
```

The result is a texture path string, ready to hand straight to
`texture:SetTexture(...)`.

Some spells show your weapon, as in the spellbook:

- **Attack** shows the icon of your main-hand weapon, or of your
  shapeshift form's attack. With nothing in your main hand, or while you
  are disarmed, it shows `Interface\Buttons\Spell-Reset`.
- **Auto Shot** and **Shoot** show the icon of your bow, gun, crossbow or
  wand. With a thrown weapon, no ranged weapon, or while your ranged
  weapon is disarmed, they show their own icon.

`C_Spell.GetSpellInfo` uses the same icon for `iconID` and
`originalIconID`.

A **numeric** identifier resolves any spell in the client's `Spell.dbc`,
whether or not you know it. A **name** resolves only when the spell is in
your (or your pet's) spellbook — with no subtext it picks the highest
rank you know; a `(Rank N)` subtext pins that exact rank. The icon is
always available at once; it never returns a placeholder while loading.

## `C_Spell.GetSpellPowerCost(spellIdentifier)`

Returns an array of the spell's power costs (one entry per power type), or
`nil` if the identifier resolves to no spell or the spell costs nothing.
Before you are in the world it returns `nil`. Same `spellIdentifier` forms as
`GetSpellInfo`.

```lua
if C_Spell.GetSpellPowerCost(spellID) then
    -- the spell has a cost
end
```

```lua
local costs = C_Spell.GetSpellPowerCost(133)   -- Fireball
-- costs[1] = {
--   type            = 0,        -- Enum.PowerType (0 = mana, 1 = rage, 3 = energy, …)
--   name            = "MANA",
--   cost            = 662,      -- resolved for the local player
--   minCost         = 662,
--   costPercent     = 19,       -- % of base mana (0 for flat-cost spells)
--   costPerSec      = 0,        -- per-second cost (channels)
--   requiredAuraID  = 0,
--   hasRequiredAura = false,
-- }
```

The `cost` is your cost: base cost, the percentage of base mana, and talent
and aura modifiers — the number the spell tooltip shows. `costPerSec`
carries the per-second cost of mana-channel spells. A spell has a single
power type, so the array holds one entry; `minCost` equals `cost`,
`requiredAuraID` is always `0` and `hasRequiredAura` always `false`.

## `C_Spell.IsSpellHarmful(spellIdentifier)` / `IsSpellHelpful(spellIdentifier)`

`IsSpellHarmful` returns true when the spell is cast at enemies;
`IsSpellHelpful` returns true when it's cast at allies. Same
`spellIdentifier` forms as `GetSpellInfo`; false for an identifier that
resolves to no spell.

```lua
C_Spell.IsSpellHarmful(133)    -- Fireball → true
C_Spell.IsSpellHelpful(133)    -- → false
C_Spell.IsSpellHelpful(1459)   -- Arcane Intellect → true
```

Unlike the spellbook-slot `IsHarmfulSpell` / `IsHelpfulSpell` globals,
these classify **any** spellID, whether or not you know the spell. The
two aren't strict inverses: utility and geometry-targeted spells (totem
placement, teleports, script effects) can return false for both.

## `C_Spell.IsSelfBuff(spellID)`

Returns true if every aura the spell applies goes on the caster alone:
the spell applies at least one aura, and each of its auras targets the
caster and has no area. The spell's other effects don't count. `false`
for an ID that names no spell. Takes a spell ID only; any other argument
raises the usage error.

```lua
C_Spell.IsSelfBuff(168)     -- Frost Armor → true
C_Spell.IsSelfBuff(1459)    -- Arcane Intellect → false (castable on others)
C_Spell.IsSelfBuff(6673)    -- Battle Shout → false (affects the party)
```

## `CanDualWield()`

Returns true if the player can equip a weapon in the off hand. Tracks the
ability live: learning any dual-wield-granting spell (the trained passive, or
the shaman Enhancement talent) turns it on, and unlearning it — talent reset,
spec switch — turns it off.

```lua
CanDualWield()   -- true on a rogue; false on a mage
```

## `GetSpellBaseCooldown(spell)`

Returns `cooldownMS, gcdMS`: the spell's cooldown and global cooldown in
milliseconds, before talents, items and haste change them. Both are `0`
for a spell with no cooldown. Returns nothing for a spell that does not
exist.

`spell` is one of:

- a spell ID;
- a spellbook slot and book type, as `slot, "spell"` or `slot, "pet"`.
  An invalid slot raises an error;
- a spell name or spell link. A name finds only spells in your or your
  pet's spellbook.

```lua
GetSpellBaseCooldown(1953)   -- 15000, 1500   (Blink)
GetSpellBaseCooldown(871)    -- 300000, 0     (Shield Wall)
GetSpellBaseCooldown(133)    -- 0, 1500       (Fireball)
```

## `C_Spell.GetSpellCooldown(spellIdentifier)` / `GetSpellCooldownDuration(spellIdentifier [, ignoreGCD])`

`C_Spell.GetSpellCooldown` returns a `SpellCooldownInfo` table for the
spell's current cooldown. `C_Spell.GetSpellCooldownDuration` returns the
same cooldown as a [duration object](Duration.md). Both return nothing for
a spell that does not exist. A spell in your pet's spellbook or on its bar
gives the pet's cooldown.

`SpellCooldownInfo`:

| Field | Value |
|---|---|
| `startTime` | when the cooldown started, in `GetTime()` seconds; `0` when no cooldown runs |
| `duration` | the cooldown's length in seconds; `0` when no cooldown runs |
| `isEnabled` | `false` while the cooldown waits to start, for example while Stealth is on |
| `isActive` | `true` when `isEnabled` is `true` and the cooldown has a start and a duration |
| `modRate` | always `1` |
| `activeCategory` | the cooldown category that set this cooldown: the spell's shared category, or `133` for the global cooldown. `nil` when the spell's own cooldown set it, and for an item |
| `timeUntilEndOfStartRecovery` | the seconds left on the cooldown; `nil` when no cooldown runs, and for an item |
| `isOnGCD` | `true` when the cooldown is the global cooldown: `activeCategory` is `133` and at most 1.5 seconds are left. `nil` when `activeCategory` is `nil` |

The duration object has zero length when the cooldown is not active.
When `ignoreGCD` is `true`, it also has zero length while `isOnGCD` is
`true`, so a button shows only real cooldowns.

```lua
local info = C_Spell.GetSpellCooldown(1953) -- Blink
if info.isActive and not info.isOnGCD then
    print(("Blink is ready in %.1f s"):format(info.startTime + info.duration - GetTime()))
end
cooldownFrame:SetCooldownDuration(C_Spell.GetSpellCooldownDuration(1953, true))
```

## `C_Spell.GetTargetSpellID()` / `C_Spell.TargetSpellIsEnchanting()`

`C_Spell.GetTargetSpellID()` returns the spell ID of the spell that waits
for you to choose a target. The target can be of any kind: an item, a unit
or a place on the ground. When no spell waits, it returns `0`.

`C_Spell.TargetSpellIsEnchanting()` returns `true` when the spell that
waits puts an enchantment on an item: an enchant, a weapon oil, a
sharpening stone, a poison, or a spell that adds a socket. It returns
`false` when no spell waits, and when the spell that waits is of a
different kind, for example Disenchant or Pick Lock.

Use them with
[`C_Item.DoesItemMatchTargetEnchantingSpell`](Item.md#c_itemdoesitemmatchtargetenchantingspellitemloc)
and the [`ENCHANT_SPELL_SELECTED`](Events.md#enchant_spell_selected-event)
and [`UPDATE_SPELL_TARGET_ITEM_CONTEXT`](Events.md#update_spell_target_item_context-event)
events to show which items the enchantment can go on.

```lua
-- After you use a Brilliant Mana Oil:
C_Spell.GetTargetSpellID()          -- 25123
C_Spell.TargetSpellIsEnchanting()   -- true
```

## Ground spells at a unit or the cursor

`CastSpellByName`, `CastSpellByID`, `UseItemByName` and `UseInventoryItem`
can put a spell or item that needs a place on the ground there at once, so
you do not click to place the circle. The target argument says where.

**At a unit.** When the target is a unit (`"player"`, `"target"`,
`"focus"`, `"party1"` and so on), the place is the ground under that unit.

- The place is the floor under the unit, also when the unit is in the air
  (up to 20 yards below it).
- When the unit is not near enough for your client to see it, the circle
  stays up for you to click.
- A spell that needs a unit, not a place, is cast at the unit as before.

**At the cursor.** `"cursor"` (any case) as the target puts the spell or item
on the ground under the mouse cursor. Any other spell or item is cast or used
with no target, as when you give no target.

- The place is the ground under the cursor, also when the cursor is
  hidden while you turn the camera with the mouse. Units and interface
  frames under the cursor do not change it.
- When there is no ground under the cursor, the cast stops with
  "You can't do that here".
- A spell that needs a unit or an item, not a place, is cancelled.
- When `spellClampingEnable` is `1` (the default), a place beyond the
  spell's maximum range moves back onto the ground within range. A place
  nearer than the spell's minimum range moves out to it, but only when the
  place is at least `spellClampingMinRange` yards away (1.75 yards when the
  CVar is `0`, the default).

When a circle is already up, a call with a unit or the cursor as the target
cancels it first, so the new spell or item goes to its place, even when it is
the spell that was waiting.

Macros and secure buttons get the same result with the `@unit` and
`@cursor` targets, because they call these functions. `UseAction` does not
place a ground spell, so action buttons still show the circle.

```lua
/cast [@player] Death and Decay
/cast [@focus] Blizzard
/cast [@cursor] Blizzard
/use [@cursor] Saronite Bomb
```

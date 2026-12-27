# Unit

## `UnitClassID(unit)`

Returns the integer class ID (1=Warrior, 2=Paladin, 3=Hunter,
4=Rogue, 5=Priest, 6=Death Knight, 7=Shaman, 8=Mage, 9=Warlock,
11=Druid) for the unit, or `nil` if unresolvable.

```lua
UnitClassID("player")    -- e.g. 2 for paladin
UnitClassID("target")    -- depends on selected target
UnitClassID("partyN")    -- N=1..4
```

`UnitClass(unit)` and `UnitClassBase(unit)` both return
`(localizedName, englishToken)` with no class ID; this call gives the
integer ID so addons can dispatch on it without a token→ID lookup table.

Accepts any standard unit token (`"player"`, `"target"`, `"partyN"`,
`"raidN"`, `"mouseover"`, etc.). For `"player"` specifically, reads
a login-session global rather than the unit descriptor, so it works
even at the first-login window before the player descriptor is
populated.

## `UnitRaceID(unit)`

Returns the integer race ID (1=Human, 2=Orc, 3=Dwarf, 4=Night Elf,
5=Undead, 6=Tauren, 7=Gnome, 8=Troll, 10=Blood Elf, 11=Draenei) for
the unit, or `nil` if unresolvable.

```lua
UnitRaceID("player")    -- e.g. 4 for a night elf
UnitRaceID("target")    -- depends on selected target
UnitRaceID("partyN")    -- N=1..4
```

The race companion to `UnitClassID`, and the additive integer form of
`UnitRace(unit)` (which returns `(localizedName, englishToken)`), so
addons can dispatch on the numeric ID without a token→ID lookup table.

Reads the same `UNIT_FIELD_BYTES_0` field as `UnitClassID`, one byte
over (race instead of class), and takes the same `"player"` login-session
fast path — so it too resolves at the first-login window before the unit
descriptor is populated. Accepts any standard unit token.

## `UnitRaceBase(unit)`

Returns `(raceFile, raceID)` — the locale-independent race token and the
numeric race ID — or `(nil, nil)` if the unit can't be resolved.

```lua
UnitRaceBase("player")   -- e.g. "Orc", 2
UnitRaceBase("target")   -- "Scourge", 5  (undead's file token, not "Undead")
```

`raceFile` is the `ChrRaces.dbc` client-filename token — `"Human"`,
`"Orc"`, `"Dwarf"`, `"NightElf"`, `"Scourge"`, `"Tauren"`, `"Gnome"`,
`"Troll"`, `"BloodElf"`, `"Draenei"` — the same string `UnitRace` returns
as its second value, but locale-independent so it's safe as a table key.
`raceID` matches `UnitRaceID`.

`UnitRace(unit)` returns `(localizedName, raceFile)` with no ID; this call
drops the localized name and pairs the file token with the numeric ID.
Resolves the race the same way `UnitRaceID` does, so it too works at the
first-login window. Accepts any standard unit token.

## `UnitPosition(unit)`

Returns `(positionX, positionY, positionZ, mapID)` — the unit's world
position and map — or `nil, nil, nil, nil` if the unit has no known
position.

```lua
local x, y, z, mapID = UnitPosition("player")
```

Coordinate system:

- `positionX` — north/south axis; larger is further **north**.
- `positionY` — east/west axis; larger is further **west**.
- `positionZ` — altitude (height above the world floor).
- `mapID` — the unit's map ID (e.g. `0` Eastern Kingdoms, `1` Kalimdor,
  `530` Outland, `571` Northrend).

Works for any unit the client can currently see. A party, raid or arena
member who is too far away for that still reads back, from the position
the group roster keeps: whole yards, `positionZ` is `0`, and `mapID` is
the map of the zone they are in — which may not be yours. Returns four
`nil`s for an unresolvable token, an offline group member, or any other
unit the client has no position for. Accepts any standard unit token.

## `UnitDistanceSquared(unit)`

Returns `(distanceSquared, checkedDistance)` — the **squared** distance
in yards from the player to `unit` across the ground (height is ignored),
center-to-center, rounded to a whole number.

```lua
local d, ok = UnitDistanceSquared("target")
if ok then
    print(math.sqrt(d) .. " yards")   -- take the sqrt only when you need the raw distance
end
```

Squared because most callers compare against a threshold
(`d <= range * range`) or rank by nearest — neither needs the square
root. `UnitDistanceSquared("player")` is a legitimate `(0, true)`.

Party, raid and arena members who are far away are measured from the
position the group roster keeps, as in [`UnitPosition`](#unitpositionunit).

`checkedDistance` is `false` — with `distanceSquared` returned as `0` —
when there is no distance to give: an unresolvable token, a unit whose
position the client doesn't know, or a unit on another map. Branch on
`checkedDistance`, not on the number: a real `0` (querying yourself, or
co-located units) is indistinguishable by value from the miss placeholder.
A bad token returns `(0, false)` rather than raising an error.

Accepts any standard unit token (`"player"`, `"target"`, `"partyN"`,
`"mouseover"`, etc.).

## `UnitHealthMissing(unit)`

Returns the unit's missing health — `UnitHealthMax(unit) - UnitHealth(unit)` —
as a number, never negative. `0` at full health, and also `0` for a unit
that can't be read (no such unit, empty-target token).

```lua
UnitHealthMissing("player")   -- 0 at full; e.g. 35 after taking 35 damage
UnitHealthMissing("target")
```

A convenience for healing addons (overheal checks, "missing health" bars) so
you don't call both functions and subtract every frame.

Stays correct for party and raid members even when they aren't near you (out
of visible range) — it reports the same health your group frames show, so the
deficit is right whether or not the unit is on screen. Accepts any standard
unit token.

## `UnitPowerMissing(unit[, powerType[, unmodified]])`

Returns the unit's missing power — `UnitPowerMax(unit, powerType) -
UnitPower(unit, powerType)` — as a number, never negative. The power analog
of `UnitHealthMissing`.

```lua
UnitPowerMissing("player")       -- deficit of your active power bar
UnitPowerMissing("player", 0)    -- mana deficit specifically (e.g. a druid in form)
UnitPowerMissing("target")
```

`powerType` is optional — `0` mana, `1` rage, `2` focus, `3` energy, `4`
happiness, `5` runes, `6` runic power. Omitted, the unit's active power type
is used, same as `UnitPower`/`UnitPowerMax`. `0` at full power, and `0` for a
unit that can't be read. For rage and runic power the result is in displayed
units (0–100), matching `UnitPower`/`UnitPowerMax`; pass `unmodified` as `true`
for the stored value, ten times that.

Works for party and raid members out of visible range (from the roster cache),
like `UnitHealthMissing` — but the roster caches only the member's active power
type, so requesting a different explicit type for an out-of-range member reads
`0`. Accepts any standard unit token.

## `UnitHealthPercent(unit [, usePredicted, curve])`

Returns the unit's health as a part of its maximum health, from `0` to `1`.
The result is a float, so `1/3` comes back as `0.3333333432674408`. A unit
with no maximum health, or one that can't be read, gives `0`.

```lua
UnitHealthPercent("player")    -- e.g. 0.75 at three quarters health

-- color a health bar: red when low, green when high
local curve = C_CurveUtil.CreateColorCurve()
curve:AddPoint(0, CreateColor(1, 0, 0, 1))
curve:AddPoint(1, CreateColor(0, 1, 0, 1))
local color = UnitHealthPercent("target", true, curve)
bar:SetStatusBarColor(color:GetRGB())
```

- `usePredicted` (default `true`) reads the health as `UnitHealth` does,
  which follows the `predictedHealth` CVar. `false` reads the health the
  server last sent.
- With a `curve` (from [`C_CurveUtil`](Curve.md)), returns the curve's value
  at the percent instead: a number, or a new `ColorMixin` for a curve of
  colors.

Like `UnitHealthMissing`, it reads party and raid members who are not near
you from the group roster. A wrong argument raises an error that shows the
usage.

## `UnitPowerPercent(unitToken [, powerType, unmodified, curve])`

Returns the unit's power as a part of its maximum power, from `0` to `1`, as
a float. It gives `0` when the maximum is `0`, and for a unit that can't be
read.

```lua
UnitPowerPercent("player")             -- the active power bar
UnitPowerPercent("player", 0)          -- mana, also in a druid form
UnitPowerPercent("player", nil, false, curve)
```

- `powerType` is the same as for `UnitPowerMissing`. `nil` is the unit's
  active power type. Numbers above `6` give `0`, and a number outside `0` to
  `29` raises an error.
- `unmodified` is the same as for `UnitPowerMissing`. For rage and runic
  power, both sides are in displayed units unless `unmodified` is `true`, so
  the percent can differ a little between the two.
- `curve` works as for `UnitHealthPercent`.

It reads power as `UnitPower` does, and reads party and raid members who are
not near you from the group roster (their active power type only).

## `UnitTokenFromGUID(guid)`

Returns the unit token that currently refers to `guid` — `"player"`,
`"target"`, `"partyN"`, `"raidN"`, `"arenaN"`, `"pet"`, `"focus"`,
`"mouseover"`, etc. — or `nil` if no live unit token maps to it.

```lua
UnitTokenFromGUID(UnitGUID("player"))   -- "player"
UnitTokenFromGUID(UnitGUID("target"))   -- "target" (or "party3"/"raid7"/… if grouped)
```

`guid` is a GUID string as returned by `UnitGUID` (`"0x…"`). A well-formed
GUID that isn't any current unit returns `nil`; a nil or non-string argument
raises a usage error. It returns whatever token the client currently uses to
name that unit, so any unit token the client recognizes resolves here.

## `UnitNameFromGUID(guid)`

Returns `(name, realm)` for the unit or player with that GUID, or `nil` if the
client doesn't know a name for it.

```lua
UnitNameFromGUID(UnitGUID("player"))   -- "Notfunny"
UnitNameFromGUID(UnitGUID("target"))   -- the target's name
```

`guid` is a GUID string (as returned by `UnitGUID`). It resolves any player the
client has cached a name for — group members, plus anyone seen in chat, the
combat log, or `/who` — whether or not they're on screen, and any unit or
creature currently in view. `realm` is `nil` for a same-realm player (so,
everyone on a single-realm server) and for creatures. A GUID the client has no
name for returns `nil`. For a player GUID, that call also asks the server for
the player, so calling again a moment later returns the name.

## `UnitCreatedBySpell(unit)`

Returns the spellID of the spell that summoned this unit — the totem-drop
spell for a totem, the summon spell for a pet, guardian, or wild summon — or
`nil` for anything not summoned by a spell (players, world creatures) and for
an unresolved unit token.

```lua
UnitCreatedBySpell("target")                          -- 8071 (Stoneskin Totem)
C_Spell.GetSpellName(UnitCreatedBySpell("target"))    -- "Stoneskin Totem"
```

Works for any unit in range — anyone's summons, not just your own. Note this
is the *summoning* spell; the spells a totem casts are server-side and never
reach the client.

## `UnitSubName(unit)`

Returns the subtitle the unit's tooltip shows under its name, or `nil`
when it has none.

```lua
UnitSubName("target")  -- "Innkeeper"
UnitSubName("player")  -- nil
```

Returns `nil` for players, for player pets, and for a creature whose
information hasn't arrived from the server yet.

## `UnitOwnerGUID(unit)`

Returns the GUID of the unit's owner: whoever is charming it, or else
whoever summoned it (a pet's, guardian's or totem's caster). Returns
`nil` when the unit has no owner.

```lua
if UnitOwnerGUID("target") == UnitGUID("player") then
    -- the target is your pet, guardian or totem
end
```

Players and ordinary creatures have no owner. A player who is mind
controlled returns the GUID of whoever controls them.

## `UnitCreatureID(unit)`

Returns the unit's creature ID — the NPC ID databases such as Wowhead
list — or `nil`.

```lua
UnitCreatureID("target")  -- 448 for Hogger, nil for a player
UnitCreatureID("pet")     -- your pet's creature ID
```

Returns `nil` for players and for a token that names no unit.

## `UnitCreatureTypeID(unit)`

Returns the ID of the unit's creature type, or `nil`. This is the type
`UnitCreatureType` names, as a number that's the same in every locale.

| ID | Type | ID | Type |
|---|---|---|---|
| `1` | Beast | `7` | Humanoid |
| `2` | Dragonkin | `8` | Critter |
| `3` | Demon | `9` | Mechanical |
| `4` | Elemental | `10` | Not specified |
| `5` | Giant | `11` | Totem |
| `6` | Undead | `12` | Non-combat Pet |
| | | `13` | Gas Cloud |

```lua
if UnitCreatureTypeID("target") == 6 then
    -- the target is Undead
end
```

A shapeshifted unit reports its form's type — a druid in Cat Form is a
Beast. Players report their race's type.

## `UnitHasIncomingResurrection(unit)`

```
hasIncomingResurrection = UnitHasIncomingResurrection(unit)
```

Returns true while somebody casts a resurrection spell at `unit`. Otherwise
it returns false. If `unit` is a released player, the function also includes
casts at the corpse of that player.

```lua
if UnitHasIncomingResurrection("party1") then
    print(UnitName("party1"), "has an incoming resurrection")
end
```

The value changes to true when the cast starts. It changes to false when the
cast stops, for any reason. This includes a completed cast that the target
did not accept yet.

You see a cast only when its caster is near you. If the caster goes out of
range during the cast, the value changes to false.

[`INCOMING_RESURRECT_CHANGED`](Events.md#incoming_resurrect_changed-event) fires at
each change.

## `UnitSpellTargetName(unit)` / `UnitSpellTargetClass(unit)`

```
targetName = UnitSpellTargetName(unit)
classFilename = UnitSpellTargetClass(unit)
```

Return the name and the class filename (for example `"MAGE"`) of the unit
that `unit` casts or channels a spell at. A cast bar can show this target
under the spell name.

Both return nil when:

- `unit` does not cast or channel a spell, as `UnitCastingInfo` and
  `UnitChannelInfo` report it.
- The spell has no unit target: a cast at yourself, at the ground or at an
  object.
- Neither the caster nor the target is controlled by a player. A creature
  that casts at another creature shows no target.

`UnitSpellTargetName` also returns nil when the client does not know the
name of the target. `UnitSpellTargetClass` also returns nil when it does not
know the class.

[`UnitShouldDisplaySpellTargetName`](#unitshoulddisplayspelltargetnameunit--playerisspelltargetunit)
tells you if there is a target to show.

```lua
local name = UnitSpellTargetName("target")
if name then
    local color = RAID_CLASS_COLORS[UnitSpellTargetClass("target") or ""]
    if color then
        castBar.targetText:SetTextColor(color.r, color.g, color.b)
    end
    castBar.targetText:SetText(name)
end
```

## `UnitShouldDisplaySpellTargetName(unit)` / `PlayerIsSpellTarget(unit)`

```
result = UnitShouldDisplaySpellTargetName(unit)
result = PlayerIsSpellTarget(unit)
```

`UnitShouldDisplaySpellTargetName` returns true when `unit` casts or
channels a spell at a unit, and the caster or that target is controlled by a
player. These are the casts for which
[`UnitSpellTargetName`](#unitspelltargetnameunit--unitspelltargetclassunit)
gives a target. Otherwise it returns false.

`PlayerIsSpellTarget` returns true when you are that target. It returns
false when `UnitShouldDisplaySpellTargetName` returns false.

```lua
if PlayerIsSpellTarget("target") then
    print(UnitName("target"), "is casting at you")
end
```

## `notInterruptible` from `UnitCastingInfo(unit)` / `UnitChannelInfo(unit)`

```
name, subText, text, texture, startTime, endTime, isTradeSkill, castID, notInterruptible = UnitCastingInfo(unit)
name, subText, text, texture, startTime, endTime, isTradeSkill, notInterruptible = UnitChannelInfo(unit)
```

`notInterruptible` is true when none of your interrupts or silences can
stop the cast: the spell cannot be silenced, or an aura on the caster makes
it immune. The value is correct for every unit, so a cast bar on a
nameplate, a party frame or a boss frame can show the shield.

- While you know no interrupt or silence, it is false.
- When an aura changes the value during the cast,
  `UNIT_SPELLCAST_NOT_INTERRUPTIBLE` or `UNIT_SPELLCAST_INTERRUPTIBLE` fires
  once for each token that names the unit.
- A mob that is immune to interrupts but has no aura that says so reports
  false.

```lua
local notInterruptible = select(9, UnitCastingInfo("nameplate1"))
castBar.shield:SetShown(notInterruptible)
```

## `UnitGUID("player")`

Returns your GUID from the moment addons start loading, so main-chunk
code and `ADDON_LOADED` handlers can use it.

```lua
local playerGUID = UnitGUID("player")  -- "0x0000000000000042"
```

## `GetPlayerInfoByGUID(guid)`

Returns `localizedClass, englishClass, localizedRace, englishRace, sex, name,
realm` for a player GUID. For a player the client has no data for yet, it
returns nothing and asks the server for them, so calling again a moment later
returns the full set.

```lua
local _, class, _, _, _, name = GetPlayerInfoByGUID(guid)
if not name then
    C_Timer.After(0.5, function() print(GetPlayerInfoByGUID(guid)) end)
end
```

## `UnitThreatPercentageOfLead(unit, mobGUID)`

Returns `unit`'s threat on a mob as a percentage of the highest threat that
any other unit has on that mob. Above `100` means `unit` is ahead of everyone
else, by that margin. Below `100` shows how close `unit` is to catching the
leader.

```lua
local pct = UnitThreatPercentageOfLead("player", "target")
if pct and pct > 90 then
    print("Close to pulling aggro: " .. math.floor(pct) .. "%")
end
```

`mobGUID` is a unit token for the mob, such as `"target"` or a `nameplateN`
token. The result is `0` when `unit` has no threat on the mob, when no other
unit has any, and when the mob is not fighting. Returns `nil` when `mobGUID`
names no unit. Both arguments must be strings, or it raises
`Usage: local result = UnitThreatPercentageOfLead(unit, mobGUID)`.

## `UnitThreatLeadSituation(unit, mobGUID)`

Returns how secure `unit`'s lead on a mob is, on the same `0`–`3` scale as
`UnitThreatSituation`. When `unit` has the most threat on the mob, the
result is the situation of the closest other unit:

| Value | Meaning |
|---|---|
| `0` | Nobody else is near `unit`'s threat |
| `1` | Another unit has more threat than `unit` and is about to pull the mob |
| `3` | `unit` does not have the most threat on the mob |

```lua
local lead = UnitThreatLeadSituation("player", "target")
if lead == 1 then
    print("Someone is about to pull your target")
end
```

`mobGUID` is a unit token for the mob, such as `"target"`. Returns `nil`
when `mobGUID` names no unit, or when the mob has no threat list (it is not
fighting). Both arguments must be strings, or it raises
`Usage: local result = UnitThreatLeadSituation(unit, mobGUID)`.

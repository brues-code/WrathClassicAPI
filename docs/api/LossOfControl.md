# LossOfControl

The effects that take control away from the player: stuns, fears,
silences, roots, disarms, school lockouts after an interrupt, and the
like. Only the player has a list; for any other unit the list is empty.

## `C_LossOfControl.GetActiveLossOfControlDataCount()` / `GetActiveLossOfControlDataCountByUnit(unitToken)`

Returns the number of effects on the player. The `ByUnit` form returns `0`
for a unit that is not the player.

## `C_LossOfControl.GetActiveLossOfControlData(index)` / `GetActiveLossOfControlDataByUnit(unitToken, index)`

Returns a `LossOfControlData` table for the effect at `index`, or `nil`
when there is no effect at that index. Index `1`
(`Constants.LossOfControlConsts.LOSS_OF_CONTROL_ACTIVE_INDEX`) is the
effect to show first.

| Field | Value |
|---|---|
| `locType` | `"POSSESS"`, `"CONFUSE"`, `"CHARM"`, `"FEAR"`, `"STUN"`, `"PACIFY"`, `"ROOT"`, `"SILENCE"`, `"PACIFYSILENCE"`, `"DISARM"` or `"SCHOOL_INTERRUPT"` |
| `spellID` | the spell of the effect; `0` for a school lockout |
| `displayText` | the text to show, for example `"Stunned"` or `"Polymorphed"` |
| `iconTexture` | the spell's icon path; `""` for a school lockout |
| `startTime`, `duration`, `timeRemaining` | in seconds, on the `GetTime()` clock; `nil` for an effect with no timer. `timeRemaining` is `0` when the timer has ended but the effect has not |
| `lockoutSchool` | the locked spell schools of a school lockout, as a school mask; `0` for other effects |
| `priority` | `5` for the effects that take full control, then `4` (`PACIFYSILENCE`), `3` (`PACIFY`, `SILENCE`, `DISARM`), `2` (`SCHOOL_INTERRUPT`) and `1` (`ROOT`) |
| `displayType` | `2` to show on the full screen (`POSSESS`, `CONFUSE`, `CHARM`, `FEAR`, `STUN`), `1` to show as an alert, `0` not to show (`ROOT`) |
| `auraInstanceID` | the aura of the effect; `nil` for a school lockout |

The list order: an effect with display type `2` goes before every effect
with a lower priority, every effect that does not take full control, and
every effect of the same priority that ends sooner. Other effects go at the
end.

A school lockout is known when the server locks more than one spell of the
school.

## `C_LossOfControl.GetActiveLossOfControlDuration(unitToken, index)`

Returns a duration object for the timer of the effect at `index`, or `nil`
when there is no effect at that index.

## `LOSS_OF_CONTROL_ADDED` / `LOSS_OF_CONTROL_UPDATE`

`LOSS_OF_CONTROL_ADDED(unitTarget, effectIndex)` fires when an effect
starts, and when an effect's timer is extended. `effectIndex` is the
effect's index for `GetActiveLossOfControlData`.

`LOSS_OF_CONTROL_UPDATE(unitTarget)` fires once in each frame in which an
effect started, changed or ended.

`unitTarget` is `"player"`. Both events fire to `RegisterUnitEvent` too.

```lua
local frame = CreateFrame("Frame")
frame:RegisterEvent("LOSS_OF_CONTROL_ADDED")
frame:SetScript("OnEvent", function(_, _, unit, index)
    local data = C_LossOfControl.GetActiveLossOfControlData(index)
    print(data.displayText, data.duration)
end)
```

## Loss of control on a spell or action

These functions give the effect that stops the player from casting a
spell, in the shape of a cooldown. An action button can show it as a
cooldown swipe.

| Function | Returns |
|---|---|
| `C_Spell.GetSpellLossOfControlCooldownInfo(spellIdentifier)` | a `SpellLossOfControlInfo` table; `nil` for a spell that does not exist |
| `C_Spell.GetSpellLossOfControlCooldownDuration(spellIdentifier)` | a duration object; a zero duration when no effect with a timer stops the spell; nothing for a spell that does not exist |
| `C_ActionBar.GetActionLossOfControlCooldownInfo(actionID)` | the `SpellLossOfControlInfo` of the spell the action casts; nothing for an action slot outside `1` to `144` |
| `C_ActionBar.GetActionLossOfControlCooldownDuration(actionID)` | the duration object of the spell the action casts |
| `GetSpellLossOfControlCooldown(spell)` | `startTime, duration`; `spell` is a spell ID, a spellbook slot and its book type, or a spell name; nothing when it names no spell |
| `C_Spell.GetSpellLossOfControlCooldown(spellIdentifier)`, `C_ActionBar.GetActionLossOfControlCooldown(actionID)`, `GetActionLossOfControlCooldown(actionID)` | `startTime, duration` of the info |

`SpellLossOfControlInfo`:

| Field | Value |
|---|---|
| `startTime` | when the effect started, in `GetTime()` seconds; `0` when no effect stops the spell |
| `duration` | the effect's duration in seconds; `0` when no effect stops the spell |
| `modRate` | always `1` |
| `isActive` | `true` when an effect with a timer stops the spell |
| `shouldReplaceNormalCooldown` | `true` when the effect ends after the spell's own cooldown, or the spell has no cooldown. Then show the loss-of-control cooldown in place of the normal one |

When more than one effect stops the spell, the one that ends last counts.
An effect with no timer gives a start of now and a duration of `0`.

Which effects stop which spells:

| Effect | Stops |
|---|---|
| `STUN`, `FEAR`, `CONFUSE` | every spell, except spells that can be cast in that state |
| `CHARM`, `POSSESS` | every spell |
| `SILENCE` | spells that a silence stops |
| `PACIFY` | spells that a pacify stops |
| `PACIFYSILENCE` | spells that a silence or a pacify stops |
| `SCHOOL_INTERRUPT` | spells of a locked school |
| `ROOT`, `DISARM` | no spell |

An effect does not stop a spell that removes the effect, for example a
shapeshift that removes a polymorph.

A pet spell on an action button never shows an effect.

```lua
local info = C_ActionBar.GetActionLossOfControlCooldownInfo(1)
if info.isActive then
    button.lossOfControlCooldown:SetCooldown(info.startTime, info.duration)
end
```

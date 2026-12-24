# CombatLog

## `C_CombatLog.GetCurrentEventInfo()` / `CombatLogGetCurrentEventInfo()`

Returns the fields of the combat-log event currently being processed, as multiple
return values. Call it from a `COMBAT_LOG_EVENT_UNFILTERED` handler; the return is
the event that triggered the handler. The two names are the same function.

The leading fields are always present:

```
timestamp, subEvent, hideCaster, sourceGUID, sourceName, sourceFlags, sourceRaidFlags,
destGUID, destName, destFlags, destRaidFlags
```

followed by the values specific to `subEvent`. For `SPELL_*` sub-events the next
three are `spellID, spellName, spellSchool`; `SWING_*` sub-events add none before
their own values. `sourceName` / `destName` are `nil` when the event has no such
unit, and `UNKNOWNOBJECT` ("Unknown") when the unit's name isn't known (see
[Combat-log events wait at most 2 seconds for names](#combat-log-events-wait-at-most-2-seconds-for-names)).

- `hideCaster` is always `false`.
- `sourceRaidFlags` / `destRaidFlags` hold the unit's raid target icon:
  `0x01` for star (icon 1) up to `0x80` for skull (icon 8), or `0` for none.
  `sourceFlags` / `destFlags` also still carry it, as `0x00100000` up to
  `0x08000000`.

The `COMBAT_LOG_EVENT_UNFILTERED` event's own arguments are in the same order
without `hideCaster`, `sourceRaidFlags` and `destRaidFlags`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("COMBAT_LOG_EVENT_UNFILTERED")
f:SetScript("OnEvent", function()
    local timestamp, subEvent, _, sourceGUID, sourceName, sourceFlags, _,
          destGUID, destName, destFlags = C_CombatLog.GetCurrentEventInfo()
    print(subEvent, sourceName, "->", destName)
end)
```

## Combat-log events wait at most 2 seconds for names

`COMBAT_LOG_EVENT` and `COMBAT_LOG_EVENT_UNFILTERED` fire for every combat-log
event, in the order the events happened. When an event names a unit that the
client doesn't know yet, the event waits while the client asks the server for
the name. The same applies to the item name in `ENCHANT_APPLIED`,
`ENCHANT_REMOVED` and `SPELL_DURABILITY_DAMAGE`. The event waits no more than
2 seconds after it happened.

If the name hasn't come by then, the event fires with `UNKNOWNOBJECT`
("Unknown") as that name. Its GUID and flags are correct. Events behind it fire
in order right after it. The next event that names the same unit asks the
server again, so later events get the real name when the server answers.

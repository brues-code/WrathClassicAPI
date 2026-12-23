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
their own values. `sourceName` / `destName` are `nil` when the unit isn't known.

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

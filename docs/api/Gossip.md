# Gossip

Table-shaped access to the open gossip window and to a quest giver's
greeting panel ("Current Quests / Available Quests"). The getters return
empty results when neither window is open. The selectors do nothing then.

A bad argument raises the call's usage error, for example
`bad argument #1 to 'SelectOption' (Usage: C_GossipInfo.SelectOption(optionID [, text, confirmed]))`.

## `C_GossipInfo.GetText()`

Returns the NPC's greeting text, or `""` when no gossip or greeting
window is open.

## `C_GossipInfo.GetOptions()`

Returns an array of `GossipOptionUIInfo` tables in display order:

| Field | Type | Notes |
|-------|------|-------|
| `gossipOptionID` | number | The option's ID. `SelectOption` takes it. |
| `name` | string | Option text. |
| `icon` | string | Texture path of the option's gossip-type icon, for example `Interface\GossipFrame\vendorGossipIcon`. Pass it to `SetTexture`. |
| `status` | number | An [`Enum.GossipOptionStatus`](#enumgossipoptionstatus) value. Always `Available` (0). |
| `flags` | number | [`Enum.GossipOptionRecFlags`](#enumgossipoptionrecflags) bits. Always `0`. |
| `selectOptionWhenOnlyOption` | boolean | `true` for a non-gossip option (vendor, trainer, taxi, ...). When it is the only entry in the window and `ForceGossip` returns `false`, the window can take it without showing itself. |
| `orderIndex` | number | 1-based display position. `SelectOptionByIndex` takes it, and it is the first argument of `GOSSIP_CONFIRM` and `GOSSIP_ENTER_CODE`. |
| `moneyCost` | number | Copper the option charges; `0` for a free option. |

## `C_GossipInfo.ForceGossip()`

Returns `true` when the gossip NPC keeps its window open even if the only
entry is a single non-gossip option. Returns `false` when no gossip window
is open.

```lua
local options = C_GossipInfo.GetOptions()
if #options == 1 and C_GossipInfo.GetNumAvailableQuests() == 0
        and C_GossipInfo.GetNumActiveQuests() == 0
        and not C_GossipInfo.ForceGossip()
        and options[1].selectOptionWhenOnlyOption then
    C_GossipInfo.SelectOptionByIndex(options[1].orderIndex)
end
```

## `C_GossipInfo.GetAvailableQuests()` / `GetActiveQuests()`

Return arrays of `GossipQuestUIInfo` tables. `GetAvailableQuests` lists
the quests the NPC offers. `GetActiveQuests` lists the quests in your log
that the NPC takes. Fields:

| Field | Type | Notes |
|-------|------|-------|
| `questID` | number | |
| `title` | string | |
| `questLevel` | number | |
| `isTrivial` | boolean | `true` for a grey (low-level) quest. |
| `frequency` | number | `Enum.QuestFrequency`: `Default` (0), `Daily` (1) or `Weekly` (2). |
| `repeatable` | boolean | `true` for a repeatable quest. |
| `isComplete` | boolean | Active quests only. `true` when the quest is ready to turn in. Same test as `C_QuestLog.ReadyForTurnIn`. |
| `isLegendary` | boolean | Always `false`. |
| `isIgnored` | boolean | Always `false`. |
| `isImportant` | boolean | Always `false`. |
| `isMeta` | boolean | Always `false`. |
| `questInfoID` | number | Always `0`. |

## `C_GossipInfo.GetNumOptions()` / `GetNumAvailableQuests()` / `GetNumActiveQuests()`

Return the number of entries that `GetOptions`, `GetAvailableQuests` and
`GetActiveQuests` would return.

## `C_GossipInfo.SelectOption(optionID [, text, confirmed])`

Selects the option whose `gossipOptionID` is `optionID`.

- `text` is the code for an option that asks for one. Without it, the
  call fires `GOSSIP_ENTER_CODE` and selects nothing.
- `confirmed` answers an option's confirm popup. Without a true value, an
  option that has a popup fires `GOSSIP_CONFIRM` and selects nothing.
- An option that costs more copper than you have shows the "not enough
  money" error.

The call does nothing when the ID is not in the current option list.

`GOSSIP_CONFIRM` and `GOSSIP_ENTER_CODE` pass the option's `orderIndex`,
not its `gossipOptionID`. To complete the popup, pass that value to
`SelectOptionByIndex`:

```lua
f:RegisterEvent("GOSSIP_CONFIRM")
f:SetScript("OnEvent", function(self, event, orderIndex, text, cost)
    C_GossipInfo.SelectOptionByIndex(orderIndex, "", true)
end)
```

## `C_GossipInfo.SelectOptionByIndex(orderIndex [, text, confirmed])`

Selects the option at the 1-based display position `orderIndex` (the
`orderIndex` field of `GetOptions`). `text` and `confirmed` work as in
`SelectOption`.

## `C_GossipInfo.SelectAvailableQuest(questID)` / `SelectActiveQuest(questID)`

Opens the offered quest, or the turn-in of the active quest, whose ID is
`questID`. Does nothing when the quest is not in that list.

## `C_GossipInfo.CloseGossip()`

Closes the gossip window, as clicking its close button does.

## `Enum.GossipOptionStatus`

| Value | Field | Meaning |
|------:|-------|---------|
| `0` | `Available` | The option can be selected. |
| `1` | `Unavailable` | The option cannot be selected now. |
| `2` | `Locked` | The option is locked. |
| `3` | `AlreadyComplete` | The option was already done. |

## `Enum.GossipOptionRecFlags`

Bits of an option's `flags`.

| Value | Field | Meaning |
|------:|-------|---------|
| `1` | `QuestLabelPrepend` | Show the quest label before the option text. |
| `2` | `HideOptionIDFromClient` | The option has no `gossipOptionID`. |
| `4` | `PlayMovieLabelPrepend` | Show the play-movie label before the option text. |

# QuestLog

Quest calls keyed by questID. Two kinds:

* **Quest log** (`GetQuestIDForLogIndex`, `ReadyForTurnIn`,
  `GetQuestLogIndexByID`, `IsQuestComplete`, `IsOnQuest`,
  `IsUnitOnQuestByQuestID`, `GetMaxNumQuests`) read the quests in your
  quest log, or a party member's.
* **Quest data** (`GetTitleForQuestID`, `RequestLoadQuestByID`,
  `HaveQuestData`, `GetQuestInfo`, `GetQuestObjectives`,
  `GetQuestTagInfo`, `CanAbandonQuest`, `ShouldShowQuestRewards`,
  `GetQuestLogRewardXP`, the `C_QuestInfoSystem` reward calls) read a
  quest's details, which the client keeps for any quest it has seen, even
  one not in your log. The client asks the server for a quest it has not
  seen; the details arrive a moment later.

## `C_QuestLog.GetQuestIDForLogIndex(questLogIndex)`

Returns the `questID` for the given 1-based slot in the player's
quest log, or `nil` if the slot is empty / out of range / a category
header.

```lua
for i = 1, GetNumQuestLogEntries() do
    local id = C_QuestLog.GetQuestIDForLogIndex(i)
    if id then
        print(i, id, GetQuestLogTitle(i))
    end
end
```

The quest log alternates real quests with category-header rows
("Elwynn Forest", "Westfall", ...). Headers return `nil` to match
retail semantics — modern callers walk by index and skip whatever
the index getter rejects, instead of having to inspect the
`isHeader` return from `GetQuestLogTitle` directly.

An index can change whenever the quest log changes (a quest added,
removed or re-sorted). Keep the questID, not the index, if you need a
lasting reference.

## `C_QuestLog.ReadyForTurnIn(questID)`

Returns `true` iff `questID` is in the player's quest log AND ready
to be handed in to a turn-in NPC.

```lua
C_QuestLog.ReadyForTurnIn(70)    -- true if "Hare Today, Gone Tomorrow" is complete
C_QuestLog.ReadyForTurnIn(99999) -- false for quests not in the log
```

A quest is ready when its objectives are met, or when it has none
(a "talk to NPC X" quest). This is the same test the quest giver uses
when it marks an active quest as complete. The quest's data must be
loaded; for a quest in your log it almost always is.

Returns `false` for a quest that is not in your log, still in progress,
failed or expired. A missing or non-number `questID` raises the usage
error.

## `GetQuestLogIndexByID(questID)`

Returns the quest log index of the quest: the index `GetQuestLogTitle`
and the other quest log calls take, counting the header rows. Returns `0`
when the quest is not in your log.

```lua
local index = GetQuestLogIndexByID(70)
if index > 0 then
    SelectQuestLogEntry(index)
end
```

The index changes when the quest log changes. A missing or non-number
`questID` raises `Usage: GetQuestLogIndexByID(questID)`.

## `C_QuestLog.IsOnQuest(questID)`

Returns `true` when the quest is in your quest log, whether it is in
progress, complete or failed.

```lua
if not C_QuestLog.IsOnQuest(70) then
    print("pick up Hare Today, Gone Tomorrow")
end
```

A missing `questID`, or one that is not a number from -2147483648 to
2147483647, raises
`Usage: local isOnQuest = C_QuestLog.IsOnQuest(questID)`.

## `SetSuperTrackedQuestID([questID])` / `GetSuperTrackedQuestID()`

The super-tracked quest is the one quest your UI follows most closely,
for example with an arrow or a highlight in the watch frame.
`SetSuperTrackedQuestID` sets it to `questID`; without a number, to the
quest selected in the quest log. A quest that is not in your log sets it
to `0`, which means none. When it changes,
[`SUPER_TRACKED_QUEST_CHANGED`](Events.md#super_tracked_quest_changed-event)
fires.

`GetSuperTrackedQuestID` returns it, `0` for none. It stays through a
`/reload`; logging in clears it. Removing the quest from your log does
not.

```lua
SetSuperTrackedQuestID(70)
print(GetSuperTrackedQuestID()) -- 70 while it is in your log
```

## `C_QuestLog.GetMaxNumQuests()` / `C_QuestLog.GetMaxNumQuestsCanAccept()`

Both return `25`, the number of quests your quest log holds.

```lua
local _, numQuests = GetNumQuestLogEntries()
print(("%d of %d quests"):format(numQuests, C_QuestLog.GetMaxNumQuests()))
```

## `IsQuestComplete(questID)`

Returns `true` when the quest is in your log and you can hand it in:
its objectives are done, or it has none. Returns `false` for a quest
that is not in your log, still in progress, failed or expired. It gives
the same answer as `C_QuestLog.ReadyForTurnIn`.

A missing or non-number `questID` raises `Usage: IsQuestComplete(questID`.

## `IsUnitOnQuestByQuestID(questID, unit)`

Returns `true` when `unit` has the quest in its quest log. `unit` can be
`"player"` or a party member near enough for you to see; any other unit
returns `false`.

```lua
if IsUnitOnQuestByQuestID(70, "party1") then
    print(UnitName("party1") .. " is on it too")
end
```

`questID` must be a number and `unit` a string, else the call raises
`Usage: IsUnitOnQuestByQuestID(questID, "unit")`.

## `C_QuestLog.GetTitleForQuestID(questID)`

Returns the locale-applied quest title from the engine's quest
static-info cache, or `nil` if the cache hasn't loaded the record yet.

```lua
C_QuestLog.GetTitleForQuestID(70)    -- "Hare Today, Gone Tomorrow" (if cached)
C_QuestLog.GetTitleForQuestID(99999) -- nil for unknown / uncached
```

Title-only getter — doesn't auto-warm the cache. For quests that
might not be cached yet (because the player has never visited the
giver and the title hasn't come up via tooltip / chatlink), pair
this with `C_QuestLog.RequestLoadQuestByID(questID)` and listen for
[`QUEST_DATA_LOAD_RESULT`](Events.md#quest_data_load_result-event).

Cache state is independent of the player's active quest log —
quests the player has never seen can still resolve once their
`SMSG_QUEST_QUERY_RESPONSE` has been processed (e.g. after a
hyperlink hover, a chat-link click, or our explicit request path).

## `C_QuestLog.RequestLoadQuestByID(questID)`

Kicks off a `CMSG_QUEST_QUERY` for `questID` if its data isn't
already cached, then fires
[`QUEST_DATA_LOAD_RESULT(questID, success)`](Events.md#quest_data_load_result-event)
when the response arrives (or immediately, if it was already
cached). A request made at login or during a loading screen is
sent when the player enters the world, so the event still fires.

```lua
local function ReadyTitle(questID, callback)
    if C_QuestLog.GetTitleForQuestID(questID) then
        callback(C_QuestLog.GetTitleForQuestID(questID))
        return
    end
    local f = CreateFrame("Frame")
    f:RegisterEvent("QUEST_DATA_LOAD_RESULT")
    f:SetScript("OnEvent", function(_, _, id, success)
        if id == questID then
            f:UnregisterAllEvents()
            callback(success and C_QuestLog.GetTitleForQuestID(id) or nil)
        end
    end)
    C_QuestLog.RequestLoadQuestByID(questID)
end
```

Returns nothing — same as modern WoW. The completion event is the
contract.

## `HaveQuestData(questID)`

Returns `true` when the client has the quest's details. When it does
not, it returns `false` and asks the server for them; `QUEST_LOG_UPDATE`
fires when they arrive, and from then on it returns `true`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_LOG_UPDATE")
f:SetScript("OnEvent", function()
    if HaveQuestData(12000) then
        f:UnregisterAllEvents()
        print(GetQuestTagInfo(12000))
    end
end)
HaveQuestData(12000)
```

A `questID` of 0 or below returns `false` and asks for nothing. A missing
or non-number `questID` raises `Usage: HaveQuestData(questID`.

## `C_QuestLog.GetQuestInfo(questID)`

Returns the quest's title, for any quest, in your log or not. Returns
`nil` when the client does not have the quest's details yet; it then
asks the server for them, and `QUEST_LOG_UPDATE` fires when they arrive
(see `HaveQuestData`).

```lua
print(C_QuestLog.GetQuestInfo(70)) -- "Hare Today, Gone Tomorrow"
```

A missing or non-number `questID` raises
`Usage: local title = C_QuestLog.GetQuestInfo(questID)`.

## `C_QuestLog.GetQuestObjectives(questID)`

Returns an array with a table per objective of the quest, in the order
the quest log lists them:

| Field | Type | |
|---|---|---|
| `text` | string | The objective as the quest log shows it, e.g. `"Kobold Vermin slain: 3/10"` |
| `type` | string | `"monster"`, `"object"`, `"item"`, `"player"` (players to kill), `"reputation"`, `"event"` (something to do, like exploring a place), or `"log"` (the quest's objective text, once everything is done) |
| `finished` | bool | The objective is done |
| `numFulfilled` | number | How many you have: kills, or the items you carry (bank included, at most `numRequired`). For an `event`, `reputation` or `log` objective, 1 when done, else 0 |
| `numRequired` | number | How many the objective needs; 1 for an `event`, `reputation` or `log` objective |

```lua
for _, objective in ipairs(C_QuestLog.GetQuestObjectives(questID) or {}) do
    print(objective.text, objective.finished and "done" or "")
end
```

For a quest that is not in your log the progress is 0 and nothing is
finished. A quest with nothing to do but talk to someone gives an empty
array. Returns `nil` when the client does
not have the quest's details yet; it then asks the server for them, and
`QUEST_LOG_UPDATE` fires when they arrive. A creature, object or item
name the client has not seen shows as a space until its name arrives;
`QUEST_LOG_UPDATE` fires then too.

A missing or non-number `questID` raises
`Usage: local objectives = C_QuestLog.GetQuestObjectives(questID)`.

## `GetQuestTagInfo(questID)`

Returns the quest's tag, the label quests like group, dungeon and raid
quests carry:

| Return | Type | |
|---|---|---|
| `tagID` | number | `Enum.QuestTag`: `Group` (1), `PvP` (41), `Raid` (62), `Dungeon` (81), `Legendary` (83), `Heroic` (85), `Raid10` (88), `Raid25` (89); or a tag the enum leaves out: Life (21), World Event (82), Escort (84) |
| `tagName` | string | The tag's name, as `GetQuestLogTitle` gives it: `"Group"`, `"Dungeon"`, `"Raid (10)"`, ... |

Returns nothing for a quest with no tag, and for a quest whose details
the client does not have yet. Like `HaveQuestData`, it then asks the
server for them, and `QUEST_LOG_UPDATE` fires when they arrive. It works
for any quest, not only the ones in your log.

```lua
local tagID, tagName = GetQuestTagInfo(questID)
if tagID == Enum.QuestTag.Dungeon then
    print("dungeon quest: " .. tagName)
end
```

A missing or non-number `questID` raises `Usage: GetQuestTagInfo(questID)`.

## `Enum.QuestTag`

| Name | Value |
|---|---|
| `Group` | 1 |
| `PvP` | 41 |
| `Raid` | 62 |
| `Dungeon` | 81 |
| `Legendary` | 83 |
| `Heroic` | 85 |
| `Raid10` | 88 |
| `Raid25` | 89 |
| `Scenario` | 98 |
| `Account` | 102 |
| `Delve` | 288 |

`Enum.QuestTagMeta` holds `NumValues` (11), `MinValue` (1) and
`MaxValue` (288).

## `CanAbandonQuest(questID)`

Returns `true` when you could abandon the quest. Every quest can be
abandoned once the client has its details; until then (see
`HaveQuestData`) it returns `false` and asks the server for them. A
`questID` of 0 or below returns `false`.

A missing or non-number `questID` raises `Usage: CanAbandonQuest(questID)`.

## `C_QuestLog.ShouldShowQuestRewards(questID)`

Returns `true` unless the quest hides its rewards until you hand it in.
Returns `false` when the client does not have the quest's details yet; it
then asks the server for them (see `HaveQuestData`).

A missing or non-number `questID` raises
`Usage: local shouldShow = C_QuestLog.ShouldShowQuestRewards(questID)`.

## `GetQuestLogRewardXP([questID])`

Returns the experience you get for handing in the quest, at your current
level. Without a number it is the quest selected in the quest log. With
`questID` it is any quest, in your log or not.

```lua
print(GetQuestLogRewardXP(70)) -- Hare Today, Gone Tomorrow
print(GetQuestLogRewardXP())   -- the selected quest
```

The amount includes your auras that raise quest experience. Recruit-a-Friend
triples it for each linked friend in your party within 100 yards, while you
are below level 60. When the quest has a level, it counts only if the quest
is not grey for you or the friend, and both of you have the level the quest
needs. At the maximum level it is `0`.

For a `questID` whose details the client does not have yet, it returns `0`
and asks the server for them; `QUEST_LOG_UPDATE` fires when they arrive (see
`HaveQuestData`). A `questID` of 0 or below returns `0`.

## `C_QuestLog.IsQuestFromContentPush(questID)`

Always returns `false`: no quest comes from a content push.

A missing or non-number `questID` raises
`Usage: local isFromContentPush = C_QuestLog.IsQuestFromContentPush(questID)`.

## `Enum.QuestFrequency`

| Name | Value |
|---|---|
| `Default` | 0 |
| `Daily` | 1 |
| `Weekly` | 2 |
| `ResetByScheduler` | 3 |

`Enum.QuestFrequencyMeta` holds `NumValues` (4), `MinValue` (0) and
`MaxValue` (3).

## `GetQuestID()`

Returns the questID of the quest the quest giver window shows: the quest
you are offered, the one you are handing in, or the one whose rewards
you are picking. Use it in `QUEST_DETAIL`, `QUEST_PROGRESS` and
`QUEST_COMPLETE` handlers.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("QUEST_DETAIL")
f:SetScript("OnEvent", function()
    print("offered quest " .. GetQuestID() .. ": " .. GetTitleText())
end)
```

After the window closes it still returns the last quest. It is `0` until
a quest giver has shown you a quest.

## `C_QuestLog.IsQuestFlaggedCompleted(questID)`

Returns `true` if you have completed the quest, else `false`. The answer
comes at once, with no request or event to wait for. A quest counts as
completed as soon as the server confirms your turn-in. Whether daily and
repeatable quests you have turned in count is up to the server.

The client gets your completed quests from the server shortly after you
log in, after `PLAYER_LOGIN` has fired. Until they arrive, every quest
returns `false`. When they arrive, `QUEST_QUERY_COMPLETE` fires, and from
then on the stock `GetQuestsCompleted` returns the same quests. Code that
runs at login should wait for `QUEST_QUERY_COMPLETE`.

A missing or non-number `questID` raises a usage error.

```lua
if not C_QuestLog.IsQuestFlaggedCompleted(70) then
    print("Hare Today, Gone Tomorrow is still to do")
end
```

## `C_QuestLog.GetAllCompletedQuestIDs()`

Returns an array of the questIDs of every quest you have completed, in
ascending order. It follows the same rules as
`C_QuestLog.IsQuestFlaggedCompleted`, and is empty until your completed
quests arrive after login.

```lua
local done = C_QuestLog.GetAllCompletedQuestIDs()
print(#done .. " quests completed")
```

## `C_QuestInfoSystem.GetQuestRewardSpells([questID])`

Returns an array of the spells the quest rewards: the spell its reward
panel shows. Every quest has at most one, so the array has one spellID or
none. Without `questID` it is the quest selected in the quest log.

It reads the quest's details (see `HaveQuestData`; it asks the server for
them when the client does not have them). Until they arrive, the quest
giver window's quest (see `GetQuestID`) still gives the window's reward
spell; any other quest returns `nil`.

```lua
for _, spellID in ipairs(C_QuestInfoSystem.GetQuestRewardSpells(questID) or {}) do
    local info = C_QuestInfoSystem.GetQuestRewardSpellInfo(questID, spellID)
    print(info.name, info.isSpellLearned and "(learned)" or "")
end
```

A `questID` that is not a number raises
`Usage: local spellIDs = C_QuestInfoSystem.GetQuestRewardSpells([questID])`.

## `C_QuestInfoSystem.HasQuestRewardSpells([questID])`

Returns `true` when `GetQuestRewardSpells` would list a spell.

## `C_QuestInfoSystem.GetQuestRewardSpellInfo([questID], spellID)`

Returns a table about one of the quest's reward spells, or `nil` when
`spellID` is not one of them:

| Field | Type | |
|---|---|---|
| `texture` | string | The spell's icon |
| `name` | string | The spell's name |
| `isTradeskill` | bool | The spell is a profession spell |
| `isSpellLearned` | bool | Handing the quest in teaches you the spell, rather than casting it on you |
| `genericUnlock` | bool | Handing the quest in completes another quest |
| `hideSpellLearnText` | bool | Always `false` |
| `isBoostSpell` | bool | Always `false` |
| `type` | number | `Enum.QuestCompleteSpellType`; always `LegacyBehavior` (0) |

```lua
local info = C_QuestInfoSystem.GetQuestRewardSpellInfo(1652, 5502)
print(info.name, info.isSpellLearned) -- "Sense Undead", true
```

`spellID` must be a number, else the call raises
`Usage: local info = C_QuestInfoSystem.GetQuestRewardSpellInfo([questID], spellID)`.
Pass `nil` as `questID` for the quest selected in the quest log.

## `C_QuestInfoSystem.HasQuestRewardCurrencies([questID])`

Always returns `false`: no quest rewards a currency.

## `C_QuestInfoSystem.GetQuestHasShortExpirationWarning([questID])` / `C_QuestInfoSystem.GetQuestShouldToastCompletion([questID])`

Both always return `false`: no quest has a short expiration warning or a
completion toast.

## `Enum.QuestCompleteSpellType`

| Name | Value |
|---|---|
| `LegacyBehavior` | 0 |
| `Follower` | 1 |
| `Tradeskill` | 2 |
| `Ability` | 3 |
| `Aura` | 4 |
| `Spell` | 5 |
| `Unlock` | 6 |
| `Companion` | 7 |
| `QuestlineUnlock` | 8 |
| `QuestlineReward` | 9 |
| `QuestlineUnlockPart` | 10 |
| `PossibleReward` | 11 |

`Enum.QuestCompleteSpellTypeMeta` holds `NumValues` (12), `MinValue` (0)
and `MaxValue` (11).

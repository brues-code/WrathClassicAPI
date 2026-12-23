# QuestLog

A mix of modern accessors. Two flavors:

* **Active-log** (`GetQuestIDForLogIndex`, `ReadyForTurnIn`) read the
  player's current quest log array — the same data 3.3.5's
  `GetQuestLogTitle(index)` exposes, but reshaped to match retail's
  questID-keyed surface.
* **Static-info** (`GetTitleForQuestID`, `RequestLoadQuestByID`) read
  the `questcache.wdb` store keyed by questID; works for any quest
  the engine has seen, even ones not in the player's log. Pair them:
  call `RequestLoadQuestByID` when you want a quest, listen for
  `QUEST_DATA_LOAD_RESULT`, then read with `GetTitleForQuestID` once
  the event fires.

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

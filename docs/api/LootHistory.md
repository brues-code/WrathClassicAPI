# LootHistory

The history of group-loot rolls while you are in a party or raid. Each
item that a roll starts on is added at index `1`, so the indexes of the
older items move up by one. Each item has a list of the players in your
group when the roll started.

The history keeps at least `numItemsToSave` items. An item past that
number is removed when it is older than `secondsToSave` (see
[`SetExpiration`](#c_loothistorysetexpirationnumitemstosave-secondstosave--getexpiration)).
The history is cleared when you log out.

The `LOOT_ROLL_TYPE_PASS` (`0`), `LOOT_ROLL_TYPE_NEED` (`1`),
`LOOT_ROLL_TYPE_GREED` (`2`) and `LOOT_ROLL_TYPE_DISENCHANT` (`3`)
globals name the roll types.

## `C_LootHistory.GetNumItems()`

Returns the number of items in the history.

## `C_LootHistory.GetItem(itemIdx)`

Returns `rollID, itemLink, numPlayers, isDone, winnerIdx, isMasterLoot,
isCurrency` for the item at `itemIdx`, or nothing when there is no item at
that index.

| Value | Meaning |
|---|---|
| `rollID` | the roll's ID, the same ID that `START_LOOT_ROLL` gives. Unlike `itemIdx`, it does not change |
| `itemLink` | the item's link |
| `numPlayers` | the number of players in the item's list |
| `isDone` | `true` when the item has a winner, or when all players passed |
| `winnerIdx` | the winner's index in the player list; `nil` while the roll is open and when all players passed |
| `isMasterLoot` | always `false` |
| `isCurrency` | always `false` |

## `C_LootHistory.GetPlayerInfo(itemIdx, playerIdx)`

Returns `name, class, rollType, roll, isWinner, isMe` for a player in the
item's list, or nothing when either index is out of range.

| Value | Meaning |
|---|---|
| `name` | the player's name, as `Name-Realm` for a player from a different realm. `nil` when the client does not know the player yet |
| `class` | the class token, for example `"PRIEST"`; `nil` when `name` is `nil` |
| `rollType` | a `LOOT_ROLL_TYPE_*` value. `nil` while the roll is open and the player has not selected; `LOOT_ROLL_TYPE_PASS` for that player after the roll ends |
| `roll` | the dice result, from `1` to `100`; `nil` while the roll is open and for a player with no dice result |
| `isWinner` | `true` for the winner |
| `isMe` | `true` for you |

When the roll ends, the list is sorted: the winner first, then need,
greed, then pass and disenchant, then the higher dice result.

## `C_LootHistory.SetExpiration(numItemsToSave, secondsToSave)` / `GetExpiration()`

`SetExpiration` sets how many items the history keeps, and for how long it
keeps the items past that number. It removes the items that are now too
old. `GetExpiration` returns the two values. The defaults are `10` items
and `600` seconds.

## `C_LootHistory.CanMasterLoot(itemIdx, playerIdx)` / `GiveMasterLoot(itemIdx, playerIdx)`

No item in the history is master loot, so `CanMasterLoot` returns nothing
and `GiveMasterLoot` does nothing.

## `LOOT_HISTORY_*` events

| Event | Payload | When |
|---|---|---|
| `LOOT_HISTORY_FULL_UPDATE` | *(none)* | An item was added to the history, or old items were removed. Every index can be different: read the full history again |
| `LOOT_HISTORY_ROLL_CHANGED` | `historyIndex, playerIndex` | A player selected need, greed, disenchant or pass, or rolled the dice |
| `LOOT_HISTORY_ROLL_COMPLETE` | *(none)* | An item has a winner, or all players passed. The item's player list is now sorted |
| `LOOT_HISTORY_AUTO_SHOW` | `rollID, isMasterLoot` | A roll started on an item that binds when picked up. `isMasterLoot` is always `false` |

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("LOOT_HISTORY_ROLL_COMPLETE")
f:SetScript("OnEvent", function()
    for i = 1, C_LootHistory.GetNumItems() do
        local _, itemLink, _, isDone, winnerIdx = C_LootHistory.GetItem(i)
        if isDone and winnerIdx then
            print(itemLink, "->", (C_LootHistory.GetPlayerInfo(i, winnerIdx)))
        end
    end
end)
```

# Events

## `C_EventUtils.IsEventValid(eventName)`

Returns `true` if `eventName` names an event a frame can register for
(`frame:RegisterEvent(eventName)` would succeed), and `false` for an
unknown or empty name. A non-string argument raises the usage error.

```lua
C_EventUtils.IsEventValid("PLAYER_LOGIN")           -- true
C_EventUtils.IsEventValid("GET_ITEM_INFO_RECEIVED") -- true
C_EventUtils.IsEventValid("NOT_A_REAL_EVENT")       -- false
```

It covers every game event and every event WrathClassicAPI adds.

## `Frame:RegisterUnitEvent(event, unit1 [, unit2, ...])`

Registers the frame for `event`, but only delivers it when the event's
first argument is one of the given unit tokens. Returns `true` when the
registration changed, and `false` when the frame already had this exact
registration or the event does not exist.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_HEALTH", "player", "target")
f:SetScript("OnEvent", function(self, event, unit)
    print(event, unit)  -- only "player" or "target"
end)
```

- Up to four units are read. Reading stops at the first argument that
  is not a string. With no unit, this is a plain `RegisterEvent`.
- Unit tokens compare case-insensitively.
- Events whose first argument isn't a string are delivered unfiltered.
- The last registration wins. `RegisterUnitEvent` replaces the units of
  an earlier registration, or adds them to an unfiltered one.
  `RegisterEvent` removes the units, so the frame gets the event for
  every unit.
- `UnregisterEvent` and `UnregisterAllEvents` remove the filter.

## `Frame:IsEventRegistered(event)`

Returns `true` if the frame is registered for `event`, else `false`.
For a `RegisterUnitEvent` registration, the units follow, in lower case
and in the order they were given. Otherwise the second return is `nil`.

```lua
f:RegisterUnitEvent("UNIT_HEALTH", "player", "target")
f:IsEventRegistered("UNIT_HEALTH")  -- true, "player", "target"
f:RegisterEvent("PLAYER_LOGIN")
f:IsEventRegistered("PLAYER_LOGIN") -- true, nil
f:IsEventRegistered("UNIT_MANA")    -- false, nil
```

## `ADDONS_UNLOADING` event

Payload: `closingClient`

Fires when the interface unloads: on a `/reload`, when you log out, when
the connection to the server is lost, and when the game closes. It fires
right before `PLAYER_LOGOUT`, before the game saves the SavedVariables, so
a handler can still change them.

`closingClient` is `true` when the game closes, for example after `/quit`
or `ForceQuit()`. It is `false` for a `/reload`, a logout to the character
screen, and a lost connection.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("ADDONS_UNLOADING")
f:SetScript("OnEvent", function(self, event, closingClient)
    MyAddonDB.lastExit = closingClient and "quit" or "reload or logout"
end)
```

## `BAG_UPDATE_DELAYED` event

Payload: *(none)*

Fires once at the end of any frame in which one or more `BAG_UPDATE` events
fired. Register for this instead of `BAG_UPDATE` and rescan bags a single time
per frame, no matter how many slots changed.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("BAG_UPDATE_DELAYED")
f:SetScript("OnEvent", function() RescanBags() end)   -- runs at most once per frame
```

During a loading screen the event holds; the first in-world frame fires it once
for the settled inventory. Same coalescing behavior as modern WoW.

## `COMBO_TARGET_CHANGED` event

Payload: *(none)*

Fires when your combo points move to a different unit: when you get the
first combo point on a new target. When the event fires,
`GetComboPoints("player", "target")` already gives the new count.

When you spend your combo points or they run out, they stay on the same
unit, so the event does not fire.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("COMBO_TARGET_CHANGED")
f:SetScript("OnEvent", function()
    print("Combo points on target:", GetComboPoints("player", "target"))
end)
```

## `CURSOR_CHANGED` event

Payload: `isDefault, newCursorType, oldCursorType, oldCursorVirtualID`

Fires when the kind of thing the cursor holds changes, and says what it
held before.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CURSOR_CHANGED")
f:SetScript("OnEvent", function(self, event, isDefault, newType, oldType, oldID)
    if newType == Enum.UICursorType.Item then
        -- an item was just picked up; GetCursorInfo() has the details
    end
end)
```

| Argument | Meaning |
|---|---|
| `isDefault` | `true` when the cursor is now empty. |
| `newCursorType` | What the cursor holds now, as an `Enum.UICursorType` value. |
| `oldCursorType` | What it held before, as an `Enum.UICursorType` value. |
| `oldCursorVirtualID` | The previous content's number: an itemID, spellID, macro slot, merchant slot, equipment set ID, or a money amount in copper. `0` when the cursor was empty, and for a pet action or a stabled pet. |

`Enum.UICursorType` holds every value from `Default` (0) to
`Outfit` (21). The cursor can hold these:

| Value | Name | What's on the cursor |
|---|---|---|
| 0 | `Default` | Nothing |
| 1 | `Item` | An item from your bags, your equipment, or an action bar |
| 2 | `Money` | Money from your purse |
| 3 | `Spell` | A spell, companion or mount |
| 4 | `PetAction` | A pet action bar button |
| 5 | `Merchant` | An item from a merchant |
| 7 | `Macro` | A macro |
| 8 | `Ammo` | The item in your ammo slot |
| 9 | `Pet` | A stabled pet |
| 10 | `GuildBank` | An item from the guild bank |
| 11 | `GuildBankMoney` | Money from the guild bank |
| 12 | `EquipmentSet` | An equipment set |

`CURSOR_UPDATE` still fires as before, so nothing that listens to it
needs changing. Prefer `CURSOR_CHANGED` for new code, because it reports
every kind of cursor. `CURSOR_UPDATE` describes a new holding only for
items: picking up money, a spell, a macro, a pet action, a stabled pet or
an equipment set gives one `CURSOR_UPDATE` that describes an *empty*
cursor, and nothing once the new content is in place.

`CURSOR_CHANGED` fires only when the cursor type changes. Swapping one
held item for another, or one spell for another, keeps the type and
fires nothing. It arrives on the frame after the change.

## `ENCHANT_SPELL_SELECTED` event

Payload: *(none)*

Fires when you use an enchant, a weapon oil, a sharpening stone, a poison
or a similar spell or item, and it waits for you to choose the item. It
fires one time each time such a spell starts to wait, at the end of the
frame. When it fires, `C_Spell.TargetSpellIsEnchanting()` returns `true`,
and `C_Item.DoesItemMatchTargetEnchantingSpell(itemLoc)` tells which items
the spell can go on.

`UPDATE_SPELL_TARGET_ITEM_CONTEXT` fires when the spell stops waiting.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("ENCHANT_SPELL_SELECTED")
f:RegisterEvent("UPDATE_SPELL_TARGET_ITEM_CONTEXT")
f:SetScript("OnEvent", function(self, event)
    if event == "ENCHANT_SPELL_SELECTED" then
        OpenAllBags()
    else
        CloseAllBags()
    end
end)
```

## `GET_ITEM_INFO_RECEIVED` event

Payload: `itemID, success`

Fires when item data that a lookup asked for has loaded. A lookup asks
for the data when it finds nothing cached:

- `GetItemInfo(item)` and `C_Item.GetItemInfo(item)`
- The `C_Item.Get*ByID(item)` getters
- `C_Item.GetItemInfoInstant(item)` and `C_Item.DoesItemExistByID(item)`,
  for an item the server adds that the client does not ship

Your carried items and the items in your bank are also requested on
login, and the event fires for each one that was not cached. A lookup
that finds the data cached fires nothing. `success` is `false` if the
server has no such item.

If an item is also requested with `C_Item.RequestLoadItemData(ByID)`
while it loads, `ITEM_DATA_LOAD_RESULT` fires for it as well.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GET_ITEM_INFO_RECEIVED")
f:SetScript("OnEvent", function(self, event, itemID, success)
    print("cache filled for", itemID, "success:", success)
end)
```

## `GLOBAL_MOUSE_DOWN` / `GLOBAL_MOUSE_UP` events

Payload: `button`

`GLOBAL_MOUSE_DOWN` fires when you press a mouse button, and
`GLOBAL_MOUSE_UP` fires when you release one. The events fire for a click on
a frame, a click on the game world, and a click while you turn the camera
with the mouse. `button` is the name of the button: the same name that
`OnClick` and `OnMouseDown` receive.

| `button` | Button |
|---|---|
| `"LeftButton"` | Left button |
| `"RightButton"` | Right button |
| `"MiddleButton"` | Middle button |
| `"Button4"` to `"Button31"` | Other buttons, for example the side buttons |

- `GLOBAL_MOUSE_DOWN` fires before the frame under the cursor gets its
  `OnMouseDown`. `GLOBAL_MOUSE_UP` fires after the frames that got the press
  get their `OnMouseUp`.
- A press during a loading screen or a screen fade, or a press on the open
  console, does not fire `GLOBAL_MOUSE_DOWN`. Its release can still fire
  `GLOBAL_MOUSE_UP`.
- A `GLOBAL_MOUSE_UP` can come without a `GLOBAL_MOUSE_DOWN` before it, for
  example when you press a button over another window and release it over
  the game.
- A release that ends the drag of a frame by its title region does not fire
  `GLOBAL_MOUSE_UP`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GLOBAL_MOUSE_DOWN")
f:SetScript("OnEvent", function(self, event, button)
    if MyMenu:IsShown() and not MyMenu:IsMouseOver() then
        MyMenu:Hide()
    end
end)
```

## `GROUP_JOINED` / `GROUP_FORMED` / `GROUP_LEFT` events

Payload: `category`

`GROUP_JOINED` fires when you join a group, and `GROUP_LEFT` fires when you
leave one. `GROUP_FORMED` fires right after each `GROUP_JOINED`.
`category` names the group, as for [`IsInGroup`](Group.md#isingroupgrouptype):

| `category` | Group |
|---|---|
| `LE_PARTY_CATEGORY_HOME` (1) | Your own party or raid |
| `LE_PARTY_CATEGORY_INSTANCE` (2) | Your battleground or arena group |

Entering a battleground while you're in a party fires `GROUP_JOINED` with
category `2` alone, because your home group stays. Leaving the battleground
fires `GROUP_LEFT` with category `2`.

These events fire before the `GROUP_ROSTER_UPDATE` of the same change. A
`/reload` fires none of them. After a login, the first roster update fires
`GROUP_JOINED` for each group that you're in. The second payload value of
these events, `partyGUID`, is always `nil`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GROUP_LEFT")
f:SetScript("OnEvent", function(self, event, category)
    if category == LE_PARTY_CATEGORY_HOME then
        ClearRaidMarks()
    end
end)
```

## `GROUP_ROSTER_UPDATE` event

Payload: *(none)*

Fires once at the end of any frame in which your group changed: a member
joined or left, the leader or loot method changed, members moved between
raid subgroups, or you joined or left a group. Register for this instead of
`PARTY_MEMBERS_CHANGED` and `RAID_ROSTER_UPDATE` and rebuild your group
display a single time per frame.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GROUP_ROSTER_UPDATE")
f:SetScript("OnEvent", function() RebuildRoster() end)
```

## `HEARTHSTONE_BOUND` event

Payload: *(none)*

Fires each time you bind your hearthstone, including a rebind at the
inn you're already bound to. `GetBindLocation()` returns the new
location by the time the event fires.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("HEARTHSTONE_BOUND")
f:SetScript("OnEvent", function()
    print("Hearthstone set to " .. GetBindLocation())
end)
```

It doesn't fire at login or when you change maps.

## `INCOMING_RESURRECT_CHANGED` event

Payload: `unitTarget`

Fires when a resurrection cast at a unit starts or stops. `unitTarget` is
the unit token. The event gives no value.
[`UnitHasIncomingResurrection`](Unit.md#unithasincomingresurrectionunit) gives the
new value.

The event fires one time for each token that names the unit, for example
`"party1"` and `"target"`. If the cast is at the corpse of a released player,
`unitTarget` names that player.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("INCOMING_RESURRECT_CHANGED")
f:SetScript("OnEvent", function(self, event, unitTarget)
    print(unitTarget, UnitHasIncomingResurrection(unitTarget))
end)
```

To get the event for some units only, use
[`Frame:RegisterUnitEvent`](#frameregisteruniteventevent-unit1--unit2-).

## `INSPECT_READY` event

Payload: `inspecteeGUID`

Fires when the inspect data of a player arrives after `NotifyInspect(unit)`.
`inspecteeGUID` is the GUID of that player, in the form `UnitGUID` gives.

When the event fires, the game has the player's talents and equipped items.
`GetInventoryItemLink(unit, slot)` and the talent functions with
`isInspect` give the new data. `INSPECT_TALENT_READY` fires before it.

Data for a player other than the last one that `NotifyInspect` asked for
does not fire the event. After `ClearInspectPlayer()`, no data fires it
until the next `NotifyInspect`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("INSPECT_READY")
f:SetScript("OnEvent", function(self, event, inspecteeGUID)
    if UnitGUID("target") == inspecteeGUID then
        print(GetInventoryItemLink("target", 1))
    end
end)
NotifyInspect("target")
```

## `INVENTORY_SEARCH_UPDATE` event

Payload: *(none)*

Fires when `C_Container.SetItemSearch` changes the bag search. Read
`isFiltered` from `C_Container.GetContainerItemInfo` again to show the new
result.

## `ITEM_DATA_LOAD_RESULT` event

Payload: `itemID, success`

Fires once for each `C_Item.RequestLoadItemData(ByID)` call, with
`success` set to `false` if the server has no such item. For an item
that is already cached it fires immediately, before the call returns.
Otherwise it fires when the data loads. Several calls for the same item
during one load fire it once.

If a lookup such as `GetItemInfo` also asked for the item while it
loads, `GET_ITEM_INFO_RECEIVED` fires for it as well.

## `LEARNED_SPELL_IN_SKILL_LINE` event

Payload: `spellID, skillLineIndex, isGuildPerkSpell`

Fires when you learn a spell that goes into your spellbook, for example
from a trainer, a quest or a talent. It fires right after
`LEARNED_SPELL_IN_TAB`.

| Value | Type | Notes |
|---|---|---|
| `spellID` | number | The spell that you learned |
| `skillLineIndex` | number | The spellbook tab that holds the spell, from 1. It is the same number that `LEARNED_SPELL_IN_TAB` gives. Use it with `GetSpellTabInfo` |
| `isGuildPerkSpell` | boolean | Always `false` |

The spells that you already know when you log in do not fire the event.
Profession recipes and other spells that do not go into the spellbook do
not fire it.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("LEARNED_SPELL_IN_SKILL_LINE")
f:SetScript("OnEvent", function(self, event, spellID, skillLineIndex)
    print("Learned", GetSpellInfo(spellID), "in", GetSpellTabInfo(skillLineIndex))
end)
```

## `PLAYER_ENTERING_WORLD` payload

Payload: `isInitialLogin, isReloadingUi`

`PLAYER_ENTERING_WORLD` tells you why it fired.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_ENTERING_WORLD")
f:SetScript("OnEvent", function(self, event, isInitialLogin, isReloadingUi)
    if isInitialLogin then
        -- logged in from character select
    elseif isReloadingUi then
        -- /reload
    else
        -- came out of a loading screen: instance, portal, boat, etc.
    end
end)
```

| Argument | Meaning |
|---|---|
| `isInitialLogin` | `true` on a login from character select, including logging out and back in. |
| `isReloadingUi` | `true` after a `/reload`. |

Both are `false` after any other loading screen, and they are never both
`true`. Handlers that ignore the arguments work as before.

## `PLAYER_IN_COMBAT_CHANGED` event

Payload: `inCombat`

Fires when you enter or leave combat. `inCombat` is `true` when you enter
combat and `false` when you leave it. It is the same value that
`UnitAffectingCombat("player")` gives at that time.

When you enter combat, the event fires right after `PLAYER_REGEN_DISABLED`.
When you leave combat, it fires right before `PLAYER_REGEN_ENABLED`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_IN_COMBAT_CHANGED")
f:SetScript("OnEvent", function(self, event, inCombat)
    print(inCombat and "In combat" or "Out of combat")
end)
```

## `PLAYER_LEVEL_CHANGED` event

Payload: `oldLevel, newLevel, real`

Fires when your level changes. When it fires, `UnitLevel("player")` already
returns `newLevel`. `PLAYER_LEVEL_UP` fires before it. `real` is always
`true`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_LEVEL_CHANGED")
f:SetScript("OnEvent", function(self, event, oldLevel, newLevel)
    print(("Level %d -> %d"):format(oldLevel, newLevel))
end)
```

## `PLAYER_MOUNT_DISPLAY_CHANGED` event

Payload: *(none)*

Fires when you mount, dismount, or change to a different mount.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_MOUNT_DISPLAY_CHANGED")
f:SetScript("OnEvent", function()
    print(IsMounted() and "Mounted" or "Not mounted")
end)
```

## `PLAYER_SWING` event

Payload: `swingDuration, swingType`

Fires each time one of your attack timers resets.

- **`swingDuration`** (number) — seconds from now until the next attack
  of this type.
- **`swingType`** — an [`Enum.PlayerSwingType`](SwingTimer.md#enumplayerswingtype)
  value: which timer reset.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SWING")
f:SetScript("OnEvent", function(self, event, swingDuration, swingType)
    if swingType == Enum.PlayerSwingType.MainHand then
        MainHandBar_Start(swingDuration)
    end
end)
```

These change a timer:

- A main-hand or off-hand attack lands or misses: that hand and the
  ranged timer reset. The other hand is held back to at least 0.2
  seconds, so the two never land together.
- An on-next-swing ability (Heroic Strike, Cleave, Maul, Raptor Strike)
  goes off: the same as a main-hand attack, which it replaces.
- Auto Shot or a wand's Shoot fires: every timer resets.
- You finish casting a spell that interrupts auto-attacks: every timer
  resets. An instant cast of a spell that normally has a cast time,
  such as a Pyroblast after Presence of Mind or an Exorcism after Art
  of War, does not reset them.
- You cast a spell that leaves auto-attacks alone, such as Slam: the
  melee timers stop while you cast, and continue when the cast ends or
  is cancelled.
- You start attacking a target in melee range while your off hand is
  ready: the off hand waits until half a main-hand swing after the next
  main-hand attack.

Several attacks can land at the same moment, such as an extra attack
from Windfury. The event still fires once per timer, not once per
attack. When you parry, the server speeds up your next attack, so
`swingDuration` can be shorter than your weapon speed.

The off-hand timer only reports while you dual wield, and the ranged
timer only while a bow, gun, crossbow, thrown weapon or wand is
equipped. An attack you start out of melee range does not fire the
event until a swing can actually land.

## `PLAYER_SWING_RANGE_UPDATE` event

Payload: `swingType, isInRange, checksRange`

Fires when your current target moves into or out of range for a swing
type that has range checking on. See
[`C_SwingTimer.EnableRangeCheck`](SwingTimer.md#c_swingtimerenablerangecheckswingtype-enable).

- **`swingType`** — the [`Enum.PlayerSwingType`](SwingTimer.md#enumplayerswingtype)
  value this update is for.
- **`isInRange`** (boolean) — `true` when the target is in range. Ignore
  it when `checksRange` is `false`.
- **`checksRange`** (boolean) — `false` when no range check was
  possible: there is no current target, the target can't be attacked,
  or no weapon is equipped for this swing type.

## `PVP_TIMER_UPDATE` event

Payload: `unitTarget`

Fires when the PvP timer of a player starts or runs out.
`unitTarget` is the unit token of the player. The event fires one time for
each token that names the player, for example `"player"`, or `"target"`
for another player that you target.

The event also fires for you when you log in, right after
`PLAYER_ENTERING_WORLD`. A `/reload` or a loading screen does not fire it.

A player who turned PvP on (for example with `/pvp`) has no timer, so the
event does not fire when PvP is turned on.

When the event fires for you,
`IsPVPTimerRunning()` and `GetPVPTimer()` give the new values.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("PVP_TIMER_UPDATE", "player")
f:SetScript("OnEvent", function()
    if IsPVPTimerRunning() then
        f.endTime = GetTime() + GetPVPTimer() / 1000
    else
        f.endTime = nil
    end
end)
```

## `QUEST_ACCEPTED` payload

Payload: `questIndex, questID`

`QUEST_ACCEPTED` gives the accepted quest's questID after its quest log
index. When it fires, the quest is already in the log at `questIndex`.

```lua
f:RegisterEvent("QUEST_ACCEPTED")
f:SetScript("OnEvent", function(_, _, questIndex, questID)
    print("accepted " .. C_QuestLog.GetQuestInfo(questID))
end)
```

## `QUEST_DATA_LOAD_RESULT` event

Payload: `questID, success`

Fires when quest data asked for with `C_QuestLog.RequestLoadQuestByID` is
available. `success` is `true` once the data has loaded, `false` if the
server has no such quest. After it fires,
`C_QuestLog.GetTitleForQuestID(questID)` returns the title.

It fires for every request, including one for a quest that is
already cached. Repeated requests for the same quest while its data
is still loading share one event.

## `QUEST_REMOVED` event

Payload: `questID`

Fires when a quest leaves the quest log for any reason — turned in,
abandoned, or auto-failed. Derived by diffing the quest log across the
engine's log rebuild, so it's independent of *why* the quest left. On a
turn-in you see `QUEST_TURNED_IN` (when the server confirms the turn-in)
and `QUEST_REMOVED` (when the log updates).

## `QUEST_TURNED_IN` event

Payload: `questID, xpReward, moneyReward`

Fires when the server confirms a quest turn-in (hooked at the quest-complete
processor that runs on `SMSG_QUESTGIVER_QUEST_COMPLETE`).

`xpReward` and `moneyReward` (copper) are the amounts the player **actually
receives** — the server's XP/money rate multipliers are already applied, so on a
custom-rate server this is the real granted XP, not the base quest value.
`xpReward` is `0` at max level (the server converts it to money).

## `QUEST_WATCH_LIST_CHANGED` event

Payload: `questID, added`

Fires when `AddQuestWatch` adds a quest to the watch list (`added` is
`true`) or `RemoveQuestWatch` takes one off (`added` is `false`). A call
that changes nothing fires nothing. The watches restored when you log in,
and a watch dropped because its quest left the log, fire nothing.

## `SOUNDKIT_FINISHED` event

Payload: `soundHandle`

Fires when a sound played with `runFinishCallback` set to `true` ends.
`soundHandle` is the handle
[`PlaySound`](Sound.md#playsoundsoundkitid--channel-forcenoduplicates-runfinishcallback)
returned for it.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("SOUNDKIT_FINISHED")
f:SetScript("OnEvent", function(self, event, soundHandle)
    print("finished:", soundHandle)
end)

PlaySound(8959, "SFX", nil, true)
```

Sounds played without `runFinishCallback` report nothing. The event
arrives on the first frame after the sound ends.

## `SUPER_TRACKED_QUEST_CHANGED` event

Payload: `superTrackedQuestID`

Fires when `SetSuperTrackedQuestID` changes the super-tracked quest;
`superTrackedQuestID` is the new one, `0` for none. Logging in clears the
quest without the event.

## `UI_SCALE_CHANGED` event

Payload: *(none)*

Fires each time the game applies the interface scale to `UIParent`. This
occurs when:

- the `uiScale` setting changes while `useUiScale` is on,
- the `useUiScale` setting changes, or
- the size of the game window changes.

The event also fires one time when you log in and after each `/reload`,
right before `PLAYER_LOGIN`.

When the event fires, `UIParent` already has the new scale. The event also
fires when the new scale is the same as the old scale. When a change of the
window size also fires `DISPLAY_SIZE_CHANGED`, `UI_SCALE_CHANGED` comes after
it. A call to `UIParent:SetScale()` from Lua does not fire the event.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UI_SCALE_CHANGED")
f:SetScript("OnEvent", function()
    print(UIParent:GetScale())
end)
```

## `UNIT_CONNECTION` event

Payload: `unitTarget, isConnected`

Fires when a member of your party or raid goes offline or comes back
online. It fires one time for each token that names the member, for
example `"party2"` and `"raid7"`. `isConnected` is `true` when the member
came back online. When the event fires, `UnitIsConnected(unitTarget)`
already gives the new state.

A player who joins or leaves the group does not fire the event.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UNIT_CONNECTION")
f:SetScript("OnEvent", function(self, event, unitTarget, isConnected)
    print(UnitName(unitTarget), isConnected and "is online" or "is offline")
end)
```

## `UNIT_POWER_UPDATE` / `UNIT_POWER_FREQUENT` / `UNIT_MAXPOWER` events

Payload: `unitTarget, powerType`

`UNIT_POWER_UPDATE` and `UNIT_POWER_FREQUENT` fire when a unit's power
changes. `UNIT_MAXPOWER` fires when its maximum power changes. `powerType`
is the token of the power that changed, the second value that
`UnitPowerType` returns:

`"MANA"`, `"RAGE"`, `"FOCUS"`, `"ENERGY"`, `"HAPPINESS"`, `"RUNIC_POWER"`

They fire for every change of every power type, the same as `UNIT_MANA`,
`UNIT_RAGE`, `UNIT_MAXMANA` and the others, so one handler covers all power
types. Each event fires one time for each token that names the unit, for
example `"player"` and `"target"`.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_POWER_UPDATE", "player")
f:SetScript("OnEvent", function(self, event, unitTarget, powerType)
    if powerType == "RUNIC_POWER" then
        UpdateRunicPowerBar()
    end
end)
```

Rune changes fire `RUNE_POWER_UPDATE`, not these events.

## `UNIT_TARGETABLE_CHANGED` event

Payload: `unitTarget`

Fires when a unit becomes selectable or stops being selectable, for
example a boss that leaves the fight for a phase. `unitTarget` is the unit
token.

- The event fires one time for each token that names the unit, for
  example `"target"` and `"focus"`.
- It fires only for units that the client can see.
- It fires one time per unit at the end of the frame. If the unit changes
  more than one time in a frame, one event fires.

When a unit stops being selectable, the game first removes it as your
target. This occurs before the event fires.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_TARGETABLE_CHANGED", "boss1", "boss2")
f:SetScript("OnEvent", function(self, event, unitTarget)
    print(UnitName(unitTarget), "selectable state changed")
end)
```

## `UPDATE_SPELL_TARGET_ITEM_CONTEXT` event

Payload: *(none)*

Fires when a spell that waited for you to choose a target stops waiting:
you chose the target, you cancelled the spell, or it failed. It fires for
every spell that waits for a target, not only for the ones that fire
`ENCHANT_SPELL_SELECTED`. When it fires, `SpellIsTargeting()` already
returns nil.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("UPDATE_SPELL_TARGET_ITEM_CONTEXT")
f:SetScript("OnEvent", function()
    print("No spell waits for a target now")
end)
```

## `WEAPON_SLOT_CHANGED` event

Payload: *(none)*

Fires when the item in a weapon slot changes: main hand (16), off hand
(17) or ranged (18). Equipping, unequipping and swapping all fire it.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("WEAPON_SLOT_CHANGED")
f:SetScript("OnEvent", function()
    SwingBars_ReadWeapons()
end)
```

Use it instead of `PLAYER_EQUIPMENT_CHANGED` when only the weapons
matter, such as for a swing timer bar or anything that reads
`UnitAttackSpeed` and `UnitRangedDamage` again.

Paladins, Shamans, Druids and Death Knights hold a relic (Libram, Totem,
Idol or Sigil) in slot 18 instead of a ranged weapon. A relic isn't a
weapon, so changing it doesn't fire the event.
`UnitHasRelicSlot("player")` tells you which kind of slot 18 you have.

The event fires at most once a frame. One action that changes two weapon
slots, such as a two-hander replacing a one-hander and an off-hand,
fires it once.

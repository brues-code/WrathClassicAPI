# Item

Every "ByID" call takes an `itemInfo`: an item ID, an item link or
`"item:N..."` string, an item name (of a cached item), or an item GUID
string. A missing argument, or one that is not a number or string, raises
the call's usage error; an item that doesn't exist returns nothing.

Every location-based call takes an `itemLocation` — see
[`itemLocation` argument shapes](#itemlocation-argument-shapes) below. A missing or malformed location,
or one that holds no item, raises the call's usage error (for example
`bad argument #1 to 'GetItemID' (Usage: local itemID = C_Item.GetItemID(itemLocation))`).
Check `C_Item.DoesItemExist` first when the slot may be empty.

## `itemLocation` argument shapes

Accepted forms for any `C_Item.*` call without the `ByID` suffix — an
`ItemLocation` object or a plain table with the same fields, or an item
GUID string:

```lua
{ equipmentSlotIndex = N }        -- character-pane slot, 1..19
{ bagID = 0, slotIndex = N }      -- backpack slot, 1..16
{ bagID = 1..4, slotIndex = N }   -- equipped bag, slot 1..bag size
{ bagID = -2, slotIndex = N }     -- keyring, 1..32
{ bagID = -1, slotIndex = N }     -- bank, 1..28 (bank open)
{ bagID = 5..11, slotIndex = N }  -- bank bag, slot 1..bag size (bank open)
"0xHHHHHHHHLLLLLLLL"              -- item GUID string (with or without "0x" prefix)
```

Bank slots resolve only while the bank window is open. A GUID of something
other than an item resolves to no item.

## `C_Item.GetItemID(itemLocation)`

Returns the integer `itemID` at the given inventory location.

```lua
C_Item.GetItemID({equipmentSlotIndex = 16})           -- main hand item ID
C_Item.GetItemID({bagID = 0, slotIndex = 1})          -- first backpack slot
C_Item.GetItemID("0x4000000083ECA16C")                -- by GUID
```

## `C_Item.GetItemGUID(itemLocation)`

Returns the engine GUID string for the item at the given location,
in the form `"0xHHHHHHHHHHHHHHHH"` (uppercase, 18 chars including
the `0x` prefix). The returned string is stable across inventory moves and can be fed
back to any `C_Item.*` accessor that takes an `itemLocation`.

```lua
local guid = C_Item.GetItemGUID({equipmentSlotIndex = 16})
-- e.g. "0x4000000083ECA16C"
C_Item.GetItemQuality(guid)  -- works
```

## `C_Item.GetItemLocation(itemGUID)`

Inverse of `GetItemGUID`. Takes a GUID string
(`"0xHHHHHHHHLLLLLLLL"`, with or without the `0x` prefix) and
returns an `ItemLocation` object for where that item currently
lives in the player's inventory, or `nil` if it isn't held by the
player.

```lua
local guid = C_Item.GetItemGUID({bagID = 0, slotIndex = 1})
local loc = C_Item.GetItemLocation(guid)
loc:GetBagAndSlot()      -- 0, 1
C_Item.GetItemName(loc)  -- works on the returned object directly
```

The object is an `ItemLocationMixin`, the same as
`ItemLocation:CreateFromEquipmentSlot` / `CreateFromBagAndSlot` build:

- `equipmentSlotIndex` for items in character-pane slots 1..19
- `bagID` / `slotIndex` for items in the backpack (`0`), equipped bags
  (`1..4`), the keyring (`-2`), and — while the bank is open — the bank
  (`-1`) and bank bags (`5..11`)

It returns `nil` for unknown or malformed GUIDs, non-item GUIDs, items the
player doesn't hold (trade items, auction listings, mail), and equipped bags
themselves.

## `C_Item.GetItemInfo(item)`

Returns the full 18-value item info tuple, or nothing if the item isn't cached
yet or doesn't exist:

```lua
local itemName, itemLink, itemQuality, itemLevel, itemMinLevel, itemType,
      itemSubType, itemStackCount, itemEquipLoc, itemTexture, sellPrice,
      classID, subclassID, bindType, expansionID, setID, isCraftingReagent,
      itemDescription = C_Item.GetItemInfo(item)
```

`item` accepts any of retail's forms — item ID, item link, item name (of a
cached item), or an item GUID string.

```lua
C_Item.GetItemInfo(6948)
-- "Hearthstone", "|cffffffff|Hitem:6948:0:...|h[Hearthstone]|h|r", 1, 1, 1,
--  "Miscellaneous", "Junk", 1, "", "Interface\\Icons\\INV_Misc_Rune_01", 0,
--  15, 0, 0, 254, nil, false, ""
```

Notes on the 3.3.5 mapping:

- `itemTexture` is the icon **path** string (`"Interface\\Icons\\…"`), not a
  numeric fileID — same as the other `C_Item` icon accessors, so it feeds
  straight into `texture:SetTexture`.
- `bindType` is `0` none, `1` Bind on Pickup, `2` Bind on Equip, `3` Bind on
  Use, `4` Quest.
- `expansionID` is `254` (the Classic sentinel), and `isCraftingReagent` is
  always `false` — 3.3.5's item data has no such flag.
- `setID` is `nil` for an item that belongs to no set.
- `itemLink` is the same link the stock `GetItemInfo` returns. A link passed
  in keeps its enchant, gems, random suffix and seed, and a **random-enchant**
  link (e.g. `"… of the Bear"`) gives the suffixed `itemName` too. A bare item
  ID has none of these.

Sourced from the server-populated item-stats cache (the same record the stock
`GetItemInfo` reads). On a cache miss it starts a background query and returns
`nil` this call, so a follow-up after `GET_ITEM_INFO_RECEIVED` returns the data
— the modern async contract. For the fields available with no server round-trip,
use `GetItemInfoInstant`.

## `C_Item.GetItemInfoInstant(item)`

Returns 7 values from client-side data, with no server item query:

```lua
local itemID, itemType, itemSubType, equipLoc, icon, classID, subClassID
    = C_Item.GetItemInfoInstant(itemInfo)
```

`item` accepts any of retail's forms — item ID, item link, item name (of a
cached item), or an item GUID string. For any item shipped with the 3.3.5
client this is genuinely instant and never returns `nil` — you don't have to
have seen, hovered, or cached the item first.

```lua
C_Item.GetItemInfoInstant(6948)
-- 6948, "Miscellaneous", "Junk", "", "Interface\\Icons\\INV_Misc_Rune_01", 15, 0

C_Item.GetItemInfoInstant(7005)
-- 7005, "Weapon", "Miscellaneous", "INVTYPE_WEAPON", "Interface\\Icons\\INV_Weapon_ShortBlade_01", 2, 14
```

The one exception is a server-added custom item the client doesn't ship: that
returns `nil` on the first call and starts a background query, so a follow-up
after `GET_ITEM_INFO_RECEIVED` returns its data.

## `C_Item.DoesItemExist(itemLocation)` / `DoesItemExistByID(item)`

`DoesItemExist` returns `true` iff the location resolves to a
populated inventory slot on the active player, and `false` for an empty
slot. Unlike the other location calls it accepts an empty location; a
missing or malformed one still raises the usage error.

`DoesItemExistByID` returns `true` iff the item exists. Items that
ship with the client return `true` right away, with no server query.
`item` accepts any of retail's forms — item ID, item GUID string, item
link, or item name (of a cached item). For an item the server hasn't
sent yet it returns `false` and requests the item, so a follow-up call
after `GET_ITEM_INFO_RECEIVED` lands the value.

## `C_Item.GetItemQuality(itemLocation)` / `GetItemQualityByID(item)`

Returns the item quality (0 = poor / 1 = common / 2 = uncommon /
3 = rare / 4 = epic / 5 = legendary / 6 = artifact / 7 = heirloom).
The ByID form returns nothing while the item isn't cached.

## `C_Item.GetItemMaxStackSize(itemLocation)` / `GetItemMaxStackSizeByID(item)`

Returns the item's maximum stack count. The ByID form returns nothing
while the item isn't cached.

## `C_Item.GetCurrentItemLevel(itemLocation)` / `GetDetailedItemLevelInfo(item)`

`GetCurrentItemLevel` returns the item's level.
`GetDetailedItemLevelInfo` returns `actualItemLevel, previewLevel,
sparseItemLevel`: the item's level, `false`, and its level again (items don't
scale or upgrade, so the actual and base levels are always equal).

```lua
C_Item.GetDetailedItemLevelInfo(40395)  -- 226, false, 226
```

## `C_Item.GetItemInventoryType(itemLocation)` / `GetItemInventoryTypeByID(item)`

Returns the integer `INVTYPE` enum value (0 = non-equip, 1 = head,
2 = neck, …, 17 = ranged, etc.). For the string form (e.g.
`"INVTYPE_WEAPON"`), use `GetItemInfoInstant`'s 4th return.

## `C_Item.GetItemIcon(itemLocation)` / `GetItemIconByID(item)`

Returns the full icon texture path: `"Interface\Icons\<basename>"`.
The ByID form returns nothing while the item isn't cached.

```lua
C_Item.GetItemIconByID(6948)
-- "Interface\\Icons\\INV_Misc_Rune_01"
```

## `C_Item.GetItemName(itemLocation)` / `GetItemNameByID(item)`

Returns the item's name, without color codes. `GetItemName` names the
item you hold, so a random-suffix item reads `"Ironspine Belt of the Bear"`;
`GetItemNameByID` returns the base name. The ByID form returns nothing while
the item isn't cached.

## `C_Item.GetItemLink(itemLocation)`

Returns the full colored link of the item you hold
(`"|cffXXXXXX|Hitem:…|h[Name]|h|r"`), with its enchant, socketed gems and
random suffix — the same string `GetContainerItemLink` and
`GetInventoryItemLink` return for that slot.

## `C_Item.IsItemDataCached(itemLocation)` / `IsItemDataCachedByID(item)`

Returns `true` iff the item-stats cache currently has data for the
item. Does NOT trigger a network query — for that, use
`RequestLoadItemData(ByID)`.

## `C_Item.RequestLoadItemData(itemLocation)` / `RequestLoadItemDataByID(item)`

Loads the item's data if it isn't cached. `ITEM_DATA_LOAD_RESULT`
fires when the data is available — immediately if it is already
cached. Returns nothing.

## `C_Item.IsLocked(itemLocation)`

Returns `true` while the item is locked: picked up on the cursor, being
moved, or placed in a trade or mail window — the same state
`GetContainerItemInfo` reports as `locked`.

## `C_Item.GetItemSpell(item)`

Returns `spellName, spellID` for the item's first on-use spell, or
nothing for an item with no on-use spell. For an item that isn't cached
yet it returns nothing and requests the item, so a follow-up call after
`GET_ITEM_INFO_RECEIVED` returns the spell.

```lua
C_Item.GetItemSpell(6948)  -- "Hearthstone", 8690
C_Item.GetItemSpell(2589)  -- (nothing: Linen Cloth has no spell)
```

3.3.5 already has the stock `GetItemSpell(item)` global, but it
returns `(name, rank)` instead of `(name, spellID)` — the older
shape. This namespaced version returns the modern shape, leaving
the stock global untouched. Useful for spellID-based item
identification (e.g. "does this item cast the Hearthstone spell?"
— compare `select(2, C_Item.GetItemSpell(itemID))` against `8690`).

## `C_Item.IsBound(itemLocation)`

Returns `true` if the item is currently bound to the player.
Matches modern semantics: covers both soulbound items (regular
BoP after pickup, BoE after equip, quest items, etc.) **and**
account-bound heirlooms.

```lua
C_Item.IsBound({equipmentSlotIndex = 16})  -- main hand: true once equipped
C_Item.IsBound({bagID = 0, slotIndex = 1}) -- backpack slot 1
```

Heirlooms count as bound, since they can't leave the account.

## `C_Item.GetItemIDForItemInfo(item)`

Returns the itemID that `item` names. `item` is an itemID, an item link or the
name of an item in the item cache. A name the cache doesn't have returns `0`.

```lua
C_Item.GetItemIDForItemInfo("|cffffffff|Hitem:6948:0:0:0:0:0:0:0:80|h[Hearthstone]|h|r")  -- 6948
```

## `C_Item.GetItemFamily(item)`

Returns the bag families the item can go in, as bit flags (for example `32`
for a herb). `0` means the item goes only in ordinary bags. For an item that
isn't cached yet it returns `nil` and requests the item.

## Item checks

Each of these takes an `item` (itemID, link or name) and returns `true` or
`false`:

| Function | `true` when |
|---|---|
| `C_Item.IsConsumableItem(item)` | Using the item uses it up: ammo, thrown weapons, and items whose use spell has limited charges or takes reagents |
| `C_Item.IsEquippableItem(item)` | The item can be equipped |
| `C_Item.IsDressableItem(item)` | The item can be tried on in the dressing room: equippable items, and recipes that make one |
| `C_Item.IsHelpfulItem(item)` | The item's spell is cast at friendly targets |
| `C_Item.IsHarmfulItem(item)` | The item's spell is cast at hostile targets |
| `C_Item.ItemHasRange(item)` | The item's spell has a range |

An item that isn't cached yet returns `false`, and the call requests the item.
`IsEquippableItem` answers at once for every item the game client ships.

## `C_Item.GetItemUniqueness(item)` / `GetItemUniquenessByID(item)`

`GetItemUniqueness` returns `limitCategory, limitMax`:

- `-1, 1` for a unique-equipped item.
- The limit category's ID and how many items of that category you can have,
  for an item in a limit category (such as Jeweler's Gems).
- Nothing for any other item.

`GetItemUniquenessByID` returns
`isUnique, limitCategoryName, limitCategoryCount, limitCategoryID`:

- `true, nil, nil, nil` for a unique-equipped item.
- `true` and the category's name, count and ID for an item in a limit
  category.
- `false, nil, nil, nil` for any other item.

Both return nothing for an item that isn't cached yet, and request it.

## `C_Item.GetItemGem(link, index)` / `GetItemGemID(item, index)`

`GetItemGem` returns `gemName, gemLink` for the gem in socket `index` (1 to 3).
`link` is an item link, or the name of an item you carry (the first one with
that name). It returns nothing for an empty socket or a gem that isn't cached
yet.

`GetItemGemID` returns the itemID of the gem in socket `index` of an item link.
It returns nothing for an empty socket, or for an `item` that isn't a link.

## `C_Item.GetItemNumSockets(item)` / `GetItemNumAddedSockets(item)`

`GetItemNumSockets` returns how many sockets the item has: its own sockets,
plus the ones an enchant in the link adds (such as an Eternal Belt Buckle).
`GetItemNumAddedSockets` returns only the added sockets. The item's own
sockets count only once the item is cached; the call requests it.

## `C_Item.GetItemQualityColor(quality)`

Returns `r, g, b, qualityString` for an item quality from `0` to `8`.
`qualityString` is the color as `"ffRRGGBB"`, with no `"|c"` in front. Any
other `quality` raises a usage error.

```lua
C_Item.GetItemQualityColor(4)  -- 0.639, 0.208, 0.933, "ffa335ee"
```

## `C_Item.GetItemClassInfo(classID)` / `GetItemSubClassInfo(classID, subClassID)`

`GetItemClassInfo` returns the name of an item class, or `nil` for an unknown
class. `GetItemSubClassInfo` returns `subClassName, subClassUsesInvType`, or
nothing for an unknown subclass. `subClassUsesInvType` is `true` for the armor
subclasses the auction house divides by slot.

```lua
C_Item.GetItemClassInfo(2)        -- "Weapon"
C_Item.GetItemSubClassInfo(2, 7)  -- "One-Handed Swords", false
C_Item.GetItemSubClassInfo(4, 1)  -- "Cloth", true
```

## `C_Item.GetItemInventorySlotInfo(inventoryType)` / `GetItemInventorySlotKey(inventoryType)`

`GetItemInventorySlotKey` returns the global string name of an inventory type
from `0` to `34`, such as `"INVTYPE_HEAD"`. `GetItemInventorySlotInfo` returns
that string's text, such as `"Head"`, or `""` when the game has no text for
it. Any other `inventoryType` raises a usage error.

## `C_Item.GetItemSetInfo(setID)`

Returns the name of an item set, or `nil` for an unknown set.

```lua
C_Item.GetItemSetInfo(209)  -- "Battlegear of Might"
```

## `C_Item.GetItemCount(item [, includeBank, includeUses])`

Returns how many of the item you have in your bags and equipment.

- `includeBank`: also count the bank.
- `includeUses`: for an item that doesn't stack, count the uses left instead.
  An item whose charges run out counts its charges. An item whose spell takes
  reagents counts how many casts your reagents allow.

`C_Item.GetItemCount` also accepts the two flags `includeReagentBank` and
`includeAccountBank` after these. They change nothing, because the game has no
reagent bank or account bank. Each flag counts as set for any value except
`false` and `nil`.

```lua
C_Item.GetItemCount(6948)          -- 1 (Hearthstone)
C_Item.GetItemCount(2589, true)    -- Linen Cloth in bags and bank
```

## `C_Item.GetStackCount(itemLocation)`

Returns the stack size of the item at `itemLocation`. An empty or invalid
location raises a usage error.

```lua
C_Item.GetStackCount({bagID = 0, slotIndex = 1})
```

## `C_Item.IsEquippedItem(item)` / `IsEquippedItemType(type)`

`IsEquippedItem` returns `true` when you wear an item with the itemID that
`item` names.

`IsEquippedItemType` returns `true` when you wear an item of type `type`. The
type can be:

- An inventory type, by its global string name (`"INVTYPE_HEAD"`) or its text
  (`"Head"`).
- An item class or subclass name (`"Mail"`, `"Shields"`).

Case is ignored.

## `C_Item.IsUsableItem(item)`

Returns `usable, noMana`. `usable` is `true` when you carry the item and can
use it now. `noMana` is `true` when only the spell's cost is missing. An item
that has no spell is usable when you carry it. In an arena, items with limited
charges or a cooldown of more than 15 minutes are not usable.

## `C_Item.IsCurrentItem(item)`

Returns `true` while a cast you started with the item is in progress.

## `C_Item.IsItemInRange(item, unit)`

Returns `true` when `unit` is in range of the item's spell, `false` when it is
not. It returns `nil` when there is no answer: the item has no spell, `unit`
names no unit, or the spell has no range check.

```lua
C_Item.IsItemInRange(6450, "target")  -- Silk Bandage: true, false, or nil with no target
```

## `C_Item.UseItemByName(item [, target])`

Uses an item you carry, preferring one you wear. `target` is a unit token,
`"cursor"`, or nothing for your current target. A token that names no unit
uses nothing. An item that places a spell on the ground places it at the unit,
or at the cursor for `"cursor"`, with no click.

Using an item that casts a spell is protected: only secure code can do it, and
an addon that calls it is blocked.

```lua
C_Item.UseItemByName(6948)                      -- Hearthstone
C_Item.UseItemByName("Silk Bandage", "player")  -- bandage yourself
```

## `C_Item.EquipItemByName(item [, slot])`

Equips an item you carry, preferring one in your bags. With no `slot`, the item
goes to its own slot. `slot` is an equipment slot from `1` to `19`; any other
value raises an error. Nothing happens for a locked item, or one already in
that slot. Equipping is protected in combat.

```lua
C_Item.EquipItemByName(ringID)       -- to its own slot
C_Item.EquipItemByName(ringID, 12)   -- to the second ring slot
```

## `C_Item.PickupItem(item)`

Clears the cursor and puts the item on it as a link, the way you drag an item
to an action bar. The item does not need to be in your bags.

## `C_Item.DropItemOnUnit(unit)`

Drops the item on the cursor on a unit:

- On yourself, it equips the item.
- On a friendly player, it starts a trade with the item, or adds the item to
  the trade you have open with that player.
- On your pet, it feeds the item to the pet.

## `C_Item.LockItem(itemLocation)` / `UnlockItem(itemLocation)` / `LockItemByGUID(itemGUID)` / `UnlockItemByGUID(itemGUID)`

Lock or unlock an item on this client, by location or by item GUID. A locked
item shows greyed out, `C_Item.IsLocked` and `GetContainerItemInfo` report it as
locked, and `ITEM_LOCK_CHANGED` fires. The server does not know about the lock.

The game also locks an item while it moves, trades or mails it, and unlocks it
when that finishes. Both kinds of lock are the same: an unlock clears either.

An empty or invalid location raises a usage error. A GUID that names no loaded
item changes nothing.

```lua
local location = ItemLocation:CreateFromBagAndSlot(0, 1)
C_Item.LockItem(location)
C_Item.IsLocked(location)   -- true
C_Item.UnlockItem(location)
```

## Item confirmations

These answer the dialogs the game opens before it does something to an item
that you might not want: bind it, replace its enchant, or end its refund or
trade window. Each takes effect on the item the dialog is about. They are the
calls the standard dialogs make when you click Accept.

| Function | Dialog it answers |
|---|---|
| `C_Item.ConfirmBindOnUse()`, `C_Item.ConfirmOnUse()`, `C_Item.ConfirmNoRefundOnUse()` | Using the item binds it to you (`USE_BIND_CONFIRM`). Uses the item. |
| `C_Item.BindEnchant()`, `C_Item.ActionBindsItem()` | The enchant binds the item to you (`BIND_ENCHANT`). Applies the enchant. |
| `C_Item.ReplaceEnchant()` | The enchant replaces the item's enchant (`REPLACE_ENCHANT`). |
| `C_Item.ReplaceTradeEnchant()` | The same, on the item in the trade window (`TRADE_REPLACE_ENCHANT`). |
| `C_Item.EndRefund(type)` | The change ends the item's refund window (`END_REFUND`). `type` is the event's argument: `1` for an enchant, `2` for gems. |
| `C_Item.EndBoundTradeable(type)` | The change ends the item's trade window (`END_BOUND_TRADEABLE`). `type` is the event's argument: `"itemenchant"`, `"gem"` or `"spellenchant"`. |

Applying an enchant casts a spell, so these are protected like
`C_Item.UseItemByName`.

## `C_Item.CanBeRefunded(itemLocation)`

Returns `true` while you can still sell the item back to a vendor for a full
refund: you bought it with a refund, it has no enchant, and less than two hours
of play time have passed since you bought it. An empty or invalid location
raises a usage error.

## `C_Item.DoesItemMatchTargetEnchantingSpell(itemLoc)`

Returns `true` when the spell that waits for you to choose a target can go
on the item at `itemLoc`. These rules apply:

- A guild charter or an arena charter never matches.
- When the spell can go only on some classes, subclasses or equipment
  slots of item, the item must be one of them. An enchanting vellum of the
  kind that the enchant names also matches.
- When the spell has a minimum or a maximum item level, the level of the
  item must agree with it.

The function returns `false` when no spell waits. It does not check that
the spell is an enchant, so call
[`C_Spell.TargetSpellIsEnchanting`](Spell.md#c_spellgettargetspellid--c_spelltargetspellisenchanting)
first. If `itemLoc` is not an item location, or if no item is at that
location, the function raises the error
`Usage: local matchesTargetEnchantingSpell = C_Item.DoesItemMatchTargetEnchantingSpell(itemLoc)`.

A `true` result does not make sure that the enchantment goes on the item.
The server makes its own checks, and it can refuse.

```lua
-- Dim each backpack slot that the oil cannot go on:
if C_Spell.TargetSpellIsEnchanting() then
    for slot = 1, C_Container.GetContainerNumSlots(0) do
        local loc = ItemLocation:CreateFromBagAndSlot(0, slot)
        if C_Item.DoesItemExist(loc) and not C_Item.DoesItemMatchTargetEnchantingSpell(loc) then
            -- dim this button
        end
    end
end
```

## `GetInventoryItemRepairCost(invSlot)`

Returns the copper it costs to repair the item you have equipped in
`invSlot`. It's the same value `GameTooltip:SetInventoryItem` returns
third.

```lua
local cost = GetInventoryItemRepairCost(INVSLOT_CHEST)
if cost > 0 then
    print(GetCoinTextureString(cost))
end
```

Returns `0` for an empty slot and for an item that doesn't need or
can't take repair. While a merchant window is open, the cost includes
that merchant's reputation discount; otherwise it's the full price.

## `GetItemInfo(item)` cache misses

When the item is not in the cache, `GetItemInfo` asks the server for it.
The call still returns `nil`, but later calls return the item data, and
[`GET_ITEM_INFO_RECEIVED`](Events.md#get_item_info_received-event) fires when the
reply arrives.

# Container

## `C_Container.SwapItems(srcBag, srcSlot, dstBag, dstSlot)`

Swaps the contents of two bag slots in a single call, without involving the
cursor. The destination may be empty (the item moves there) or occupied (the
two items trade places).

```lua
-- Move the item in bag 1 slot 3 to the first backpack slot.
C_Container.SwapItems(1, 3, 0, 1)
```

`bagID` matches `GetContainerItemInfo`, and `slot` is 1-based:

| `bagID` | Container |
|---------|-----------|
| `-2` | Keyring |
| `-1` | Bank, main window |
| `0` | Backpack |
| `1`–`4` | Equipped bags |
| `5`–`11` | Bank bags |

Bank-side slots work only while the bank window is open — the client has no
copy of what's in the bank before you open it, so calls naming a bank slot
return `false` until then.

Returns `true` once the request is sent, `false` if it couldn't be built —
an out-of-range bag or slot, a bag you don't have equipped, an empty source
slot, or the same slot given as both source and destination. A `true` return
means the request went out, not that it succeeded: the result arrives as
`BAG_UPDATE`, or as the usual error message if the server refuses.

```lua
-- Compact a bag by pulling items down into the free slots ahead of them.
local function Compact(bag)
    local free = {}
    for slot = 1, GetContainerNumSlots(bag) do
        if not GetContainerItemID(bag, slot) then
            free[#free + 1] = slot
        elseif #free > 0 then
            C_Container.SwapItems(bag, slot, bag, table.remove(free, 1))
            free[#free + 1] = slot
        end
    end
end
```

Each call is one request, so a loop like that sends several at once and the
server applies them in order. Nothing is read back between them — decide every
slot from your own bookkeeping rather than re-reading the bag mid-loop, since
those reads still show the pre-swap state.

## `C_Container.MoveItem(srcBag, srcSlot, dstBag, dstSlot, count)`

Splits `count` items off the stack in the source slot and places them in the
destination, in one call, without involving the cursor.

```lua
-- Move 5 of the stack in bag 2 slot 1 into backpack slot 4.
C_Container.MoveItem(2, 1, 0, 4, 5)
```

The destination may be empty (the split lands there) or hold more of the same
item (the split merges into it, up to its max stack). A destination holding a
different item, or one without room for all `count`, is refused outright —
nothing partial happens. Passing the entire source stack as `count` moves the
whole thing.

Bags and slots follow the same convention as
[`SwapItems`](#c_containerswapitemssrcbag-srcslot-dstbag-dstslot), including
the bank and keyring. Returns `true` once the request is sent, `false` if it
couldn't be built — everything `SwapItems` rejects, plus a `count` below 1 or
larger than the source stack.

Batching has one extra caveat over `SwapItems`: `count` is checked against the
source stack as the client currently knows it. Several calls in one frame get
no server replies in between, so those counts are still pre-batch values while
your own model has moved on. Drive a batch from your own bookkeeping.

## `C_Container.GetContainerItemRepairCost(bagID, slot)`

Returns the copper it costs to repair the item in a bag slot. It's the
same value `GameTooltip:SetBagItem` returns as its repair cost.

```lua
local cost = C_Container.GetContainerItemRepairCost(0, 1)  -- backpack slot 1
```

`bagID` is `0` for the backpack, `1`–`4` for your bags, `-1` for the
bank, `5`–`11` for bank bags and `-2` for the keyring; bank slots only
resolve while the bank is open. Returns `0` for an empty slot and for an
item that doesn't need or can't take repair. While a merchant window is
open, the cost includes that merchant's reputation discount.

## `C_Container.CalculateTotalNumberOfFreeBagSlots()`

Returns how many empty slots you have across your backpack and four
bags.

```lua
if C_Container.CalculateTotalNumberOfFreeBagSlots() == 0 then
    print("Your bags are full")
end
```

Only general-purpose bags count. Profession bags (herb, mining, soul
shard, quiver, ammo pouch and so on) are left out, since most items can't
go in them. The bank isn't included.

## `Enum.BagIndex`

The numbers the bag functions use for each container:

| Field | Value | Container |
|---|---|---|
| `Keyring` | `-2` | Keyring |
| `Bank` | `-1` | Bank, main window |
| `Backpack` | `0` | Backpack |
| `Bag_1` – `Bag_4` | `1` – `4` | Equipped bags |
| `BankBag_1` – `BankBag_7` | `5` – `11` | Bank bags |

Bank bags are only visible while the bank window is open. Until then they read
as empty bag slots.

## `C_Container.GetContainerNumSlots(bagID)`

Returns how many slots a container has: 16 for the backpack, 28 for the bank,
32 for the keyring, and the bag's own size for a bag. Returns `0` for an empty
bag slot and for a number that names no container.

```lua
for bag = Enum.BagIndex.Backpack, NUM_BAG_SLOTS do
    for slot = 1, C_Container.GetContainerNumSlots(bag) do
        -- ...
    end
end
```

## `C_Container.GetContainerItemInfo(bagID, slot)`

Returns a table describing the item in a bag slot, or nothing for an empty
slot:

| Field | Meaning |
|---|---|
| `iconFileID` | The item's icon texture |
| `stackCount` | How many items are in the stack |
| `isLocked` | The item is locked by a move, trade or mail in progress |
| `quality` | The item's quality (`Enum.ItemQuality`); `nil` while the item isn't cached |
| `isReadable` | The item has text to read |
| `hasLoot` | The item can be opened to loot it |
| `hyperlink` | The item's link, with its enchant, gems and suffix |
| `isFiltered` | The bag search (`SetItemSearch`) hides the item |
| `hasNoValue` | The item has no sell price |
| `itemID` | The item's ID |
| `isBound` | The item is soulbound or bound to your account |
| `itemName` | The item's name, with its random suffix; `""` while the item isn't cached |

An item that isn't cached yet is requested, so `GET_ITEM_INFO_RECEIVED` follows.

```lua
local info = C_Container.GetContainerItemInfo(0, 1)
if info then
    print(info.hyperlink, info.stackCount)
end
```

## `C_Container.GetContainerItemID(bagID, slot)` / `HasContainerItem(bagID, slot)` / `GetContainerItemLink(bagID, slot)`

- `GetContainerItemID` returns the item's ID, or nothing for an empty slot.
- `HasContainerItem` returns `true` when the slot holds an item.
- `GetContainerItemLink` returns the item's link, with its enchant, gems and
  suffix, or `nil` for an empty slot.

## `C_Container.GetContainerItemDurability(bagID, slot)`

Returns `durability, maxDurability` for the item in a bag slot. Returns nothing
for an empty slot and for an item without durability.

## `C_Container.GetContainerItemGems(bagID, slot)`

Returns a table of the gems socketed into the item in a bag slot: keys `1` to
`3` are the sockets, each holding the gem's itemID, or `nil` when that socket
is empty. The table is empty for an empty slot.

```lua
local gems = C_Container.GetContainerItemGems(0, 1)
for socket = 1, 3 do
    if gems[socket] then
        print(socket, GetItemInfo(gems[socket]))
    end
end
```

## `C_Container.GetContainerItemQuestInfo(bagID, slot)`

Returns a table with the quest state of the item in a bag slot:

| Field | Meaning |
|---|---|
| `isQuestItem` | The item is a quest item |
| `questID` | The quest the item starts, or `nil` |
| `isActive` | That quest is already in your quest log |

The table is always returned. An empty slot, or an item that isn't cached yet,
gives `false`, `nil`, `false`; the item is requested.

## `C_Container.GetContainerItemCooldown(bagID, slot)` / `GetItemCooldown(itemID)`

Both return `startTime, duration, enable`, the same values as
`GetSpellCooldown`: `startTime` and `duration` are in seconds on `GetTime()`'s
clock, and `enable` is `0` while the cooldown waits for something to end. They
return `0, 0, 0` when there is no cooldown.

`GetContainerItemCooldown` reads the item in a bag slot. An item whose charges
have run out has no cooldown. `GetItemCooldown` takes an itemID: it uses an
equipped item of that ID if it has an on-use enchant, and otherwise the item's
own spell.

## `C_Container.GetContainerNumFreeSlots(bagID)` / `GetContainerFreeSlots(bagID)`

`GetContainerNumFreeSlots` returns `numFreeSlots, bagFamily`. `bagFamily` is
the bag's item family (`0` for a general-purpose bag, the backpack, the bank
and the keyring). For a container that isn't there, it returns `0, nil`.

`GetContainerFreeSlots` returns a table of the empty slots' numbers, in order.
The table is empty for an empty bag slot.

```lua
local free = C_Container.GetContainerFreeSlots(0)
if #free > 0 then
    C_Container.SwapItems(1, 1, 0, free[1])
end
```

The bank counts only while the bank window is open: until then
`GetContainerNumFreeSlots(-1)` returns `0, nil` and `GetContainerFreeSlots(-1)`
returns nothing.

## `C_Container.ContainerIDToInventoryID(bagID)`

Returns the inventory slot an equipped bag or bank bag sits in, for use with
the `*InventoryItem*` functions: `20`–`23` for bags `1`–`4`, and `68`–`74` for
bank bags `5`–`11`. Returns nothing for any other container.

```lua
local slot = C_Container.ContainerIDToInventoryID(1)
print(GetInventoryItemLink("player", slot))  -- your first bag
```

## `C_Container.GetBagName(bagID)`

Returns the name of a container: "Backpack" for the backpack, and the bag
item's name for an equipped bag or bank bag. Returns `nil` for the bank, the
keyring, an empty bag slot, and a bag that isn't cached yet.

## `C_Container.GetContainerItemPurchaseInfo(bagID, slot, isEquipped)`

Returns what you paid for an item you can still sell back for a full refund:

| Field | Meaning |
|---|---|
| `money` | The copper it cost |
| `itemCount` | How many kinds of item it cost (see `GetContainerItemPurchaseItem`) |
| `refundSeconds` | Seconds of played time left to sell it back |
| `currencyCount` | How many currencies it cost: honor points, arena points, or both (see `GetContainerItemPurchaseCurrency`) |
| `hasEnchants` | Always `false`: an enchanted item can't be refunded |

Returns nothing for an item that can't be refunded: one bought without a
refund, one you enchanted, or one whose two-hour refund window has passed.
With `isEquipped` set to `true`, `slot` is an equipment slot (1–19) and `bagID`
is not used. `isEquipped` is required.

## `C_Container.GetContainerItemPurchaseItem(bagID, slot, index, isEquipped)` / `GetContainerItemPurchaseCurrency(bagID, slot, index, isEquipped)`

The parts of a refundable item's price, by `index` from 1:

- `GetContainerItemPurchaseItem` returns the `index`th item it cost, as
  `{ iconFileID, itemCount, hyperlink }`. `hyperlink` is `""` while that item
  isn't cached; the call requests it.
- `GetContainerItemPurchaseCurrency` returns the `index`th currency it cost, as
  `{ iconFileID, currencyCount, name }`: honor points first, then arena points.

Both return nothing for an `index` past the last cost and for an item that
can't be refunded.

```lua
local function DescribeRefund(bag, slot)
    local info = C_Container.GetContainerItemPurchaseInfo(bag, slot, false)
    if not info then return end
    print(GetCoinTextureString(info.money))
    for i = 1, info.itemCount do
        local cost = C_Container.GetContainerItemPurchaseItem(bag, slot, i, false)
        print(cost.itemCount, cost.hyperlink)
    end
    for i = 1, info.currencyCount do
        local cost = C_Container.GetContainerItemPurchaseCurrency(bag, slot, i, false)
        print(cost.currencyCount, cost.name)
    end
end
```

## `C_Container.ContainerRefundItemPurchase(bagID, slot [, isEquipped])`

Sells a refundable item back to the merchant whose window is open, for a full
refund. With `isEquipped` set to `true`, `slot` is an equipment slot (1–19).
With no merchant open, or an item that was bought without a refund, it shows an
error message instead.

## `C_Container.PickupContainerItem(bagID, slot)`

Clicks a bag slot with the cursor, as a click on a bag button does:

- With an item on the cursor, the item goes into the slot. It changes places
  with an item already there, or the two stacks merge. A stack split with
  `SplitContainerItem` moves only the split part. Clicking the slot the item
  came from puts it back.
- With an item from a merchant's window on the cursor, buys one into the slot.
  With an item from the guild vault, withdraws it into the slot. Onto a stack
  of the same item, it withdraws only as many as the stack has room for.
- With an empty cursor, picks up the item in the slot. With the repair cursor
  at a merchant who repairs, it repairs the item instead, or says you can't
  pay for it. While you are wrapping a gift, it wraps the item.

The bank's own slots (`bagID` `-1`) need the bank window open. A locked item
(one that a move, trade or mail has not finished with) stays where it is.

```lua
-- Move the first backpack item into bag 1, slot 1.
C_Container.PickupContainerItem(0, 1)
C_Container.PickupContainerItem(1, 1)
```

## `C_Container.SplitContainerItem(bagID, slot, amount)`

Puts `amount` items from the stack in a slot on the cursor. Drop them with
`PickupContainerItem`. An `amount` equal to the stack picks up the whole stack.
Nothing happens for an `amount` below 1 or above the stack, or for a locked
item.

## `C_Container.UseContainerItem(bagID, slot [, unitToken, bankType, reagentBankOpen])`

Right-clicks a bag item. First the cursor is cleared. Then, in this order:

1. A spell that waits for an item target (an enchant, for example) takes the
   item.
2. The repair cursor at a merchant who repairs repairs the item.
3. A bank item (`bagID` `-1` or `5`–`11`) goes into your bags. With the bank
   open, an item in your bags goes into the bank.
4. An open merchant buys the item.
5. The send tab of an open mailbox attaches the item to the mail.
6. The auctions tab of an open auction house puts the item in the sell slot.
7. An open trade adds the item. When the other player has an item in the
   "will not be traded" slot, an enchanting item (an enchant scroll or oil,
   or something that opens a lock) is used on that item instead.
8. An open guild vault takes the item.
9. Gear that you can equip and that starts no quest is equipped.
10. Any other item is used on the unit `unitToken` names, or on your target
    without one.

A `unitToken` that names no unit makes the call do nothing. `bankType`
(`Enum.BankType`: `0` to `2`) and `reagentBankOpen` are read but change
nothing: your character has only one bank. Nothing happens for a locked item.

```lua
C_Container.UseContainerItem(0, 1)           -- use or equip the first backpack item
C_Container.UseContainerItem(0, 2, "focus")  -- use the second one on your focus
```

## `C_Container.SocketContainerItem(bagID, slot)`

Opens the socketing window on an item that has sockets. Returns `true` when
it opens the window. Returns `false` for an empty slot, a locked item, and an
item with no sockets.

## `C_Container.ShowContainerSellCursor(bagID, slot)`

Shows the merchant's sell cursor while the mouse is over a bag item. Call it
from the item button's `OnEnter` while a merchant's window is open. Nothing
changes for an empty slot or a locked item, while a spell waits for a target,
or while the cursor shows anything other than the normal pointer.

## `C_Container.SetBagPortraitTexture(texture, bagID)`

Puts the round portrait of a bag's icon on `texture`, a `Texture`. `bagID` is
an equipped bag (`1`–`4`), or a bank bag (`5`–`11`) while the bank window is
open. The texture is cleared first, so an empty bag slot leaves it empty.
Any other `bagID` changes nothing.

```lua
C_Container.SetBagPortraitTexture(MyBagFramePortrait, 1)
```

## `C_Container.SetItemSearch(searchString)`

Sets the bag search, one search for every bag and the bank. `""` clears it.
When the search changes, `INVENTORY_SEARCH_UPDATE` fires. The search stays set
through `/reload` and is cleared when you log out.

An item matches when the search text is part of any of these:

- the name of an equipment set that holds that very item;
- the item's name, with its random suffix;
- its subclass ("Bow", "Cloth"), except for cloaks and for axes, maces,
  polearms, swords, staves, fist weapons, daggers and spears;
- a stat that `GetItemStats` reports for it ("Stamina", "Red Socket");
- a bag type it can go in ("Herbs", "Keys");
- its equip slot ("Head", "Two-Hand").

Case does not matter, and in French, German, Spanish and Russian clients
neither do accents. An item that isn't cached yet always matches. The search
does not run again when the item's data arrives: read the bags again on
`BAG_UPDATE` and `INVENTORY_SEARCH_UPDATE`.

`GetContainerItemInfo`'s `isFiltered` is `true` for an item the search hides.

```lua
local box = CreateFrame("EditBox", nil, MyBagFrame, "InputBoxTemplate")
box:SetScript("OnTextChanged", function(self) C_Container.SetItemSearch(self:GetText()) end)

local f = CreateFrame("Frame")
f:RegisterEvent("INVENTORY_SEARCH_UPDATE")
f:SetScript("OnEvent", function()
    for slot = 1, C_Container.GetContainerNumSlots(0) do
        local info = C_Container.GetContainerItemInfo(0, slot)
        MyBagFrame.buttons[slot]:SetAlpha(info and info.isFiltered and 0.3 or 1)
    end
end)
```

## `C_Container.IsContainerFiltered(bagID)`

Returns `true` when a bag search is set and no item in the container matches
it. An empty bag, the bank while its window is closed, and a `bagID` that
names no container all return `true`. Returns `false` while no search is set.

## `C_Container.SortBags()`

Sorts the backpack and the equipped bags. Stacks of the same item are merged
first, then the items are arranged in this order:

1. Hearthstone
2. Gear (weapons and armor), grouped by equip slot, better quality first
3. Consumables
4. Glyphs
5. Reagents
6. Trade goods and gems
7. Quest items
8. Everything else: epic, then rare, uncommon and the rest
9. Junk (poor quality), which collects at the end of the last bag

Within a group, items sort by type, subtype and name, then the fuller stack
first, then the one with more charges left first. An item that fits a
specialty bag (herb bag, soul bag, quiver, ammo pouch, and so on) goes there
first. With [`SetSortBagsRightToLeft`](#c_containersetsortbagsrighttoleftenable--getsortbagsrighttoleft)
on, the sort starts in the last bag instead, each bag still filled from its
first slot, and junk collects at the end of the backpack. With
[`SetBackpackAutosortDisabled`](#c_containersetbackpackautosortdisableddisable--getbackpackautosortdisabled)
on, the backpack is left as it is and only the bags are sorted.

The [bag slot flags](#c_containergetbagslotflagbagindex-flag--setbagslotflagbagindex-flag-isset)
steer the sort too. A bag with `DisableAutoSort` is left as it is. A bag
assigned an item type takes those items first, from its first slot, and other
items only once the unassigned bags are full:

| Flag | Items it takes |
|---|---|
| `ClassEquipment` | Weapons and armor |
| `ClassConsumables` | Consumables |
| `ClassProfessionGoods` | Trade goods and gems |
| `ClassJunk` | Poor-quality items |
| `ClassQuestItems` | Quest items |
| `ClassReagents` | Reagents |

A specialty bag takes the items that fit it, whatever it is assigned.

The sort takes a moment: the items grey out while they move, as when you drag
them, and `BAG_UPDATE` fires as they land. Locked items (on the cursor, in a
trade) stay where they are, except that an item held on the cursor is put back
in its slot first. A call while a sort is running does nothing, and so does a
call in combat or while you are dead.

```lua
local button = CreateFrame("Button", nil, ContainerFrame1, "UIPanelButtonTemplate")
button:SetText("Sort")
button:SetScript("OnClick", function() C_Container.SortBags() end)
```

## `C_Container.SortBankBags()`

Sorts the bank and the bank bags in the same order as `SortBags`, while the
bank window is open; otherwise it does nothing. With
[`SetBankAutosortDisabled`](#c_containersetbankautosortdisableddisable--getbankautosortdisabled)
on, the bank's own 28 slots are left as they are and only the bank bags are
sorted. A call while a bag or bank sort is running does nothing.

## `C_Container.SetSortBagsRightToLeft(enable)` / `GetSortBagsRightToLeft()`

Sets or returns whether `SortBags` and `SortBankBags` start in the last bag
and work back to the backpack (or the bank's own slots). Each bag still fills
from its first slot; junk collects at the end of the backpack (or bank). Off
by default. Saved for the character; the next sort uses it.

## `C_Container.SetBackpackAutosortDisabled(disable)` / `GetBackpackAutosortDisabled()`

Sets or returns whether `SortBags` leaves the backpack alone. Off by default.
Saved for the character.

## `C_Container.SetBankAutosortDisabled(disable)` / `GetBankAutosortDisabled()`

Sets or returns whether `SortBankBags` leaves the bank's own slots alone. Off
by default. Saved for the character.

```lua
C_Container.SetBackpackAutosortDisabled(true) -- keep the backpack as arranged
C_Container.SortBags()                         -- sorts bags 1 to 4 only
```

## `Enum.BagSlotFlags`

| Field | Value |
|---|---|
| `DisableAutoSort` | `0x1` |
| `ClassEquipment` | `0x2` |
| `ClassConsumables` | `0x4` |
| `ClassProfessionGoods` | `0x8` |
| `ClassJunk` | `0x10` |
| `ClassQuestItems` | `0x20` |
| `ExcludeJunkSell` | `0x40` |
| `ClassReagents` | `0x80` |
| `ExpansionCurrent` | `0x100` |
| `ExpansionLegacy` | `0x200` |

`LE_BAG_FILTER_FLAG_IGNORE_CLEANUP` (1), `LE_BAG_FILTER_FLAG_EQUIPMENT` (2),
`LE_BAG_FILTER_FLAG_CONSUMABLES` (3), `LE_BAG_FILTER_FLAG_TRADE_GOODS` (4),
`LE_BAG_FILTER_FLAG_JUNK` (5) and `NUM_LE_BAG_FILTER_FLAGS` (5) are the older
numbering of the first five.

## `C_Container.GetBagSlotFlag(bagIndex, flag)` / `SetBagSlotFlag(bagIndex, flag, isSet)`

Flags belong to a bag slot: an equipped bag (`bagIndex` 1 to 4) or a bank bag
(5 to 11). They stay with the slot when you change the bag in it, and are
saved for the character. `flag` is one `Enum.BagSlotFlags` value or several
added together.

`GetBagSlotFlag` returns `true` when any of the flags in `flag` is set.
`SetBagSlotFlag` sets them, or clears them when `isSet` is `false`. Any other
`bagIndex` has no flags: `GetBagSlotFlag` returns `false` and `SetBagSlotFlag`
does nothing.

A change fires `BAG_SLOT_FLAGS_UPDATED` with the bag's `bagIndex`, or
`BANK_BAG_SLOT_FLAGS_UPDATED` with the bank bag's number (1 to 7, its
`bagIndex` minus 4).

`DisableAutoSort` and the six item-type flags steer
[`SortBags`](#c_containersortbags) and `SortBankBags`. `ExcludeJunkSell`,
`ExpansionCurrent` and `ExpansionLegacy` are stored and returned, and change
nothing.

```lua
-- Bag 4 holds consumables, bag 3 is never sorted.
C_Container.SetBagSlotFlag(4, Enum.BagSlotFlags.ClassConsumables, true)
C_Container.SetBagSlotFlag(3, Enum.BagSlotFlags.DisableAutoSort, true)
C_Container.SortBags()
```

## `C_Container.IsBagSlotFlagEnabledOnOtherBankBags(bagIndex, flagIndex)`

Returns `true` when a bank bag slot has the flag numbered `flagIndex`,
counting the `Enum.BagSlotFlags` bits from 1 (`DisableAutoSort` is 1,
`ClassEquipment` 2, and so on). It skips the bank bag whose number is
`bagIndex`, so pass the bank bag's number (1 to 7), not its `bagIndex`.

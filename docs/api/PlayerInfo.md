# PlayerInfo

## `C_PlayerInfo.CanUseItem(item)`

Returns `true` iff the local player meets the item's use/equip requirements — the
"is the item red in the tooltip" gate. This is distinct from `IsUsableItem`
(whether the item's on-use ability is castable right now). `item` is an item ID,
link or name. Any other value raises
`Usage: local isUseable = C_PlayerInfo.CanUseItem(itemID)`; an unknown item
returns `false`.

```lua
C_PlayerInfo.CanUseItem(6948)    -- Hearthstone → true (no requirements)
C_PlayerInfo.CanUseItem(12640)   -- Lionheart Helm (plate) → true on a Warrior, false on a Mage
C_PlayerInfo.CanUseItem(49623)   -- Shadowmourne → false below level 80 / without the weapon skill
```

All of these must pass:

- **Proficiency** — the player is trained in the item's weapon/armor subclass
  (the plate-on-a-Mage gate).
- **Required level** — `RequiredLevel <= player level`.
- **Class / race** — the item's allowable-class and allowable-race masks include
  the player.
- **Required skill** — the player has the item's skill line at rank ≥ required
  (e.g. a mount "Requires Riding (150)").
- **Required spell** — the player knows the item's prerequisite spell (e.g. a
  crafting specialization "Requires Armorsmith").
- **Required reputation** — the player's standing with the item's faction reaches
  the required reaction band.

An item that is not cached yet returns `false` and does not start a load;
call `GetItemInfo` on it first if needed.

## `C_PlayerInfo.GetAlternateFormInfo()`

Returns `hasAlternateForm, inAlternateForm`: whether the player's race has
a second form, and whether the player is in it. No race has one, so both
are `false`.

## `C_Glue.IsOnGlueScreen()`

`true` at the login and character screens, `false` in the world.

## `GetSheathState()`

Returns which kind of weapon you have drawn:

| Value | Meaning |
|---|---|
| `1` | None: your weapons are put away. |
| `2` | A melee weapon is drawn. |
| `3` | A ranged weapon is drawn. |

```lua
if GetSheathState() == 3 then
    -- the ranged weapon is out
end
```

Returns `nil` before you've entered the world. A `ToggleSheath()` shows up
right away. To change the state, use `ToggleSheath()`.

## `GetShapeshiftFormID()`

Returns the ID of your current shapeshift form, stance or stealth, or
`nil` when you aren't in one.

| Class | Form IDs |
|---|---|
| Druid | `1` Cat, `2` Tree of Life, `3` Travel, `4` Aquatic, `5` Bear, `8` Dire Bear, `27` Swift Flight, `29` Flight, `31` Moonkin |
| Warrior | `17` Battle, `18` Defensive, `19` Berserker |
| Shaman | `16` Ghost Wolf |
| Rogue | `13` Shadow Dance, `30` Stealth |
| Priest | `28` Shadowform, `32` Spirit of Redemption |
| Warlock | `22` Metamorphosis |

```lua
if GetShapeshiftFormID() == 1 then
    -- in Cat Form
end
```

Returns `nil` before you've entered the world. A `CancelShapeshiftForm()`
shows up right away. `UPDATE_SHAPESHIFT_FORM` fires when the form changes.

## `GetAverageItemLevel()`

Returns `avgItemLevel, avgItemLevelEquipped, avgItemLevelPvp`.

- `avgItemLevel` is the average item level of the best gear that you own
  and can use: your equipped items, your bags, the bank and the bank
  bags. The bank window does not have to be open.
- `avgItemLevelEquipped` is the average item level of the items that you
  wear.
- `avgItemLevelPvp` is the same as `avgItemLevel`. Items have no separate
  PvP item level.

```lua
local overall, equipped = GetAverageItemLevel()
print(("Item level %d (equipped %d)"):format(overall, equipped))
```

An item counts only if you can use it. An item that is red in its tooltip
does not count. Shirts, tabards, bags, quivers and ammo do not count.

The function keeps the best item for each kind of slot. For rings,
trinkets, one-hand weapons and two-hand weapons it also keeps the second
best, because you can wear two of them. Each item counts in one slot
only. An empty slot counts as item level 0.

The average uses the better of two weapon choices:

- One-hand: the main hand and the off hand, divided over 17 slots.
- Two-hand: the best two-hand weapon, divided over 16 slots.

The main hand and the off hand come from the weapons that you can hold
together. If you can dual wield, the off hand can be a second one-hand
weapon. With Titan's Grip, both hands can hold a two-hand weapon. If you
cannot dual wield, the off hand is a shield or an off-hand item.

If the data for an item is not loaded, the function requests it. Until
all of it loads, the function returns the last result, or `0, 0, 0`
before the first one. `PLAYER_AVG_ITEM_LEVEL_UPDATE` fires when the new
result is ready.

## `PLAYER_AVG_ITEM_LEVEL_UPDATE` event

Payload: *(none)*

Fires when the values that `GetAverageItemLevel` returns change. Your
gear changes them when you equip, remove, buy, sell, loot or move an
item. Your level, spells, skills and reputation change them when they
change which items you can use or which weapons you can hold together.
The event also fires when the data of a requested item loads, and once
after login or `/reload` when the first result is ready (unless all of
its values are 0). It fires at most once per frame, at the end of the
frame.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_AVG_ITEM_LEVEL_UPDATE")
f:SetScript("OnEvent", function()
    local overall, equipped = GetAverageItemLevel()
    print(overall, equipped)
end)
```

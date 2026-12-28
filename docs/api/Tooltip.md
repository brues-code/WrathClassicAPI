# Tooltip

These are methods on every `GameTooltip` (call them with `:`), like
`:SetSpellByID` and `:GetSpell`.

## `GameTooltip:HasSpell()`

Returns `true` iff the tooltip is currently displaying a spell.
Equivalent to `(self:GetSpell()) ~= nil` but cheaper.

```lua
GameTooltip:SetSpellByID(133)
GameTooltip:HasSpell()  -- true
GameTooltip:Hide()
GameTooltip:HasSpell()  -- false
```

## `GameTooltip:HasItem()`

Returns `true` iff the tooltip is currently displaying an item.
Same shape as `:HasSpell()`; reads the item-state slot.

## `GameTooltip:GetItem()` — itemID

Returns a third value after `name, link`: the `itemID` of the item that the
tooltip shows. Returns nothing if the tooltip does not show an item.

```lua
GameTooltip:SetItemByID(6948)
local name, link, itemID = GameTooltip:GetItem()  -- "Hearthstone", link, 6948
```

## `GameTooltip:HasUnit()`

Returns `true` iff the tooltip is currently displaying a unit.
Reads the engine's unit-GUID slot on the tooltip frame and returns
true if either GUID half is non-zero.

## `GameTooltip:HasGameObject()`

Returns `true` if the tooltip is showing a gameobject (a chest, herb,
mining node, mailbox, and so on — from the mouseover in the world).

## `GameTooltip:GetGameObject()`

Returns `name, id, guid` for the gameobject that the tooltip shows:

- `name` — the gameobject's name, or `""` if the client has not yet
  received its data.
- `id` — the gameobject's entry (template) ID.
- `guid` — the GUID string, in the same `"0x…"` form as `UnitGUID`.

Returns nothing if the tooltip does not show a gameobject, or if the
gameobject is no longer in range.

```lua
local name, id, guid = GameTooltip:GetGameObject()
```

## `OnTooltipSetGameObject` script

A tooltip script that fires each time a tooltip is filled with a
gameobject. Use it the same way as `OnTooltipSetUnit` / `OnTooltipSetItem`:
`SetScript`, `GetScript`, `HookScript` and XML `<Scripts>` all accept it.
The handler gets `self` (the tooltip).

```lua
GameTooltip:HookScript("OnTooltipSetGameObject", function(self)
    local _, id = self:GetGameObject()
    self:AddLine("Entry ID: " .. id)
    self:Show()
end)
```

## `GameTooltip:SetUnitAuraByAuraInstanceID(unit, auraInstanceID[, filter])`

Fills the tooltip with an aura on `unit`, named by its
[instance ID](UnitAuras.md#aura-instance-ids). The tooltip is the same one
`SetUnitAura` shows. `SetUnitBuffByAuraInstanceID` and
`SetUnitDebuffByAuraInstanceID` take the same arguments.

`filter` is an aura [filter](UnitAuras.md#filters). The tooltip is set only when the aura
passes it:

- `SetUnitAuraByAuraInstanceID` takes buffs and debuffs, unless `filter`
  names `HELPFUL` or `HARMFUL`.
- `SetUnitBuffByAuraInstanceID` takes buffs only.
- `SetUnitDebuffByAuraInstanceID` takes debuffs only.

Nothing is set when the unit has no aura with that ID, when the aura does not
pass the filter, or when the aura is one the buff frame never shows. A
missing `unit` or `auraInstanceID` raises a usage error.

```lua
button:SetScript("OnEnter", function(self)
    GameTooltip:SetOwner(self, "ANCHOR_BOTTOMRIGHT")
    GameTooltip:SetUnitAuraByAuraInstanceID(self.unit, self.auraInstanceID)
end)
```

## `GameTooltip:SetItemByID(itemID)`

Fills the tooltip with the item that has `itemID`. The item has no enchant,
gems or random suffix. If the client has not received the item's data yet,
the tooltip shows "Retrieving item information" and fills itself when the
data arrives.

Returns `true` when the tooltip shows something that changes over time,
such as a lock, else `false`. A non-number `itemID` raises a usage error.

```lua
GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
GameTooltip:SetItemByID(6948) -- Hearthstone
```

## `GameTooltip:SetInventoryItemByID(itemID)`

Fills the tooltip with the first item that has `itemID` in your
inventory, including its cooldown and charges. It searches your backpack,
then each bag, then your keyring, then the items you wear. Items in the
bank and broken items are not searched.

Returns `true` when the tooltip shows something that changes over time,
such as a running cooldown, else `false`. If you do not carry the item, it
returns `nil` and does not change the tooltip. A non-number `itemID` raises
a usage error.

```lua
GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
if GameTooltip:SetInventoryItemByID(6948) == nil then
    GameTooltip:SetItemByID(6948)
end
```

## `GameTooltip:SetItemByGUID(itemGUID)`

Fills the tooltip with the item that has `itemGUID` (the `"0x…"` string
that [`C_Item.GetItemGUID`](Item.md#c_itemgetitemguiditemlocation) returns),
including its enchants, gems, random suffix, cooldown and charges. The
item must be one the client knows: an item in your inventory or bank
(when the bank is open), or an item in a trade window.

Returns `true` when the tooltip shows the item. When no known item has
the GUID, it hides the tooltip and returns `false`. A non-string
`itemGUID` raises a usage error.

```lua
local guid = C_Item.GetItemGUID({equipmentSlotIndex = 16})
GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
GameTooltip:SetItemByGUID(guid)
```

## `GameTooltip:SetFrameStack([showHidden [, showRegions [, highlightIndexChanged]]])`

Fills the tooltip with every frame under the cursor, shows it, and returns the
highlighted frame or region. `/fstack` calls it to fill its tooltip.

- The first line is `DEBUG_FRAMESTACK` and the cursor position in UI units.
- The frames are grouped by strata from the top (one line per strata, such as
  `DIALOG`), then sorted by level from the top. Each line is the level in angle
  brackets and the frame's [debug name](Regions.md#regiongetdebugnamepreferparentkey):
  `"    <5> MyFrame"`.
- Shown frames are blue (`FRAMESTACK_FRAME_COLOR`). Frames that are not shown
  are grey (`FRAMESTACK_HIDDEN_COLOR`) and are listed only with `showHidden`.
  A frame that has never been shown has no position yet, so it is not listed.
- With `showRegions`, each frame's textures and font strings under the cursor
  follow the frame, indented four more spaces, in cyan
  (`FRAMESTACK_REGION_COLOR`). A frame that is not under the cursor but has a
  region that is gets a grey line of its own.
- Frames whose names start with `FrameStack` are left out, so the frame stack
  tooltip does not list itself.

One entry is highlighted: its line starts with `-->`. After the list come the
highlighted entry's anchors and source:

```
ANCHORS
   <1> TOPLEFT MyFrame TOPLEFT 0.00 0.00
   <2> BOTTOMRIGHT MyFrame BOTTOMRIGHT 0.00 0.00
SOURCE
   Interface\AddOns\MyAddon\Core.lua:42
```

Each anchor line has the point, the relative object's debug name (empty for
the screen), the relative point and the offsets in UI units. A point with no
relative object is written as `"   <%d> %s %.2f %f.2"`, so its y offset
ends in `.2` after six decimals. The source is
[`GetSourceLocation`](Regions.md#regiongetsourcelocation)'s text.

Only frames and regions smaller than the screen can be highlighted, and
`UIParent` and `WorldFrame` cannot. The highlight stays on the same position
in the list between calls. `highlightIndexChanged` moves it that many entries
down the list (negative: up). Past the last entry it wraps to the first, and
above the first it wraps to the last.

The return value is the highlighted frame or region, or nothing when no entry
can be highlighted. The tooltip's `OnTooltipSetFrameStack` script runs before
the tooltip shows, with the highlighted object (or `nil`) as its second
argument:

```lua
FrameStackTooltip:HookScript("OnTooltipSetFrameStack", function(self, highlightFrame)
    -- highlightFrame is the object marked "-->"
end)
local highlight = FrameStackTooltip:SetFrameStack(false, true, 1)
```

## `/fstack [showHidden [showRegions [showAnchors]]]`

`/fstack` (or `/framestack`) opens the frame stack tooltip, and closes it when
it is open. The tooltip lists what is under the cursor, as
[`GameTooltip:SetFrameStack`](#gametooltipsetframestackshowhidden--showregions--highlightindexchanged)
fills it, 10 times a second. It goes to the corner of the screen away from the
cursor.

- The highlighted frame or region gets a green box. Each of its anchors gets
  a yellow box on the object it is anchored to, with a small red square at
  the anchor point.
- Left Alt moves the highlight one entry down the list, Right Alt one entry
  up. The new highlight goes into the global `fsobj`, and the tooltip ends
  with a `fsobj = <debug name>` line.
- Shift turns the texture lines on and off. They come after the list: each
  texture of the highlighted object that is under the cursor, with its file
  path (`UnknownAsset` for a colour fill) and its texture coordinates when
  they are not the whole image.
- Ctrl-C copies the file path from the texture lines to the clipboard. With
  several textures, the last one is copied.
- Ctrl, pressed and released alone, opens the
  [table inspector](TableInspector.md#tinspect-expression) window `TableAttributeDisplay` on
  the highlighted object.

Each argument is on or off. Text that starts with a digit from `1` to `9`,
`y` or `t`, and `on` and `enabled`, are on. Text that starts with `0`, `n` or
`f`, and `off` and `disabled`, are off. Case is ignored. The arguments are:
list hidden frames (default off), list textures and font strings (default
on), and show the anchor boxes (default on). Opening the tooltip turns
`fstack_enabled` on. That change fires `FRAMESTACK_VISIBILITY_UPDATED`, and
on the next frame the tooltip opens again with the settings in the cvars
below. So the cvars, not the arguments, decide what the tooltip shows.

| Cvar | Default | What it does |
|---|---|---|
| `fstack_enabled` | `0` | `1` while the frame stack is open. Setting it opens or closes the frame stack. |
| `fstack_showhidden` | `0` | Lists hidden frames. |
| `fstack_showregions` | `1` | Lists textures and font strings. |
| `fstack_showanchors` | `1` | Shows the anchor boxes. |
| `fstack_showhighlight` | `1` | Shows the highlight box and the anchor boxes. |

`FRAMESTACK_VISIBILITY_UPDATED` (no payload) fires at the start of the next
frame after one or more of these cvars change.

The tooltip is `FrameStackTooltip`, from the Blizzard_DebugTools addon, which
`/fstack` loads. `FrameStackTooltip_Toggle(showHidden, showRegions,
showAnchors)` opens or closes it as `/fstack` does, and
`FrameStackTooltip_ToggleDefaults()` does the same with the cvar settings.
`FrameStackTooltip` is a callback registry with the events
`FrameStackOnHighlightFrameChanged` (with the new `fsobj`),
`FrameStackOnShow`, `FrameStackOnHide` and `FrameStackOnTooltipCleared`:

```lua
UIParentLoadAddOn("Blizzard_DebugTools")
FrameStackTooltip:RegisterCallback("FrameStackOnHighlightFrameChanged", function(owner, object)
    print("fsobj:", object and object:GetDebugName())
end, MyAddon)
```

## `GameTooltip:SetSpellByID(spellID)` for any spell

`SetSpellByID` shows a tooltip for any spell ID, including spells you
don't know and spells the spellbook doesn't list (profession recipes,
item-granted spells). For a spell you don't know, the tooltip has no
player-specific lines such as the cooldown remaining.

```lua
-- Works for any valid spellID, even if the player hasn't learned it:
GameTooltip:SetOwner(UIParent, "ANCHOR_PRELOAD")
GameTooltip:SetSpellByID(2657)  -- Smelt Copper — populates even on a non-miner
GameTooltip:Show()
```

## `GameTooltip:AddSpellByID(spellID [, isPet [, showSubtext]])`

Adds the tooltip of a spell below the lines that the tooltip already shows.
The tooltip does not clear first. The spell can be any spell ID, also a spell
that you did not learn.

| Argument | Type | Description |
|---|---|---|
| `spellID` | number | The ID of the spell. |
| `isPet` | boolean | If `true`, the cost, range and cooldown are those of your pet. The default is `false`. |
| `showSubtext` | boolean | If `true`, the rank shows to the right of the spell name. The default is `false`. |

Returns `true` when the added lines show something that changes over time,
such as the cooldown left. Otherwise, returns `false`. If no spell has this
ID, the call adds no lines and returns `false`.

If `spellID` is not a number, or is less than 0, the call raises an error.

The tooltip's `OnTooltipSetSpell` script runs after the lines are added.
`GetSpell` and [`HasSpell`](#gametooltiphasspell) still report the spell that
the tooltip showed before the call, or no spell if it showed none.

```lua
GameTooltip:SetOwner(UIParent, "ANCHOR_CURSOR")
GameTooltip:AddLine("Rank 3 grants:")
GameTooltip:AddSpellByID(133)  -- Fireball, below the header
GameTooltip:Show()
```

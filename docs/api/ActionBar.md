# ActionBar

An action slot is a number from `1` to `144`. Slots `1` to `120` are the
six pages of the main bar and the bonus bars, `121` to `132` are the bar a
vehicle, a possessed unit or a special form gives you, and `133` to `144`
are the totem bar.

## `C_ActionBar` action reads

Each function below takes the slot as `actionID`. A missing argument, or
one that is not a number from `0` to `4294967295`, raises the usage error.
For a slot outside `1` to `144`, a function returns nothing unless its
row says otherwise.

| Function | Returns |
|---|---|
| `C_ActionBar.HasAction(actionID)` | `true` when the slot holds an action. A macro that was deleted does not count |
| `C_ActionBar.GetActionTexture(actionID)` | the icon's texture path; `nil` for an empty slot |
| `C_ActionBar.GetActionText(actionID)` | the name of the slot's macro or equipment set; nothing for any other action |
| `C_ActionBar.UsesActionText(actionID)` | `true` when the slot holds a macro or an equipment set |
| `C_ActionBar.GetSpell(actionID)` | the spell the slot casts: its spell, its macro's spell, its item's use spell or its pet spell. `0` for none, and for a slot outside `1` to `144` |
| `C_ActionBar.IsItemAction(actionID)` | `true` when the slot holds an item, or a macro that shows an item |
| `C_ActionBar.GetItemActionOnEquipSpellID(actionID)` | the first spell the slot's item gives while you wear it; `nil` when there is none, the item is not cached yet, or the slot is outside `1` to `144` |
| `C_ActionBar.GetActionUseCount(actionID)` | how many of the slot's item you carry; `0` when the slot has no item |
| `C_ActionBar.GetActionDisplayCount(actionID [, maxDisplayCount, replacementString])` | the count text an action button shows (see below) |
| `C_ActionBar.GetActionCharges(actionID)` | a `SpellChargeInfo` table. No action has charges: `currentCharges`, `maxCharges`, `cooldownStartTime` and `cooldownDuration` are `0`, `chargeModRate` is `1`, `isActive` is `false` |
| `C_ActionBar.GetActionChargeDuration(actionID)` | a [duration object](Duration.md) of zero length |
| `C_ActionBar.GetActionCooldown(actionID)` | a [`SpellCooldownInfo`](Spell.md#c_spellgetspellcooldownspellidentifier--getspellcooldowndurationspellidentifier--ignoregcd) table: the cooldown of the slot's item, or else of the spell it casts. An item's cooldown has no `activeCategory`, `timeUntilEndOfStartRecovery` or `isOnGCD` |
| `C_ActionBar.GetActionCooldownDuration(actionID [, ignoreGCD])` | the same cooldown as a duration object. It has zero length when the cooldown is not active, or when `ignoreGCD` is `true` and the cooldown is the global cooldown |
| `C_ActionBar.IsUsableAction(actionID)` | `isUsable, isLackingResources`. `isUsable` is `true` when you can use the action now. `isLackingResources` is `true` when only your mana, rage, energy or runic power stops you |
| `C_ActionBar.IsActionInRange(actionID [, target])` | `true` or `false` for whether `target` is in range of the action. Without `target`, the macro's unit or your target is used. `nil` when there is no answer, for example with no target or an action that has no range. `target` is a unit token; any type but a string or a number raises the usage error |
| `C_ActionBar.HasRangeRequirements(actionID)` | `true` when the action's spell has a minimum or a maximum range |
| `C_ActionBar.IsCurrentAction(actionID)` | `true` while the action is in progress: its spell is cast or waits for a target, its item is in use, auto attack is on, or its pet mode or order is set |
| `C_ActionBar.IsAutoRepeatAction(actionID)` | `true` while the action's spell repeats, for example Auto Shot |
| `C_ActionBar.IsAttackAction(actionID)` | `true` when the action is the melee Attack |
| `C_ActionBar.IsEquippedAction(actionID)` | `true` when you wear the action's item |
| `C_ActionBar.IsConsumableAction(actionID)` | `true` when using the action uses up something: ammunition, a thrown weapon, an item's last charge, or a reagent |
| `C_ActionBar.IsStackableAction(actionID)` | `true` when the action's item stacks |
| `C_ActionBar.GetActionAutocast(actionID)` | `autocastAllowed, autocastEnabled` for a pet spell on the slot; `false, false` for any other action |
| `C_ActionBar.IsHelpfulAction(actionID, useNeutral)`, `C_ActionBar.IsHarmfulAction(actionID, useNeutral)` | `true` when the spell of a spell or item action is cast at friends (helpful) or at enemies (harmful). `IsHarmfulAction` also counts the Attack action and the repeating ranged attacks (Auto Shot, Shoot). When `useNeutral` is `true`, a spell that is neither also counts. `useNeutral` is required. `false` for a slot outside `1` to `144` |

`GetActionDisplayCount` shows a count for a consumable action, a stacking
item, or an action with no item that has a count. Above `maxDisplayCount`
(default `9999`) it shows `replacementString` (default `"*"`) instead. Any
other action shows `""`. `maxDisplayCount` must be a whole number and
`replacementString` a string or a number, else the call raises the usage
error.

```lua
local actionID = 1
if C_ActionBar.HasAction(actionID) then
    icon:SetTexture(C_ActionBar.GetActionTexture(actionID))
    count:SetText(C_ActionBar.GetActionDisplayCount(actionID))
    local isUsable, isLackingResources = C_ActionBar.IsUsableAction(actionID)
    icon:SetVertexColor(isUsable and 1 or 0.4, isUsable and 1 or 0.4, isLackingResources and 1 or 0.4)
end
```

The loss-of-control cooldown of an action is in
[Loss of Control](LossOfControl.md#loss-of-control-on-a-spell-or-action).

## `C_ActionBar` pages and bonus bars

| Function | Returns |
|---|---|
| `C_ActionBar.GetActionBarPage()` | the main bar page you chose, `1` to `6`. A bonus bar or the vehicle bar does not change it |
| `C_ActionBar.SetActionBarPage(pageIndex)` | nothing. Shows page `pageIndex` and fires `ACTIONBAR_PAGE_CHANGED` when the page changes. A page outside `1` to `6` raises an error. Addon code cannot change the page in combat |
| `C_ActionBar.GetBonusBarOffset()` | `0` with no bonus bar, `1` to `4` for a stance or form bar, `5` for the vehicle or possess bar |
| `C_ActionBar.HasBonusActionBar()` | `true` when `GetBonusBarOffset()` is not `0` |
| `C_ActionBar.IsPossessBarVisible()` | `true` while you possess a unit, other than by entering a vehicle |
| `C_ActionBar.GetBonusBarIndex()` | the page of the bonus bar, `7` to `11`; `0` with no bonus bar |
| `C_ActionBar.GetVehicleBarIndex()`, `C_ActionBar.GetTempShapeshiftBarIndex()`, `C_ActionBar.GetOverrideBarIndex()` | `11`: the vehicle, possess, form and override bars all use slots `121` to `132` |
| `C_ActionBar.GetMultiCastBarIndex()` | `12`: the totem bar, slots `133` to `144` |
| `C_ActionBar.GetExtraBarIndex()` | `19`. No action slots belong to it, and there is never an extra bar |
| `C_ActionBar.HasVehicleActionBar()` | `true` while a vehicle or a possessed unit gives you its abilities |
| `C_ActionBar.HasTempShapeshiftActionBar()` | `true` while your form gives you a bar of its own abilities |
| `C_ActionBar.HasOverrideActionBar()` | `true` while a spell set replaces your bar |
| `C_ActionBar.HasExtraActionBar()` | always `false` |
| `C_ActionBar.GetOverrideBarSkin()` | always `nil` |
| `C_ActionBar.ShouldOverrideBarShowHealthBar()`, `C_ActionBar.ShouldOverrideBarShowManaBar()` | always `false` |

To show the bar that is active, read the slots of its page: page `p`
holds slots `(p - 1) * 12 + 1` to `p * 12`.

## Special bar events

| Event | Payload | Fires |
|---|---|---|
| `UPDATE_POSSESS_BAR` | *(none)* | When you start or stop possessing a unit |
| `UPDATE_VEHICLE_ACTIONBAR` | *(none)* | Each time the vehicle and possess bar is updated, for example when you enter or leave a vehicle or change seats |
| `UPDATE_OVERRIDE_ACTIONBAR`, `UPDATE_EXTRA_ACTIONBAR` | *(none)* | Once at the end of a frame in which the spell set that replaces your bar changed |

The events fire only while you are in the world.

## Range and usable events

`C_ActionBar.EnableActionRangeCheck(actionID, enable)` turns
`ACTION_RANGE_CHECK_UPDATE` on (`enable` `true`) or off (`false`) for an
action slot. Each call with `true` counts, so call it once for each button
that shows the slot, and once with `false` as each button stops. After a
call with `true` the event fires once for the slot, changed or not, so the
button gets its first state. Both arguments are required; a slot outside
`1` to `144` is ignored.

| Event | Payload | Fires |
|---|---|---|
| `ACTION_RANGE_CHECK_UPDATE` | `slot, isInRange, checksRange` | When an enabled slot goes in or out of range of its target, or a range check stops or starts being possible. `isInRange` has no meaning when `checksRange` is `false`, for example with no target |
| `ACTION_USABLE_CHANGED` | `changes` | When the game refreshes which actions you can use and one or more changed, just before `ACTIONBAR_UPDATE_USABLE`. `changes` is a list of tables `{ slot, usable, noMana }`, one for each changed slot. `usable` is `true` when you can use the action now; `noMana` is `true` when only your mana, rage, energy or runic power stops you |

```lua
local frame = CreateFrame("Frame")
frame:RegisterEvent("ACTION_RANGE_CHECK_UPDATE")
frame:SetScript("OnEvent", function(_, _, slot, isInRange, checksRange)
    local color = (checksRange and not isInRange) and 0.5 or 1
    buttons[slot].icon:SetVertexColor(1, color, color)
end)
C_ActionBar.EnableActionRangeCheck(1, true)
```

## `ActionButtonUseKeyDown`

A setting for the action-bar key bindings: the main bar, the side and
bottom bars, the vehicle bar, the totem bar and the pet bar. `1` uses the
action when the key is pressed. `0` (the default) uses it when the key is
released. Mouse clicks always use the action when the button is released.

```
/console ActionButtonUseKeyDown 1
```

## `C_ActionBar` spell and pet action search

`spellID` is a spell ID, name or link. A missing argument, or one of
another type, raises the usage error. A slot holds a spell when it is the
spell itself, or a macro that casts the spell. An item that casts the
spell does not count.

| Function | Returns |
|---|---|
| `C_ActionBar.FindSpellActionButtons(spellID)` | a table of the action slots that hold the spell; nothing when no slot does |
| `C_ActionBar.HasSpellActionButtons(spellID)` | `true` when an action slot holds the spell |
| `C_ActionBar.IsOnBarOrSpecialBar(spellID)` | `true` when an action slot holds the spell, or the spell is on the stance or form bar |
| `C_ActionBar.GetPetActionPetBarIndices(petActionID)` | a table of the pet bar slots, `1` to `10`, that hold the pet action; nothing when none does or you have no pet. `petActionID` is the pet action's ID: for a pet spell, `0x01000000 + spellID`. Its autocast state does not count |
| `C_ActionBar.HasPetActionPetBarIndices(petActionID)` | `true` when a pet bar slot holds the pet action |
| `C_ActionBar.FindPetActionButtons(petActionID)`, `C_ActionBar.HasPetActionButtons(petActionID)` | nothing, and `false`: pet actions are found only on the pet bar |
| `C_ActionBar.IsAutoCastPetAction(slotID)`, `C_ActionBar.IsEnabledAutoCastPetAction(slotID)` | always `false`. Use `GetActionAutocast` for a pet spell on an action slot |
| `C_ActionBar.ToggleAutoCastPetAction(slotID)` | nothing; it changes nothing |
| `C_ActionBar.IsEquippedGearOutfitAction(slotID)` | always `false`: no action is a gear outfit |

`petActionID` must be a number from `0` to `4294967295`, and `slotID` an
action slot number, else the call raises the usage error.

```lua
local slots = C_ActionBar.FindSpellActionButtons(133) -- Fireball
if slots then
    for _, slot in ipairs(slots) do
        print("Fireball is on action slot", slot)
    end
end
```

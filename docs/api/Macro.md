# Macro

## `GetMacroIcons` / `GetMacroItemIcons` / `GetLooseMacroIcons` / `GetLooseMacroItemIcons`

The macro icon–picker enumeration surface. Each fills its table argument (or a
fresh table when the arg is omitted or `nil`) with icon texture paths and
returns it, so you can accumulate multiple calls into one table. Any other
argument raises the usage error (`Usage: GetMacroIcons([table])`).

```lua
local icons = {}
GetMacroIcons(icons)      -- spell / ability icons
GetMacroItemIcons(icons)  -- item icons appended after them
-- icons[1] = "Interface\\Icons\\INV_Misc_QuestionMark"
-- ...      = "Interface\\Icons\\Ability_...", "Interface\\Icons\\Spell_...", "Interface\\Icons\\INV_..."
```

- `GetMacroIcons` returns the spell/ability icons (~1100).
- `GetMacroItemIcons` returns the item icons (`INV_*`, several thousand).
- `GetLooseMacroIcons` / `GetLooseMacroItemIcons` return the table unchanged.
  Icons from loose files on disk are already in the two lists above, so a
  combined list stays duplicate-free.

Entries are full `Interface\Icons\<Name>` **path strings**, usable directly
with `texture:SetTexture`. The `INV_Misc_QuestionMark`
placeholder that the engine seeds each list with is filtered out, so an icon
picker can supply its own leading "?" without it appearing twice.

## Macro conditionals

Macros, `SecureCmdOptionParse` and secure state drivers accept these
conditionals as well. Each takes the `no` prefix, like the others.

| Conditional | True when |
|---|---|
| `[known:spell]` | You know the spell. Give a spell ID or a spell name. Separate alternatives with `/`: the conditional is true when you know any of them. A name can end in `(Rank N)`. With no spell given, it is false. |
| `[resting]` | You are resting (in an inn or a city). |
| `[canexitvehicle]` | You can leave the vehicle seat you are in. |
| `[petbattle]` | You are in a pet battle. This is never true. |
| `[possessbar]` | The action bar shows the abilities of a unit you control: a possessed unit, or a vehicle seat that shows its abilities. |
| `[shapeshift]` | The action bar shows the spells of your form (a form that brings its own spells). |
| `[overridebar]` | The action bar shows a set of spells that replaces yours for an encounter or a quest. |
| `[extrabar]` | An extra action button is shown. This is never true. |

```lua
/cast [known:Frostfire Bolt] Frostfire Bolt; Frostbolt
/cast [known:48785/48784] Flash of Light
/use [resting] Hearthstone
/click [canexitvehicle] VehicleMenuBarLeaveButton
/run RegisterStateDriver(MyBar, "visibility", "[overridebar][possessbar] hide; show")
```

## Slash commands

| Command | What it does |
|---|---|
| `/stopspelltarget [conditions]` | Cancels the spell that waits for you to pick a target or a place. |
| `/petdismiss` | Dismisses your pet. A hunter's pet is dismissed with the Dismiss Pet spell. |
| `/tm [conditions] marker` or `/targetmarker` | Sets raid target marker `marker` (1 to 8) on your target, or on the unit that `[@unit]` names, as `SetRaidTarget` does. `/tm 0` clears the unit's marker. `/tm !N` does nothing when the unit already has marker N. `/tm ~N` does nothing when the unit has any marker. |
| `/randompet [conditions]` | Summons one of your companions at random. |

`/stopspelltarget` and `/petdismiss` work in macros during combat, as `/cast`
does. `Constants.SpellBookSpellIDs.SPELL_ID_DISMISS_PET` is the spell ID of
Dismiss Pet (2641).

```lua
/stopspelltarget
/tm [@mouseover] 8
/tm ~1
```

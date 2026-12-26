# Nameplates

The game's own nameplates, with the nameplate API and events addons use
to find and decorate them.

## `C_NamePlate.GetNamePlates()`

Returns a new array of the nameplate frames now shown, in no set order.
Each frame is the same Lua object every time, so fields an addon sets on
it stay there.

```lua
for _, plate in ipairs(C_NamePlate.GetNamePlates()) do
    plate:SetAlpha(0.8)
end
```

## `C_NamePlate.GetNamePlateForUnit(unitToken [, includeForbidden])`

Returns the nameplate frame of the unit `unitToken` names, or `nil` when
that unit has no nameplate. Any unit token works: `"target"`,
`"mouseover"`, `"nameplate3"`, `"party1target"`. A `unitToken` that is
not a string raises an error. `includeForbidden` changes nothing.

```lua
local plate = C_NamePlate.GetNamePlateForUnit("target")
if plate then plate:SetScale(1.2) end
```

## `nameplateN` unit tokens

`"nameplate1"`, `"nameplate2"` and so on name the units that have a
nameplate. A unit that gets a nameplate takes the lowest free number and
keeps it until it loses the nameplate. Other nameplates keep their numbers
when one goes away, and its number goes to the next unit that gets a
nameplate.

- A token names its unit from that unit's `NAME_PLATE_UNIT_ADDED` to the
  end of its `NAME_PLATE_UNIT_REMOVED`. Between them, `UnitName`,
  `UnitHealth`, `UnitGUID` and every other unit function take it, and so
  do macro conditions such as `[@nameplate2]`.
- Unit events fire for the token too: a unit with a nameplate fires
  `UNIT_HEALTH`, `UNIT_AURA` and the rest once with `arg1 == "nameplateN"`,
  as well as once for each other token that names it. `UNIT_*` events
  registered with `Frame:RegisterUnitEvent(event, "nameplate3")` work.
- The engine's trailing hops work: `"nameplate3target"`.
- `UnitTokenFromGUID` and `GameTooltip:GetUnit` answer `"nameplateN"` for
  a unit with a nameplate, unless the unit is you, your vehicle, your pet,
  or a party or raid member or pet.

```lua
UnitName("nameplate1")                 -- the name of the unit nameplate 1 shows
UnitTokenFromGUID(UnitGUID("target"))  -- "nameplate4" for a mob with a nameplate
```

## `NAME_PLATE_CREATED` / `NAME_PLATE_UNIT_ADDED` / `NAME_PLATE_UNIT_REMOVED` events

| event | payload | fires |
|---|---|---|
| `NAME_PLATE_CREATED` | `namePlateFrame` | the first time a nameplate frame is shown. Build your additions to the frame here; the frame is shown again for other units later |
| `NAME_PLATE_UNIT_ADDED` | `unitToken` | when a unit gets a nameplate. `unitToken` is its `"nameplateN"` token, which names the unit from now on |
| `NAME_PLATE_UNIT_REMOVED` | `unitToken` | when a unit loses its nameplate: it goes out of range, dies, or nameplates are turned off. The token and `GetNamePlateForUnit` still answer for the unit during the event, and not after |

A frame's `NAME_PLATE_CREATED` comes before its first
`NAME_PLATE_UNIT_ADDED`. When a unit moves to another nameplate frame, its
`NAME_PLATE_UNIT_REMOVED` for the old token comes before its
`NAME_PLATE_UNIT_ADDED` for the new one. After `/reload`, every frame
shown fires `NAME_PLATE_CREATED` again, then `NAME_PLATE_UNIT_ADDED`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("NAME_PLATE_CREATED")
f:RegisterEvent("NAME_PLATE_UNIT_ADDED")
f:RegisterEvent("NAME_PLATE_UNIT_REMOVED")
f:SetScript("OnEvent", function(self, event, arg)
    if event == "NAME_PLATE_CREATED" then
        arg.myText = arg:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
        arg.myText:SetPoint("BOTTOM", arg, "TOP")
    elseif event == "NAME_PLATE_UNIT_ADDED" then
        local plate = C_NamePlate.GetNamePlateForUnit(arg)
        plate.myText:SetText(UnitLevel(arg))
    else
        C_NamePlate.GetNamePlateForUnit(arg).myText:SetText("")
    end
end)
```

## Nameplate distance (`nameplateMaxDistance`)

The `nameplateMaxDistance` CVar is the farthest, in yards, that a unit
shows a nameplate. It is `41` by default and takes `0` to `1000`; a
value outside that range counts as the nearest end. It is saved with your
settings and takes effect at once. In arenas, nameplates show at any
distance.

Units the game has not loaded around you have no nameplate, however large
the value.

```lua
SetCVar("nameplateMaxDistance", "60")
```

## Which units have nameplates

The friendly and enemy nameplate switches (`nameplateShowFriends`,
`nameplateShowEnemies`, set by the nameplate key bindings and options)
decide whether each side has nameplates at all. These CVars then choose by
kind. All are `1` by default, so they hide nameplates only when turned off,
and all are saved with your settings.

| CVar | `0` hides the nameplates of |
|---|---|
| `nameplateShowFriendlyPlayers` | friendly players, and the pets, guardians and totems of friendly players |
| `nameplateShowFriendlyNpcs` | other friendly units |
| `nameplateShowFriendlyPlayerPets` | the pets of friendly players |
| `nameplateShowFriendlyPlayerGuardians` | the guardians of friendly players |
| `nameplateShowFriendlyPlayerTotems` | the totems of friendly players |
| `nameplateShowEnemyPets` | the pets of enemy players |
| `nameplateShowEnemyGuardians` | the guardians of enemy players |
| `nameplateShowEnemyTotems` | the totems of enemy players |

The pet, guardian and totem CVars apply to units that a player controls
or created. Units of non-players are never chosen by kind.

Setting `nameplateShowEnemyMinions` sets `nameplateShowEnemyPets`,
`nameplateShowEnemyGuardians` and `nameplateShowEnemyTotems` to the same
value. `nameplateShowFriendlyPlayerMinions` does the same for the three
friendly-player kinds.

```lua
SetCVar("nameplateShowFriendlyNpcs", "0")  -- friendly nameplates for players only
SetCVar("nameplateShowEnemyMinions", "0")  -- no nameplates for enemy pets, guardians and totems
```

## Class-coloured friendly names (`nameplateUseClassColorForFriendlyPlayerUnitNames`)

When the `nameplateUseClassColorForFriendlyPlayerUnitNames` CVar is `1`,
the name on a friendly player's nameplate shows in the player's class
colour in place of white. It is `0` by default, is saved with your
settings, and takes effect at once on the nameplates that show.

- A friendly player is a player for whom `UnitIsFriend("player", unit)` is
  true. A member of your party that you can attack, such as in a duel, is
  not one.
- When a player stops being friendly, for example at the start of a duel,
  the name turns white again. It takes the class colour again when the
  player is friendly again.
- The yellow name of the nameplate under the mouse and the red flash when
  the unit takes damage still show. The class colour comes back after
  them.
- The class colours are the ones that nameplates use for the health bars
  of enemy players when class colours for nameplates are on.

```lua
SetCVar("nameplateUseClassColorForFriendlyPlayerUnitNames", "1")
```

## Nameplates out of sight (`nameplateOccludedAlphaMult`)

The `nameplateOccludedAlphaMult` CVar makes the nameplates of units that
you cannot see more transparent when you have no target. The game
multiplies the alpha of such a nameplate by the value. The default is `1`,
which keeps these nameplates as usual. Set it to `0.4`, for example, to
make them fainter, or to `0` to hide them. The value is saved with your
settings.

- You cannot see a unit when terrain, a building or another object is
  between you and the unit. The game checks a line from near the top of
  your character to near the top of the unit. If something blocks the
  line, the game checks lower lines too. In a vehicle that you drive, the
  lines start at the vehicle.
- A unit in melee range is always in sight.
- The game checks each unit again about 20 times each second.
- The nameplates of your target and of the soft targets are never more
  transparent.
- When you chose your target, the other nameplates are dimmed and are not
  more transparent. While your target is loose, for example a target that
  soft targeting set, the nameplates are as with no target.
- When a nameplate becomes more transparent, and when it goes back, it
  changes smoothly in approximately 0.2 seconds. Other changes, such as
  the dimming when you choose a target, are immediate.

```lua
SetCVar("nameplateOccludedAlphaMult", "0.4")  -- nameplates out of sight are fainter
```

## Nameplate stacking (`nameplateStackingTypes`)

`nameplateStackingTypes` is a bitfield CVar that selects which nameplates
stack. A nameplate that stacks moves up when it overlaps another nameplate,
so the two do not cover each other. Read and set the bits with
`C_CVar.GetCVarBitfield` and `C_CVar.SetCVarBitfield`, by
`Enum.NamePlateStackType`:

| Bit | Nameplates that stack |
|---|---|
| `1` (`Enemy`) | units the player can attack |
| `2` (`Friendly`) | all other units |

No bit is set by default. The value is saved with your settings.

- The game places the nameplates one after the other. Players come first,
  then bosses, then elites, then all other units. In each group, the
  nameplate with the lower `nameplateN` number comes first. A boss is a
  unit with the `"worldboss"` classification, or a unit that the game data
  marks as a boss.
- A nameplate moves up onto each nameplate that came before it and that it
  overlaps. As a result, the nameplate of a boss does not move up because of
  the nameplates of its adds.
- Two nameplates overlap when their boxes touch. The box of a nameplate
  holds all that the nameplate draws: its shown text and textures, and those
  of its child frames. Empty space on the nameplate does not count. A
  nameplate that draws nothing does not stack.
- The width of the box is multiplied by `nameplateOverlapH` (default `0.8`)
  and its height by `nameplateOverlapV` (default `1.1`). The centre of the
  box stays in the same place. A lower `nameplateOverlapH` lets nameplates
  that are side by side come closer before one moves. A higher
  `nameplateOverlapV` puts more space between stacked nameplates.
- An addon can make the box from only some parts of the nameplate with
  [`nameplate:SetStackingBoundsFrame`](#nameplatesetstackingboundsframeframe).
- In a stack of 6 or more nameplates, the space between two nameplates is
  0.7 of the usual space.
- A nameplate moves smoothly to its new position. When it no longer
  overlaps, it moves back down smoothly.
- While a nameplate is above its usual position, its bottom stays below 92%
  of the screen height. For the nameplate of your target or of a soft
  target, the bottom also stays above 10% of the screen height.
- Nameplates that do not stack are placed as when no bit is set. With
  `nameplateAllowOverlap` at `0`, they stay apart from the stacked
  nameplates and from each other.
- When nameplates cover each other, the nameplate of your target is on top.
  Then come the nameplates of the soft enemy, the soft friend and the soft
  interact unit. For all other units, the nearer unit is on top.

```lua
C_CVar.SetCVarBitfield("nameplateStackingTypes", Enum.NamePlateStackType.Enemy, true)
SetCVar("nameplateOverlapV", "0.8")  -- stacked nameplates sit closer together
```

## `nameplate:SetStackingBoundsFrame(frame)`

Selects the frame that makes a nameplate's box when nameplates stack (see
[`nameplateStackingTypes`](#nameplate-stacking-nameplatestackingtypes)).
Usually, the box holds all that the nameplate draws. Use this function to
leave some parts out, for example a glow around the nameplate of your
target. The function does not change the nameplate itself or the area that
takes the mouse.

- The box holds the text and the textures of `frame` and of its child
  frames. The size of `frame` itself does not count. A frame without text or
  textures gives no box, and then the nameplate does not stack.
- `frame` must be a child of the nameplate: its parent is the nameplate. If
  the parent is a different frame, the box holds all that the nameplate
  draws.
- `frame` can be hidden, and its textures can be fully transparent. But a
  hidden texture does not count.
- The box follows the contents of `frame`. You do not have to call the
  function again when they change.
- The nameplate keeps `frame` when it shows a different unit, so one call
  for each nameplate is sufficient. A `/reload` clears it.
- To use all that the nameplate draws again, call the function with the
  nameplate as `frame`.
- The function raises an error if you call it on a frame that is not a
  nameplate, or without a frame.

```lua
-- Only the health bar and the 14 units below it count.
local f = CreateFrame("Frame")
f:RegisterEvent("NAME_PLATE_CREATED")
f:SetScript("OnEvent", function(self, event, plate)
    local healthBar = plate:GetChildren()
    local bounds = CreateFrame("Frame", nil, plate)
    bounds:SetPoint("TOPLEFT", healthBar, "TOPLEFT")
    bounds:SetPoint("BOTTOMRIGHT", healthBar, "BOTTOMRIGHT", 0, -14)
    local texture = bounds:CreateTexture()
    texture:SetAllPoints(bounds)
    texture:SetTexture(0, 0, 0, 0)  -- you cannot see it, but it counts
    plate:SetStackingBoundsFrame(bounds)
end)
```

## `C_NamePlate.SetNamePlateSize(width, height)` / `GetNamePlateSize()`

`SetNamePlateSize` sets the size of every nameplate, in the units
`Frame:SetSize` takes. It resizes the nameplates now shown, and every
nameplate takes the size when it is shown for a unit. The size is the
area the cursor finds a nameplate in, for hover and clicks. The
nameplate's health bar, cast bar and level grow and shrink with it; the
name text keeps its size. The size lasts until you exit the game,
`/reload` included.

`GetNamePlateSize` returns `width, height`: the size set last, or the
game's own nameplate size before any.

A missing or non-number argument raises an error.

```lua
C_NamePlate.SetNamePlateSize(140, 40)   -- a larger area to click
print(C_NamePlate.GetNamePlateSize())   -- 140 40
```

## `C_NamePlateManager.SetNamePlateHitTestInsets(type, left, right, top, bottom)` / `GetNamePlateHitTestInsets(type)`

`SetNamePlateHitTestInsets` sets how far in from each edge the nameplates
of a type stop taking the cursor. `type` is `0` for friendly nameplates
and `1` for enemy nameplates: a nameplate is an enemy nameplate when you
can attack its unit. Any other `type` means `0`. The insets are in the
units `Frame:SetSize` takes, times the nameplate's scale. A positive
inset makes the area smaller; a negative one cannot make it larger than
the nameplate. The insets are `0` again after `/reload`.

`GetNamePlateHitTestInsets(type)` returns `left, right, top, bottom`.

A missing or non-number argument raises an error.

```lua
-- enemy nameplates take the cursor only on their lower half
local _, height = C_NamePlate.GetNamePlateSize()
C_NamePlateManager.SetNamePlateHitTestInsets(1, 0, 0, height / 2, 0)
```

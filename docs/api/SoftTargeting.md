# SoftTargeting

Soft targeting picks the best enemy, the best friendly unit and the best
object to interact with near you. Each pick has a unit token. The
**Interact With Target** key binding uses the picked object: this is the
Interact Key. A target that you chose never changes because of soft
targeting. Your spells and attacks with no unit given go to the soft
units: see [Spells and attacks](#spells-and-attacks). The soft enemy can
also become a hidden target: see
[Loose targets and `SoftTargetForce`](#loose-targets-and-softtargetforce).

All three are off by default. To turn them on:

```
/console SoftTargetInteract 3
/console SoftTargetEnemy 3
/console SoftTargetFriend 3
```

**Interface Options.** The Game tab of Interface Options has an
**Interact Key** page and an **Action Targeting** page. Each cvar in this
section has a control on one of them. A control changes its cvar
immediately, and Okay and Cancel do not undo it. **Defaults** sets the
cvars of the page back to their defaults. The pages are in English only.

The picks are made again 10 times each second. Between two picks, a soft
target can only be removed, for example when it goes out of range. The
best candidate is near the center of the view and near to you.

## Soft interact (`softinteract` / `anyinteract`)

**What it picks.** It picks only an object that shows an interact cursor
when you put the mouse over it. For example: an NPC with a service, a
corpse that you can loot or skin, a mailbox, a chest, or an herb or mining
node. It does not pick an enemy that you can only attack, or a player's
corpse. A game object or a dead unit must be within 16 yards. The object
must be on the screen and inside the arc. While you fish, your bobber is
picked first, wherever it is on the screen. When `SoftTargetMatchLocked`
is `1` or `2`, a target that you chose is picked when you can interact
with it now.
The NPC whose window is open (gossip, vendor, loot and so on) is not
picked, unless `SoftTargetWithLocked` is `2`.

**Unit tokens.**

- `"softinteract"` is the object that soft interact picked. It is empty
  when nothing qualifies or when soft interact is off.
- `"anyinteract"` is your target when you chose it and you can interact
  with it now, also when it is behind you. Otherwise it is
  `"softinteract"`. If `"softinteract"` is empty, `"anyinteract"` is your
  target.
- `"anyleftinteract"` is the same as `"anyinteract"`.

Both tokens can point at a game object. `UnitGUID` returns the GUID of
that object. Functions that read unit data, such as `UnitName`, return
nothing for a game object.

| cvar | default | values |
|---|---|---|
| `SoftTargetInteract` | `0` | `0` off, `1` gamepad, `2` keyboard and mouse, `3` always. Only `2` and `3` turn soft interact on. |
| `SoftTargetInteractArc` | `0` | `0`: directly in front. The object is very near, or the center line of the camera or of your character goes through it. `1`: also inside a small cone in front of the camera. `2`: anywhere on the screen. |
| `SoftTargetInteractRange` | `10` | The maximum distance in yards. A soft object farther away is removed. |
| `SoftTargetInteractRangeIsHard` | `0` | `0`: an object that you can interact with now is kept also when it is past the range. `1`: the range always applies. |

When the picked object changes,
[`PLAYER_SOFT_INTERACT_CHANGED`](#player_soft_interact_changed-event)
fires.

```
/dump UnitGUID("softinteract"), UnitGUID("anyinteract")
```

## Soft enemy and soft friend (`softenemy` / `softfriend` / `anyenemy` / `anyfriend`)

**What they pick.** Soft enemy picks a living unit that you can attack.
When you are not flagged for PvP, it does not pick a unit that is flagged
for PvP, except in a duel, in free-for-all PvP, or on a battleground. Soft
friend picks a living, friendly unit that you can assist, for example a
party member. Neither picks you or a unit that you control. The unit must
be on the screen, in line of sight (for an enemy that is not a player),
not far behind you, and inside the arc. Units farther from where you and
the camera face must be nearer: the full distance (51 yards) is allowed
only near the front. A unit in melee range, a unit in the center of the
camera, and an enemy that is in combat with you while you attack count for
more. Critters count for much less.

**PvP.** In a duel, in free-for-all PvP, or on a battleground, PvP units
count for much more. A PvP player is a player that is flagged for PvP, in
free-for-all PvP, or in a duel with you. `TargetPriorityPvp` sets which
units count for more:

- `1`: PvP players and bosses. They also count as enemies in combat with
  you.
- `2`: the same, and every other unit that is flagged for PvP.
- `3`: PvP players only.
- `0`: no unit.

**Your target.** When `SoftTargetMatchLocked` is `1` or `2`, a target
that you chose is the soft unit when it qualifies, also when another unit
is better and also when that side is off. When `SoftTargetWithLocked` is `0`, there are
no soft targets while you have a target. When you attack your target, it
is not the soft enemy, unless `SoftTargetWithLocked` is `2`.

**Unit tokens.**

- `"softenemy"` is the unit that soft enemy picked. It is empty when
  nothing qualifies or when soft enemy is off.
- `"softfriend"` is the unit that soft friend picked, in the same way.
- `"anyenemy"` is your target when you chose it and it is an enemy that
  soft enemy accepts, or when there is no soft enemy. Otherwise it is
  `"softenemy"`.
- `"anyfriend"` is the same, for `"softfriend"`.
- `"anytarget"` is your target when you chose it. With no target or a
  loose target, it is the first of `"softenemy"` and `"softfriend"` that
  exists. With no target and neither of them, it is `"softinteract"`.

Every soft and any token also takes the suffixes that `"target"` takes,
for example `"softenemytarget"`.

**Unit events.** Every unit event fires with `arg1 == "softenemy"` for the
soft enemy, the same as it does for `"target"`. The same applies to
`"softfriend"` and to a `"softinteract"` unit. This includes
`UNIT_HEALTH`, `UNIT_AURA` and `UNIT_SPELLCAST_START`. A unit that is your
target and your soft enemy fires each event two times: one time with
`"target"` and one time with `"softenemy"`. The `"any…"` tokens fire no
unit events.

| cvar | default | values |
|---|---|---|
| `SoftTargetEnemy` | `0` | `0` off, `1` gamepad, `2` keyboard and mouse, `3` always. Only `2` and `3` turn soft enemy on. |
| `SoftTargetFriend` | `0` | The same values, for soft friend. |
| `SoftTargetEnemyArc` / `SoftTargetFriendArc` | `2` | `0`: directly in front. The unit is very near, or the center line of the camera or of your character goes through it. `1`: also inside a small cone in front of the camera. `2`: anywhere on the screen. |
| `SoftTargetEnemyRange` / `SoftTargetFriendRange` | `45` | The maximum distance in yards. A soft unit farther away is removed. `0` turns that side off. |
| `SoftTargetMatchLocked` | `1` | `1` or `2`: your target is the soft target when it qualifies. `0`: the soft target is always the best candidate. |
| `SoftTargetWithLocked` | `1` | `0`: no soft targets while you have a target. `1`: they are picked also while you have a target. `2`: the same, and your attacked target can also be the soft enemy, and an NPC whose window is open can be the soft interact object. |
| `TargetPriorityCombatLock` | `1` | `1`: while you attack, an enemy that is in combat counts for more. `2`: only an enemy in combat that attacks. |
| `TargetPriorityCombatLockContextualRelaxation` | `1` | `1`: enemies in combat count for more only when one of them is in front of the camera. `0`: always. |
| `TargetPriorityPvp` | `1` | In a duel, in free-for-all PvP, or on a battleground: `1` PvP players and bosses count for more, `2` also every unit that is flagged for PvP, `3` PvP players only, `0` no unit. |

When a picked unit changes,
[`PLAYER_SOFT_ENEMY_CHANGED` or `PLAYER_SOFT_FRIEND_CHANGED`](#player_soft_enemy_changed--player_soft_friend_changed-events)
fires.

```
/dump UnitName("softenemy"), UnitName("anyenemy"), UnitName("softfriend")
```

## Loose targets and `SoftTargetForce`

Each target remembers why it was set. A target that you chose, for
example with a click, Tab or `TargetUnit`, is locked. A target that the
game set is loose:

- `SoftTargetForce` set it.
- The Interact Key, or `C_PlayerInteractionManager.InteractUnit` with
  `looseTargeting`, set it.
- Your spell landed on the soft enemy or the soft friend (see
  [Spells and attacks](#spells-and-attacks)).
- A unit attacked you while you had no target (`TargetEnemyAttacker`),
  and `TargetAutoLock` is `0`.

A loose target never replaces a locked target. A loose target is removed
when it leaves your view or your range. In combat, a loose enemy in melee
range stays. When you choose a loose target again, for example with a
click, it becomes locked.

**`SoftTargetForce`.** While you have no target or a loose target, the
soft enemy becomes your target. When the loose target before it came from
the Interact Key, the new target shows as usual. Otherwise it is hidden:

- The `"target"` token and every `"target…target"` chain name nobody.
  `UnitExists("target")` is false, and the target frame does not show.
- `PLAYER_TARGET_CHANGED` does not fire, and unit events do not fire with
  `"target"`.

When you attack, the attack moves to each new soft enemy. When your
spell lands on the hidden target and `TargetAutoEnemy` is `1`, the target
shows.

When there is no soft enemy and `SoftTargetEnemyArc` is `0`, the hidden
target is removed. The same rules apply to the soft friend with
`SoftTargetForce` `2`.

**What you see.** A loose target has the smaller, paler circle of a soft
target, not the circle of your target. It does not glow. Other nameplates
are not dimmed while your target is loose, and the nameplates of the soft
targets are never dimmed.

**`ClearTarget()`** returns `nil` when your target is a loose soft target
and you are not attacking. So Escape opens the game menu instead of
clearing that target. The target is cleared, and `SoftTargetForce` sets it
again in the next frame.

| cvar | default | values |
|---|---|---|
| `SoftTargetForce` | `1` | `1`: the soft enemy becomes your hidden target. `2`: the soft friend. `0`: off. |
| `TargetAutoLock` | `1` | `1`: a target that the game sets when a unit attacks you is locked. `0`: it is loose. |

### `IsTargetLoose()`

Returns `true` when your target is loose. Returns `false` when your target
is locked, or when you have no target.

```
/dump IsTargetLoose(), UnitExists("target"), UnitName("softenemy")
```

### `TargetToggle()`

Changes your target between loose and locked:

- A loose target becomes locked. The target does not change.
- A locked target is cleared.
- Then, when you have no target or a loose one, the soft enemy becomes
  your locked target. With no soft enemy, the soft friend does. With
  neither and no target, the soft interact object does.

When the soft enemy was your locked target, it becomes your target again
after the clear.

```
/run TargetToggle()
```

## Spells and attacks

**Spells.** When you cast a spell with no unit given, or at your target,
the spell goes to a soft unit. This applies to action buttons, macros,
`CastSpellByName`, the spellbook and items that you use.

- A harmful spell goes to your target when it is an enemy that soft enemy
  accepts. Otherwise it goes to `"anyenemy"`.
- A helpful spell goes to your target when it is a friendly unit that soft
  friend accepts, or yourself. Otherwise it goes to `"anyfriend"`. The soft
  friend comes before `autoSelfCast`. A helpful spell that can be cast on
  the dead, for example Raise Ally, also goes to your target when it is
  dead.
- When that side has no unit, or the spell is neither harmful nor
  helpful, the spell goes to your target. With no target, it goes to
  `"anytarget"`.
- A spell that you aim at the ground does not change.

A spell that goes to a soft unit does not change your target. The usual
range and target checks apply to that unit. A unit given by name or by
another token, for example `/cast [@focus]`, is not changed.

`IsActionInRange(slot)` checks the range to the same unit. So a heal
button shows out of range for a soft friend that is too far away, also
while your target is a hidden enemy, and a button shows a range when you
have no target.

**Melee.** `AttackTarget()`, `StartAttack()` and the abilities that start
an attack (for example Heroic Strike) attack `"anyenemy"` when no unit is
given. When the attacked unit is the soft enemy, your target does not
change. When you attack another unit, it becomes your locked target. With
no soft enemy, the attack works as before: with no enemy target, it
targets the nearest enemy.

With a ranged weapon and `autoRangedCombat` on, the attack shoots at
`"anyenemy"` while you are out of melee range, and swings at it in melee
range.

**Pets and emotes.** With no target or a loose target, a pet action with
no unit given goes to `"anytarget"`. This applies to `PetAttack()`, the
pet bar, `CastPetAction` and pet spells. Your target does not change when
the pet attacks. An emote with no name, for example `/wave`, also goes to
`"anytarget"`.

**Auto-target.** When your spell lands, and the first unit that it hits
is the soft enemy (a harmful spell) or the soft friend (a helpful spell),
that unit becomes your loose target. A hidden target becomes visible in
the same way. It never replaces a locked target.

| cvar | default | values |
|---|---|---|
| `TargetAutoEnemy` | `1` | `1`: your harmful spell on the soft enemy makes it your target. `0`: off. |
| `TargetAutoFriend` | `0` | `1`: your helpful spell on the soft friend makes it your target. `0`: off. |
| `TargetEnemyAttacker` | `1` | `1`: an enemy that attacks you, or starts a spell on you, becomes your target when you have none. `0`: off. |

```
/console SoftTargetEnemy 3
/console SoftTargetForce 0
/dump UnitExists("target"), UnitName("anyenemy")
```

## Tab targeting (`TargetNearestUseNew`)

When `TargetNearestUseNew` is `1`, Tab and the other `TargetNearest…`
functions pick from the soft-target candidates, in the same order. An
enemy that casts or channels a spell counts for more.

- With a soft enemy, an enemy search targets the soft enemy first. With a
  soft friend, a friend search targets the soft friend first.
- When your target is loose and the search accepts it, Tab locks it. The
  target does not change.
- Otherwise, each Tab goes to the best candidate that the cycle has not
  visited yet. Shift-Tab (`reverse`) goes back through the visited
  targets.
- A candidate must be on the screen, in line of sight, in range, and not
  far behind you. Critters are never picked.
- When your target is an enemy in combat with you, Tab picks only enemies
  in combat with you. When none of them is in front of the camera, or none
  is available, other enemies can be picked.
- The cycle starts again from the best candidate after 3 seconds, a 20°
  camera turn or 15 yards of movement. The visited targets are forgotten
  after 6 seconds, an 80° turn or 100 yards, and when your target is
  cleared.
- After you click a unit, Tab continues from that unit.
- When no candidate is available, your target does not change.

An attack with no target, for example `AttackTarget()`, uses the same
search.

| cvar | default | values |
|---|---|---|
| `TargetNearestUseNew` | `0` | `1`: Tab picks from the candidates. `0`: Tab cycles through the nearest units. |
| `TargetPriorityAllowAnyOnScreen` | `0` | `1`: when your target is not the best candidate, Tab can leave the combat lock. `2`: the same, and when nothing else is available, Tab can pick units out of range or behind you. `0`: off. |
| `TargetPriorityContinueFromManualTarget` | `1` | `1`: after a click, Tab continues from the clicked unit. `0`: Tab starts from the best candidate. |
| `TargetPriorityAutoTargetIgnoreWindow` | `500` | Milliseconds. A target that the game set less than this time ago is not where the cycle continues from. |
| `TargetPriorityPvpLock` | `0` | `1`: with `TargetPriorityPvp` `2`, in a duel, in free-for-all PvP or on a battleground, Tab from a PvP target picks only PvP units. `0`: off. |

```
/console TargetNearestUseNew 1
/dump UnitName("target"), IsTargetLoose()
```

## Hold-to-target

While a hold is active, the enemy in the center of the camera becomes your
target. Turn the camera to move the target from enemy to enemy. During
the hold, the candidates are scored for a narrow line from the camera, up
to 100 yards.

- **Tab.** When `TargetNearestUseNew` is `1`, hold the **Target Nearest
  Enemy** key (Tab) for 300 ms to start a hold. Release the key to end
  it.
- **Target Scan Enemy (Hold).** This key binding, in the Targeting
  section, starts a hold at once and ends it when you release the key.
- A hold also ends when you choose a target, for example with a click,
  or when your target is cleared.
- When a new hold starts less than 1 second after the last one, it
  continues from your target.

### `TargetPriorityHighlightStart([useStartDelay])`

Starts a hold. With `useStartDelay` `true`, the hold starts
`TargetPriorityHoldHighlightDelay` milliseconds later. When that cvar is
`0` or less, no hold starts.

### `TargetPriorityHighlightEnd()`

Ends the hold.

| cvar | default | values |
|---|---|---|
| `TargetPriorityHoldHighlightDelay` | `300` | Milliseconds from `TargetPriorityHighlightStart(true)` until the hold starts. |
| `TargetPriorityHighlightHistoryMs` | `1000` | Milliseconds after a hold during which the next hold continues from your target. |
| `TargetPriorityCombatLockHighlight` | `0` | `1`: during a hold, when your target is an enemy in combat with you, only those enemies are picked. `0`: off. |
| `TargetPriorityPvpLockHighlight` | `0` | `1`: during a hold, with `TargetPriorityPvp` `2`, a PvP target picks only PvP units. `0`: off. |

```
/run TargetPriorityHighlightStart(false)
/run TargetPriorityHighlightEnd()
```

## Soft-target visuals

The soft targets show in the world while the interface shows. Each side
follows its own `SoftTargetEnemy`, `SoftTargetFriend` or
`SoftTargetInteract` cvar.

- **Highlight.** The `"softinteract"` object glows, the same as the object
  under the cursor, while you can interact with it from where you stand.
  This applies to units, game objects and corpses.
- **Name.** A `"softenemy"`, `"softfriend"` or `"softinteract"` unit shows
  its name above its head, the same as your target, whatever the
  `UnitName*` cvars are. A unit that has a nameplate or a chat bubble
  shows its name there instead.
- **Circle.** A `"softenemy"`, `"softfriend"` or `"softinteract"` unit has a
  selection circle under it: an even ring over a filled disc, with no
  facing tip. It is smaller and paler than the circle of your target. When
  the unit is also your target, it has only the target's circle. The
  circle's texture is `Textures\UnitSelectTexture-Full`, which
  `texture:SetTexture` can also load.
- **Nameplate.** With friendly nameplates off, or with
  `nameplateShowFriendlyPlayers` or `nameplateShowFriendlyNpcs` off for
  its kind, the `"softfriend"` unit keeps its nameplate while
  `SoftTargetNameplateFriend` is `1`, and the `"softinteract"` unit while
  `SoftTargetNameplateInteract` is `1`. The other nameplate settings, for
  example for pets and totems, still apply (see
  [Which units have nameplates](Nameplates.md#which-units-have-nameplates)).
- **Icon.** An icon shows the cursor that the mouse would show over the
  object, for example a mouth for a vendor or a hand for a chest. When the
  object is too far away, the icon is the gray form of that cursor. Each
  object has one icon only.
  - On a unit with a nameplate, the icon is on top of the nameplate.
  - On any other object, the icon is above its name. When the unit has a
    raid target icon, the soft-target icon does not show.
  - When the object is off the screen, the icon does not show.

| CVar | Default | Effect |
|---|---|---|
| `SoftTargetIconEnemy` | `0` | `1`: show an icon on `"softenemy"`. |
| `SoftTargetIconFriend` | `0` | `1`: show an icon on `"softfriend"`. |
| `SoftTargetIconInteract` | `1` | `1`: show an icon on `"softinteract"`. |
| `SoftTargetIconGameObject` | `0` | Has no effect. |
| `SoftTargetNameplateFriend` | `0` | `1`: the `"softfriend"` unit has a nameplate also when friendly nameplates are off. |
| `SoftTargetNameplateInteract` | `0` | `1`: the `"softinteract"` unit has a nameplate also when friendly nameplates are off. |
| `SoftTargetLowPriorityIcons` | `0` | `1`: also show the normal pointer on a unit that you cannot do anything with. A quest giver never gets an icon. |
| `SoftTargetNameplateSize` | `19` | The size of the icon on a nameplate. `0`: no icon on nameplates. |
| `SoftTargetWorldtextSize` | `32` | The size of the icon above a name. |
| `SoftTargetWorldtextNearScale` | `1` | When it is more than `1`: the icon above a name is this many times larger at `SoftTargetWorldtextNearDist` yards from the camera. It becomes smaller until `SoftTargetWorldtextFarDist` yards, where it has its usual size. |
| `SoftTargetWorldtextNearDist` | `4` | The distance in yards for the full `SoftTargetWorldtextNearScale`. |
| `SoftTargetWorldtextFarDist` | `40` | The distance in yards for the usual size. |

```
/console SoftTargetIconEnemy 1
```

## Soft-target tooltip

`GameTooltip` can show the tooltip of a soft target or your target, the
same tooltip that the mouse shows over it in the world. It shows only
while the mouse is not over an object in the world.

- The tooltip is for the first of these that exists and whose cvar is
  `1`: the `"softinteract"` object, your target, `"softenemy"`,
  `"softfriend"`.
- When that object changes, the tooltip shows again for the new object.
  When none exists, the tooltip hides.
- `SoftTargetTooltipDurationMs` after it shows, the tooltip fades.
- The name line has the reaction color of the unit, the same as for the
  mouseover.

`GameTooltip:GetUnit()` returns a token for a unit that only a soft
token names: `"softenemy"`, `"softfriend"` or `"softinteract"`.

| cvar | default | values |
|---|---|---|
| `SoftTargetTooltipInteract` | `0` | `1`: show the tooltip of `"softinteract"`. |
| `SoftTargetTooltipLocked` | `0` | `1`: show the tooltip of your target. |
| `SoftTargetTooltipEnemy` | `0` | `1`: show the tooltip of `"softenemy"`. |
| `SoftTargetTooltipFriend` | `0` | `1`: show the tooltip of `"softfriend"`. |
| `SoftTargetTooltipDurationMs` | `2000` | Milliseconds before the tooltip fades. `0`: it stays. |

```
/console SoftTargetTooltipEnemy 1
/dump GameTooltip:GetUnit()
```

## `C_PlayerInteractionManager.InteractUnit(unit [, exactMatch [, looseTargeting]])`

Interacts with a unit or object. The result is the same as a right-click
on it in the world. For example, it opens a vendor, loots a corpse, or
opens a mailbox.

- `unit` is a unit token, `"mouseover"` or a name. Use `"anyinteract"` for
  the object that the Interact Key uses. `"mouseover"` is the unit or
  object under the cursor, also a game object or a corpse. For other text
  that is not a unit token, the function finds the nearest unit or object
  with that name. A name that starts with the text is a match. If
  `exactMatch` is true, only the full name is a match.
- `looseTargeting` is `true` if you do not give it. When it is `true`, a
  target that you chose does not change. With no target or a
  [loose target](#loose-targets-and-softtargetforce), the object becomes a
  loose target. A `"soft…"` or `"any…"` token also fires
  [`PLAYER_SOFT_TARGET_INTERACTION`](#player_soft_target_interaction-event).
  When it is `false`, the object always becomes your target.
- `"anyleftinteract"` does nothing and returns `false`.

Returns `true` if the interaction ran, or `false` if nothing matched. The
interaction can still fail, for example if you are too far away.

This is a protected function. Only a key binding or Blizzard code can
call it. A call from addon code returns `false` and shows "Interface
action failed because of an AddOn". `/run` and `/dump` can count as addon
code.

```lua
-- In a Bindings.xml binding:
if not C_PlayerInteractionManager.InteractUnit("mouseover", false, false) then
    C_PlayerInteractionManager.InteractUnit("anyinteract")
end
```

## Bindings (`INTERACTTARGET` / `INTERACTMOUSEOVER`)

The Key Bindings window shows **Interact With Target** and **Interact
With Mouseover** in the Targeting group.

- **Interact With Target** interacts with `"anyinteract"`. This is the
  Interact Key. With soft interact off, it interacts with your target.
- **Interact With Mouseover** interacts with the unit or object under the
  cursor. If there is nothing under the cursor, it interacts with
  `"anyinteract"`.

## `PLAYER_SOFT_ENEMY_CHANGED` / `PLAYER_SOFT_FRIEND_CHANGED` events

Fires when the `"softenemy"` or the `"softfriend"` unit changes to a
different unit, or to nothing. The events have no arguments. Read the new
unit through its token.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SOFT_ENEMY_CHANGED")
f:SetScript("OnEvent", function()
    print("soft enemy:", UnitName("softenemy"))
end)
```

## `PLAYER_SOFT_INTERACT_CHANGED` event

Fires when the `"softinteract"` object changes to a different object, or
to nothing, and when you become able or unable to interact with it from
where you stand. In the second case, both arguments are the same GUID. It
fires before `PLAYER_SOFT_ENEMY_CHANGED` and `PLAYER_SOFT_FRIEND_CHANGED`.

- `arg1` is the GUID of the previous object, or `nil`.
- `arg2` is the GUID of the new object, or `nil`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SOFT_INTERACT_CHANGED")
f:SetScript("OnEvent", function(self, event, oldGUID, newGUID)
    if newGUID then
        print("soft interact:", newGUID)
    end
end)
```

## `PLAYER_SOFT_TARGET_INTERACTION` event

Fires when
[`C_PlayerInteractionManager.InteractUnit`](#c_playerinteractionmanagerinteractunitunit--exactmatch--loosetargeting)
uses a `"soft…"` or `"any…"` token, for example when you press the
Interact Key. It has no arguments.

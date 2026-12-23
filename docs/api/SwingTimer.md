# SwingTimer

Your auto-attack timers: when the next main-hand, off-hand and ranged
attack will come, and whether your current target is in range for
each. [`Enum.PlayerSwingType`](#enumplayerswingtype) names the swing
types. The matching events,
[`PLAYER_SWING`](Events.md#player_swing-event) and
[`PLAYER_SWING_RANGE_UPDATE`](Events.md#player_swing_range_update-event), are
under [Events](Events.md).

## `C_SwingTimer.EnableRangeCheck(swingType, enable)`

Turns [`PLAYER_SWING_RANGE_UPDATE`](Events.md#player_swing_range_update-event)
on or off for one swing type. Range checking is off for every swing
type after a `/reload`.

```lua
C_SwingTimer.EnableRangeCheck(Enum.PlayerSwingType.MainHand, true)
local inRange = C_SwingTimer.IsTargetWithinSwingRange(Enum.PlayerSwingType.MainHand)
```

After you enable a swing type, call
[`C_SwingTimer.IsTargetWithinSwingRange`](#c_swingtimeristargetwithinswingrangeswingtype)
once to read the current range. The event fires only on a later change.

## `C_SwingTimer.IsTargetWithinSwingRange(swingType)`

Returns whether your current target is in range for a swing type: an
[`Enum.PlayerSwingType`](#enumplayerswingtype) value.

Melee range is the game's own melee reach, which grows with the size
of you and your target, and is longer while you and your target are
both running. Ranged range is the range of your ranged
attack: Auto Shot for a hunter's bow, gun or crossbow, Shoot for other
classes' bows, guns and crossbows and for wands, and Throw for thrown
weapons.

Returns `nil` when no range answer is possible: no current target, a
target that can't be attacked, or no weapon equipped for that swing
type. Do not read `nil` as out of range. Auto-attacks only apply to
your current target, so no other unit can be asked about.

## `Enum.PlayerSwingType`

| Value | Field      | Meaning |
|------:|------------|---------|
| `0`   | `MainHand` | The main-hand weapon, or your fists. |
| `1`   | `OffHand`  | The off-hand weapon, while you dual wield. |
| `2`   | `Ranged`   | The ranged weapon: a bow, gun, crossbow, thrown weapon or wand. |

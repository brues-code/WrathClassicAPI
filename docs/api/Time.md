# Time

3.3.5's stock `GetTime()` returns frame-relative seconds-since-login
— useless for anything that needs wall-clock alignment (cooldown
sync, log timestamps, daily-reset countdowns). The Time suite
backports the modern Unix-epoch shape plus the modern
`C_DateAndTime.*` date-math API.

## `GetServerTime()`

Returns the current server clock as a Unix epoch (seconds since
1970-01-01 UTC). Returns `nil` before login.

```lua
GetServerTime()                       -- e.g. 1716123456
date("%H:%M:%S", GetServerTime())     -- "14:37:36"
```

Reads year/month/day/hour/minute from the engine's game-time struct
(populated by `SMSG_LOGIN_VERIFY_WORLD` / `SMSG_LOGIN_SETTIMESPEED`)
and converts via `_mkgmtime`. The wire protocol carries minute
granularity only — we interpolate seconds via `GetTickCount` deltas
between minute boundaries. **Cold-start caveat**: the first reported
minute lands at :00 (off by up to 59s); subsequent calls are accurate
within a few hundred ms once we've observed a minute rollover.

## `GetTickTime()`

Returns the elapsed time of the current frame in seconds: the same value
this frame's `OnUpdate` handlers receive as `elapsed`. `FrameDeltaLerp`
uses it to make a per-frame lerp independent of the frame rate.

```lua
local value = FrameDeltaLerp(current, target, 0.25)  -- eases toward target
```

## `C_DateAndTime.GetCurrentCalendarTime()`

Returns a `CalendarTime` table for the current server time:

```lua
C_DateAndTime.GetCurrentCalendarTime()
-- { year = 2026, month = 5, monthDay = 23, weekday = 6, day = 0, hour = 14, minute = 37 }
```

A `CalendarTime` table has these fields:

| Field      | Range  | Notes                    |
|------------|--------|--------------------------|
| `year`     | full   | For example `2026`       |
| `month`    | 1..12  | January is `1`           |
| `monthDay` | 1..31  |                          |
| `weekday`  | 1..7   | Sunday is `1`            |
| `day`      | 0      | Always `0`               |
| `hour`     | 0..23  |                          |
| `minute`   | 0..59  |                          |

Returns `nil` before login.

Every call below that takes a `CalendarTime` needs all its fields except
`day` as numbers. An argument that isn't a table raises the call's usage
error. A missing field, or one out of range, raises it with the field's
name, for example
`bad argument #3 to '?' (Current Field: [month], Usage: local newDate = C_DateAndTime.AdjustTimeByDays(date, days))`.

A `month`, `monthDay` or `weekday` of `0`, a `year` before 2000, or a
negative `hour` or `minute` means "not set". The calls below skip a field
that isn't set.

## `C_DateAndTime.GetCalendarTimeFromEpoch(epoch)`

Returns the `CalendarTime` for `epoch`, a time in **microseconds** since
1970-01-01 UTC, in your computer's time zone.

```lua
C_DateAndTime.GetCalendarTimeFromEpoch(GetServerTime() * 1000000)
```

## `C_DateAndTime.AdjustTimeByDays(t, days)` / `AdjustTimeByMinutes(t, minutes)`

Returns a new `CalendarTime` that is `days` (or `minutes`) after `t`. A
negative number goes back. Month and year changes are handled, and the
new `weekday` is correct for the new date. `AdjustTimeByDays` keeps the
`hour` and `minute`, even across a daylight-saving change. When the
`year`, `month` or `monthDay` isn't set, the date doesn't move.

```lua
local now = C_DateAndTime.GetCurrentCalendarTime()
local tomorrow = C_DateAndTime.AdjustTimeByDays(now, 1)
local fiveMinAgo = C_DateAndTime.AdjustTimeByMinutes(now, -5)
```

## `C_DateAndTime.CompareCalendarTime(lhs, rhs)`

Returns `1` when `lhs` is earlier than `rhs`, `-1` when it is later, and
`0` when they are the same.

```lua
local now = C_DateAndTime.GetCurrentCalendarTime()
C_DateAndTime.CompareCalendarTime(now, C_DateAndTime.AdjustTimeByDays(now, 1))   -- 1
```

The fields are compared in this order: `year`, `month`, `monthDay`,
`weekday`, `hour`, `minute`. A field that isn't set on either side is
skipped. Values are not corrected: `{month = 13}` is not January of the
next year.

## `C_DateAndTime.GetSecondsUntilDailyReset()`

Returns the seconds until the next daily reset, on the reset schedule
the server uses. This is the same value `GetQuestResetTime` returns.

```lua
local s = C_DateAndTime.GetSecondsUntilDailyReset()
print(string.format("Daily reset in %dh %dm", s / 3600, (s % 3600) / 60))
```

Returns `0` before the server has sent its reset time.
`C_DateAndTime.GetSecondsUntilWeeklyReset` is not available, because the
server sends no weekly reset time.

## `C_DateAndTime.GetServerTimeLocal()`

Returns the server's wall clock packed as a Unix epoch in the
client's local-timezone interpretation. Useful for
`date(format, GetServerTimeLocal())` to print server-clock strings
without timezone offsets sneaking in.

```lua
date("%H:%M:%S", GetServerTimeLocal())
-- prints server-side hour/minute regardless of client TZ
```

The trick: take the server's UTC-style components from
`GetServerTime()`, re-interpret them via `mktime` (which treats
input as local time). The resulting epoch, when fed to `date()` (a
local-time formatter), reproduces the server's wall clock.

# Duration

## `C_DurationUtil.CreateDuration()`

Returns a new `LuaDurationObject`: a span of time with a start, a total
length and a mod rate. A new object is a zero span at time `0`. Times are
`GetTime()` seconds.

```lua
local d = C_DurationUtil.CreateDuration()
d:SetTimeFromStart(GetTime(), 8)
d:GetRemainingDuration()   -- 8, then less each frame
d:GetElapsedPercent()      -- 0 to 1
```

| Method | Description |
|---|---|
| `SetTimeFromStart(startTime, duration [, modRate])` | Sets the span to `duration` seconds from `startTime`. |
| `SetTimeFromEnd(endTime, duration [, modRate])` | Sets the span to `duration` seconds that end at `endTime`. |
| `SetTimeSpan(startTime, endTime)` | Sets the span from `startTime` to `endTime`, with a mod rate of `1`. An end before the start gives a zero span at `startTime`. |
| `Reset()` / `SetToDefaults()` | Makes the span a zero span at time `0`, with a mod rate of `1`. |
| `Assign(other)` | Copies the span of another duration object into this one. |
| `Copy()` | Returns a new duration object with the same span. A change to one does not change the other. |
| `GetStartTime([modifier])` / `GetEndTime([modifier])` | Returns the start or the end. |
| `GetTotalDuration([modifier])` | Returns the length. |
| `GetElapsedDuration([modifier])` / `GetRemainingDuration([modifier])` | Returns the time gone and the time left. Before the start, nothing has gone. After the end, nothing is left. |
| `GetElapsedPercent([modifier])` / `GetRemainingPercent([modifier])` | The same, as a part of the length, from `0` to `1`. A zero span is all gone. |
| `HasStarted([modifier])` / `HasExpired([modifier])` / `IsActive([modifier])` | Returns `true` at or after the start, at or after the end, and between the two. A zero span has started and expired. |
| `IsZero()` | Returns `true` when the length is `0`. |
| `GetModRate()` | Returns the mod rate. |
| `FormatElapsedDuration(formatter [, modifier])` / `FormatRemainingDuration(...)` / `FormatTotalDuration(...)` | Returns the time gone, the time left or the length as text, made by a formatter from [`C_StringUtil.CreateNumericRuleFormatter`](StringUtil.md#c_stringutilcreatenumericruleformatter), [`CreateAbbreviatedNumberFormatter`](StringUtil.md#c_stringutilcreateabbreviatednumberformatter) or [`CreateSecondsFormatter`](StringUtil.md#c_stringutilcreatesecondsformatter). |
| `EvaluateElapsedDuration(curve [, modifier])` / `EvaluateRemainingDuration(...)` / `EvaluateTotalDuration(...)` / `EvaluateElapsedPercent(...)` / `EvaluateRemainingPercent(...)` | Returns the value of `curve` (from [`C_CurveUtil`](Curve.md)) at the time gone, the time left, the length, or the part gone or left (`0` to `1`). A curve of numbers gives a number, and a curve of colors gives a new `ColorMixin`. The curve is necessary. |
| `GetClock()` | Returns `nil`: the span runs on `GetTime()`. |
| `GetClockTime()` | Returns `GetTime()`. |
| `HasSecretValues()` | Returns `false`. |

`modifier` is an `Enum.DurationTimeModifier`: `RealTime` (`0`, the
default) or `BaseTime` (`1`). The mod rate changes only `BaseTime`
answers: in base time the length is the real length divided by the mod
rate. A span set with `SetTimeFromStart` keeps its start, so at 1 second
into a 4 second span with a mod rate of `2`, the base time length is 2
seconds and 1 second is left. A span set with `SetTimeFromEnd` keeps its
end, and its base time start moves later.

A wrong argument raises an error that shows the method's usage. A mod
rate that is not more than `0` counts as `1`. `tostring(duration)` gives
`"LuaDurationObject: <address>"`, and `getmetatable(duration)` is `false`.
You can store your own values on a duration object (`d.name = "cast"`),
except under its method names, which are read-only. `Copy` does not copy
them. Two values of the same duration object are equal (`==`).

`StatusBar:SetTimerDuration` takes a duration object; see
[`StatusBar` timer](StatusBar.md#statusbar-timer).

## `UnitCastingDuration(unit)` / `UnitChannelDuration(unit)`

Returns a new duration object for the cast or the channel that
`UnitCastingInfo(unit)` or `UnitChannelInfo(unit)` returns, or nothing
when there is none. The span runs from the cast's start time to its end
time, in seconds.

The object does not change after you get it. When a cast is pushed back,
call the function again for the new end.

```lua
local d = UnitCastingDuration("target")
if d then
    print(d:GetRemainingDuration())
end
```

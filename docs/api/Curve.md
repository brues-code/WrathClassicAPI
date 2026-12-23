# Curve

A curve has a list of points and gives a value for each `x`. A
`LuaCurveObject` gives numbers, and a `LuaColorCurveObject` gives colors.
The `Evaluate*` methods of a [duration object](Duration.md#c_durationutilcreateduration),
[`UnitHealthPercent`](Unit.md#unithealthpercentunit--usepredicted-curve) and
[`UnitPowerPercent`](Unit.md#unitpowerpercentunittoken--powertype-unmodified-curve)
take a curve of either kind, for example to color a bar by the time or the
health left.

## `C_CurveUtil.CreateCurve()`

Returns a new curve of numbers. The curve has no points, and its type is
`Enum.LuaCurveType.Linear`.

```lua
local curve = C_CurveUtil.CreateCurve()
curve:AddPoint(0, 0)
curve:AddPoint(10, 100)
curve:Evaluate(5)    -- 50
curve:Evaluate(-1)   -- 0
curve:Evaluate(20)   -- 100
```

| Method | Description |
|---|---|
| `AddPoint(x, y)` | Adds a point. If points with the same `x` exist, the new point goes before them. |
| `SetPoints(points)` | Replaces all points with a list of `{ x = number, y = number }` tables. The curve sorts the points by `x`. If one table is not correct, the points do not change. |
| `GetPoint(index)` | Returns point `index` as a new `Vector2DMixin` table. Point `1` has the smallest `x`. If there is no point `index`, the result is `nil`. |
| `GetPoints()` | Returns a new list of all points, sorted by `x`. |
| `GetPointCount()` | Returns the number of points. |
| `RemovePoint(index)` | Removes point `index`. If there is no point `index`, the method raises an error. |
| `ClearPoints()` | Removes all points. |
| `Evaluate(x)` | Returns the value of the curve at `x`. |
| `SetType(type)` / `GetType()` | Sets and returns the `Enum.LuaCurveType` of the curve. |
| `Copy()` | Returns a new curve with the same points and type. A change to one does not change the other. |
| `SetToDefaults()` | Removes all points and sets the type to `Linear`. |
| `HasSecretValues()` | Returns `false`. |

How `Evaluate` works:

- A curve with no points gives `0`. A curve with one point gives the value
  of that point.
- Before the first point, the value is the value of the first point. After
  the last point, the value is the value of the last point.
- At an `x` that two or more points have, the value is the value of the
  point that you added first.
- The values are floats, so `0.1` comes back as `0.10000000149011612`.

A curve holds 256 points or fewer. One more point raises an error, and
`SetPoints` with more points does not change the curve.

`Enum.LuaCurveType`:

| Name | Value | Description |
|---|---|---|
| `Linear` | `0` | A straight line between two points. |
| `Step` | `1` | The value of the last point at or before `x`. |
| `Cosine` | `2` | A smooth line between two points. |
| `Cubic` | `3` | A Catmull-Rom spline. The first and the last point only shape the spline, so the curve is flat before the second point and from the second-last point. With less than four points, `Cubic` is the same as `Cosine`. |

`SetType` drops the fraction of its argument, so `2.7` gives `Cosine`.

A wrong argument raises an error that shows the method's usage.
`tostring(curve)` gives `"LuaCurveObject: <address>"`, and
`getmetatable(curve)` is `false`.

You can store your own values on a curve, for example `curve.name =
"fade"`. `Copy` does not copy them. The method names are read-only:
`curve.AddPoint = f` raises an error. Two values of the same curve are equal
(`==`).

## `C_CurveUtil.CreateColorCurve()`

Returns a new curve of colors. It has the same methods as a curve of
numbers, but each point has a color as its `y`.

```lua
local curve = C_CurveUtil.CreateColorCurve()
curve:AddPoint(0, CreateColor(1, 0, 0, 1))
curve:AddPoint(10, CreateColor(0, 0, 1, 1))
local color = curve:Evaluate(5)           -- a ColorMixin, r and b 0.502
local r, g, b, a = curve:EvaluateUnpacked(5)
```

| Method | Description |
|---|---|
| `AddPoint(x, color)` | Adds a point. `color` is a table with `r`, `g`, `b` and `a`, for example from `CreateColor`. All four fields are necessary. |
| `SetPoints(points)` | Replaces all points with a list of `{ x = number, y = color }` tables. |
| `GetPoint(index)` / `GetPoints()` | Give each point as a `{ x = number, y = ColorMixin }` table. |
| `Evaluate(x)` | Returns a new `ColorMixin` table. |
| `EvaluateUnpacked(x)` | Returns the four numbers `r`, `g`, `b` and `a`. |

The curve keeps each channel as a whole number from `0` to `255`. As a
result, a color comes back in steps of 1/255: `0.3` comes back as
`0.3019607961177826`. A channel less than `0` changes to `0`, and a channel
more than `1` changes to `1`.

The curve calculates each channel separately. A `Cubic` curve can go past
`0` or `1` between points, and then the channel wraps around: a value a
little less than `0` comes back near `1`.

`tostring(curve)` gives `"LuaColorCurveObject: <address>"`.

## `C_CurveUtil.EvaluateColorFromBoolean(boolean, valueIfTrue, valueIfFalse)`

Returns a new `ColorMixin` table with the color of `valueIfTrue` when
`boolean` is `true`, and of `valueIfFalse` when it is not. Both colors need
`r`, `g`, `b` and `a`. The result is in steps of 1/255, as in a color curve.

```lua
local red, green = CreateColor(1, 0, 0, 1), CreateColor(0, 1, 0, 1)
C_CurveUtil.EvaluateColorFromBoolean(true, red, green)  -- a new red ColorMixin
```

## `C_CurveUtil.EvaluateColorValueFromBoolean(boolean, valueIfTrue, valueIfFalse)`

Returns `valueIfTrue` when `boolean` is `true`, and `valueIfFalse` when it
is not, as one color channel: limited to the range `0` to `1` and in steps
of 1/255. The two values must be numbers, not strings.

```lua
C_CurveUtil.EvaluateColorValueFromBoolean(true, 0.3, 0.7)  -- 0.3019607961177826
C_CurveUtil.EvaluateColorValueFromBoolean(false, 0.3, 2)   -- 1
```

## `C_CurveUtil.EvaluateGameCurve(curveID, x)`

Always returns `0`: there are no game curves. `curveID` must be a number
from `-2147483648` to `2147483647`, and `x` must be a finite number.

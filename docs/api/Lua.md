# Lua

Additions to the Lua language and its libraries. They are available in
the glue screens too.

## `xpcall(f, msgh, ...)`

Calls `f(...)` in protected mode, with `msgh` as the message handler.
Returns `true` and the results of `f`, or `false` and the return of `msgh`
after an error.

- The values after `msgh` go to `f` as its arguments.
- `msgh` must be given (`nil` is accepted). Without it, the error is
  `bad argument #2 to 'xpcall' (value expected)`.

```lua
local ok, settings = xpcall(LoadProfile, CallErrorHandler, profileName)
```

## `mapvalues(func, ...)`

Calls `func` with each value and returns the results, in the order of the
values.

- Each value gives exactly one result: the first value that `func`
  returns, or `nil` when it returns nothing.
- `func` must be a function. An error in `func` stops `mapvalues`, and the
  error goes to the caller.

```lua
local a, b, c = mapvalues(tostring, 1, nil, true) -- "1", "nil", "true"
```

## `strsplittable(separators, str [, pieces])`

Splits `str` as `strsplit` does, and returns the pieces in a new table,
from index 1.

- Each character of `str` that is one of the characters of `separators`
  ends a piece.
- `pieces` limits the number of pieces. The last piece holds the rest of
  `str`, with its separators. `0` or no value means no limit. `1` or a
  negative number gives all of `str` as one piece.
- A table has no limit on the number of pieces. Use this function for text
  that has too many pieces for `strsplit` to return.

```lua
local fields = strsplittable(",", "a,b,,c") -- { "a", "b", "", "c" }
```

## `strcmputf8i(string1, string2)`

Compares two UTF-8 strings and ignores case. Returns a number: negative
when `string1` sorts first, `0` when the strings are equal, and positive
when `string2` sorts first.

- Case is ignored for the Latin letters, the Latin-1 letters, `œ` and the
  Cyrillic alphabet. Other characters compare by their code points.
- Both values must be strings or numbers. Another value causes the error
  `Usage: strcmputf8i(string1, string2)`.

```lua
table.sort(names, function(a, b) return strcmputf8i(a, b) < 0 end)
```

## `table.count(tbl)`

Returns `numTableNodes, numArrayNodes, maxArrayIndex`, which count the
entries of `tbl`:

| Value | Meaning |
|---|---|
| `numTableNodes` | The number of entries. |
| `numArrayNodes` | The number of entries whose key is a whole number from 1 to 2147483647. |
| `maxArrayIndex` | The largest of those keys, or `0` when there is none. |

- Only the entries of `tbl` count, not the values that its metatable
  supplies.
- A value that is not a table returns nothing. `nil` or no value causes a
  usage error.

```lua
table.count({ 1, 2, 3, x = true, [10] = 5 }) -- 5, 4, 10
```

## `table.create(arraySizeHint [, nodeSizeHint])`

Returns a new empty table with space for `arraySizeHint` entries at the
indexes 1, 2, 3 and so on, and for `nodeSizeHint` other entries. To fill
the table up to those sizes, Lua does not have to make it larger.

- Each hint is a whole number. A negative hint is `0`. An
  `arraySizeHint` larger than `1048575` is `1048575`, and a
  `nodeSizeHint` larger than `262144` is `262144`.
- `nodeSizeHint` is `0` when it is not given.

```lua
local list = table.create(#items)
```

## `C_TableUtil.FindIndexedMismatch(t1, t2)`

Returns the first index from 1 where `t1` and `t2` hold values that are
not equal, or `nil` when all the values are equal.

- The comparison is `==`, so `__eq` metamethods apply. Keys that are not
  indexes are not compared.
- The comparison continues up to the larger length (`#`). An index past
  the end of the shorter table compares against `nil`.

```lua
if C_TableUtil.FindIndexedMismatch(oldOrder, newOrder) then
    -- the order changed
end
```

## Error call stack heights

`GetCallstackHeight()`, `GetErrorCallstackHeight()` and
`SetErrorCallstackHeight([height])` let an error handler find the code
that caused the error.

- `GetCallstackHeight()` returns the height of the function that calls
  it: the number of call levels from the bottom of the stack up to that
  function. A function that it calls has a height 1 larger.
- `GetErrorCallstackHeight()` returns the height of the function that
  caused the error that is being handled: the Lua function nearest to the
  error, so `error` and `assert` do not count. It returns `nil` when no
  error is being handled.
- `SetErrorCallstackHeight(height)` sets the height that
  `GetErrorCallstackHeight()` returns. The set height also applies during
  an error, until `SetErrorCallstackHeight(nil)` clears it.

In an error handler, this `debugstack` starts at the function that caused
the error:

```lua
seterrorhandler(function(message)
    local errorHeight = GetErrorCallstackHeight()
    if errorHeight then
        print(message, debugstack(GetCallstackHeight() - (errorHeight - 1)))
    end
end)
```

`CallErrorHandler(...)` sets the height to its caller before it calls the
error handler, and clears it after. Use it as the `msgh` of `xpcall`.

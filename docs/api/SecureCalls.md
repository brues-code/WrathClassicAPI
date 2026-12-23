# SecureCalls

These global functions call code for you and keep its problems away from
you. An error in the called code goes to the error handler and does not
stop your code. The called code starts with your taint. After the call,
you have your own taint again, so the called code cannot taint your code.
The results of the call have your taint.

The functions are available in the glue screens too.

## `securecallfunction(func, ...)`

Calls `func(...)` and returns its results.

- If `func` has an error, the error goes to the error handler and
  `securecallfunction` returns nothing.
- `func` must be a value that you can call. The call does not find a
  function by its name: a string is an error, which goes to the error
  handler.

```lua
local value = securecallfunction(rawget, someTable, "key")
```

## `securecallmethod(object, method, ...)`

Calls `object[method](object, ...)` and returns its results.

- `object` must be a table and `method` a string. Another value causes an
  error such as `bad argument #1 to 'securecallmethod' (table expected,
  got nil)`.
- The call reads `object[method]` without the metatable of `object`. A
  method that `object` gets only through `__index` is not found.
- If `object[method]` is not a function, or the method has an error, the
  error goes to the error handler and `securecallmethod` returns nothing.

```lua
if securecallmethod(pool, "Release", object) then
    -- released
end
```

## `secureexecuterange(tbl, func, ...)`

Calls `func(key, value, ...)` for each key and value of `tbl`, in the
order that `next` gives. Returns nothing.

- `tbl` must be a table and `func` a function. Another value causes the
  error `Usage: secureexecuterange(table, callback)`.
- An error in one call goes to the error handler. The calls for the other
  entries still occur.
- `func` can change or remove the values of keys that `tbl` has. Do not
  add keys to `tbl` during the calls: as with `next`, the entries that
  follow are then not known.

```lua
secureexecuterange(callbacks, function(owner, callback, ...)
    callback(owner, ...)
end, event, arg1)
```

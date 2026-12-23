# Timer

## `C_Timer.After(seconds, callback)`

Calls `callback` one time after `seconds`. Returns nothing. `callback`
gets no arguments.

```lua
C_Timer.After(0.5, function() print("half a second later") end)
C_Timer.After(0, function() print("next frame") end)
```

## `C_Timer.NewTimer(seconds, callback)`

Calls `callback` one time after `seconds`, and returns its container
(`cbObject`). `callback` gets the container as its one argument.

```lua
local timer = C_Timer.NewTimer(10, function() print("never if I cancel") end)
timer:Cancel()              -- the callback does not run
print(timer:IsCancelled())  -- true
```

## `C_Timer.NewTicker(seconds, callback[, iterations])`

Calls `callback` every `seconds`, and returns its container
(`cbObject`). `callback` gets the container as its one argument, so a
ticker can stop itself:

```lua
C_Timer.NewTicker(1, function(ticker)
  if done() then ticker:Cancel() end
end)

C_Timer.NewTicker(0.25, function() print("tick") end, 8)  -- 8 calls, 250ms apart
```

`iterations` is the number of calls. Without it, the ticker runs until
you cancel it. A value of 0 also runs until you cancel it.

The next call comes `seconds` after the last call. A long frame does
not cause extra calls to make up the lost time. A `seconds` of 0 calls
`callback` one time in each frame.

### Rules for the three functions

- `seconds` must be a finite number.
- `callback` is a Lua function, or a container from
  [`C_FunctionContainers.CreateCallback`](#c_functioncontainerscreatecallbackfunc).
  Another value causes the usage error at argument 2.
- `iterations` must be a number from 0 to 4294967295.
- A negative `seconds` does not make a timer. It causes the error
  `After(): C_Timer.After requires a non-negative duration`. NewTimer
  and NewTicker give the same error with their names, and both use the
  text `C_Timer.NewTicker`.
- A `seconds` of more than 4294967.295 does not make a timer. It causes
  the error `After(): C_Timer.After duration is too large`. NewTimer and
  NewTicker give this error with the same names as above.
- Timers count in whole milliseconds. A timer for 0.0005 seconds is the
  same as a timer for 0. A timer for 0 runs on a later frame, never in
  the frame that made it.
- An error in `callback` goes to the error handler. The other timers
  still run.
- After a reload, no timer from before the reload runs.

### The returned container

The container is the one that holds `callback`. If `callback` is a
container, NewTimer and NewTicker return that same container. Thus
`C_Timer.NewTimer(1, cb) == cb` is `true`. If `callback` is a function,
the container is new. The container that `callback` gets is the
returned container.

- `Cancel()` stops the timer. It also stops each other timer that holds
  the same container.
- `IsCancelled()` is `true` only after `Cancel()` or a reload. It stays
  `false` after the timer makes its last call.
- `Invoke(...)` calls the function at once, with the arguments.

## `C_FunctionContainers.CreateCallback(func)`

Returns a container for the Lua function `func`. You can give it to the
`C_Timer` functions as the callback, and cancel it later. `func` must be
a Lua function. Another value causes the error
`Usage: C_FunctionContainers.CreateCallback(func)`.

A container has these methods:

- `callback:Invoke(...)` calls `func` with the arguments. It returns no
  value. An error in `func` goes to the error handler. After `Cancel`, it
  does nothing.
- `callback:Cancel()` releases `func`. Every timer that holds the
  container stops.
- `callback:IsCancelled()` returns `true` after `Cancel`, and after a
  reload.

You can set your own fields on a container. You cannot replace a method:
`callback.Cancel = nil` causes the error
`Attempted to assign to read-only key Cancel`. Two values are equal only
when they are the same container. You cannot call a container directly.

```lua
local cb = C_FunctionContainers.CreateCallback(function() print("tick") end)
C_Timer.NewTicker(1, cb)
C_Timer.NewTicker(5, cb)
cb:Cancel()   -- stops both tickers
```

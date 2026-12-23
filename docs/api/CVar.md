# CVar

Every `C_CVar` function is available on the login and character screens as
well as in the world, except `RegisterCVar`, which is in the world only.

A missing `name` or `index`, or one of the wrong type, raises the call's
usage error, for example
`bad argument #1 to '?' (Usage: local value = C_CVar.GetCVarBool(name))`.
A name that isn't a cvar is not an error. A console command isn't a cvar.

**Interface Options.** The AddOns tab of Interface Options has a
**WrathClassicAPI** page. It lists every cvar that WrathClassicAPI adds,
in sections, with what it does, its default and its value. An on/off cvar
has a check box, a cvar with a few named values has a dropdown, and any other
cvar has a box: type a value and press Enter. The change is immediate, and
Okay and Cancel do not undo it. A value that differs from its default shows
in green, with a button that sets that cvar back to its default. **Defaults**
sets every cvar on the page back to its default. The search box shows only
the cvars whose name or description holds the text. A value that holds
control characters, such as that of `nameplateStackingTypes`, shows each one
as `\N` (its byte value) and can't be changed on the page. The page is in
English only.

## `C_CVar.GetCVar(name)` / `C_CVar.SetCVar(name, value [, scriptCVar])` / `C_CVar.GetCVarDefault(name)` / `C_CVar.RegisterCVar(name [, value])`

`GetCVar` returns the cvar's value as a string, or `nil` when no cvar has
that name. `GetCVarDefault` returns its default value, or nothing when no
cvar has that name.

`SetCVar` sets the value and returns `true`. A `nil` value sets `"0"`. It
returns nothing, and changes nothing, for a name that isn't a cvar, a
read-only cvar, and a protected cvar while protected actions aren't
allowed (in combat). When `scriptCVar` is given, it also fires
`CVAR_UPDATE(scriptCVar, value)`.

`RegisterCVar` is the global `RegisterCVar` under the namespace.

```lua
C_CVar.SetCVar("cameraDistanceMax", "25")   -- true
C_CVar.GetCVar("cameraDistanceMax")         -- "25"
C_CVar.GetCVar("doesNotExist")              -- nil
```

## `C_CVar.GetCVarBool(name)`

Returns the cvar's value as `true` or `false`, or `nil` when no cvar has
that name. The global `GetCVarBool` returns `1` or `nil`, so it can't tell
"off" from "no such cvar".

```lua
C_CVar.GetCVarBool("autoLootDefault")   -- true or false
C_CVar.GetCVarBool("doesNotExist")      -- nil
```

`"1"` and other non-zero numbers count as `true`, as does `"true"` in any
case. `"0"`, an empty value and other text count as `false`.

## `C_CVar.GetCVarInfo(name)`

Returns a cvar's value, its default, and what may be done to it:

```lua
local value, defaultValue, isStoredServerAccount, isStoredServerCharacter,
      isLockedFromUser, isSecure, isReadOnly = C_CVar.GetCVarInfo("cameraDistanceMax")
```

| Return | Meaning |
|---|---|
| `value` | The current value. |
| `defaultValue` | The value it started with. |
| `isStoredServerAccount` | `true` when the server stores it for your account. |
| `isStoredServerCharacter` | `true` when the server stores it for this character. |
| `isLockedFromUser` | `true` when the game locks it from change. `SetCVar` refuses to change it. |
| `isSecure` | `true` when `SetCVar` can change it only while protected actions are allowed. |
| `isReadOnly` | `true` when it is read-only. `SetCVar` refuses to change it. |

Returns nothing for a name that isn't a cvar.

## `C_CVar.DoesCVarExist(name)`

Returns whether `GetCVar` and `SetCVar` can see a cvar by that name. A
WrathClassicAPI extension.

```lua
C_CVar.DoesCVarExist("cameraDistanceMax")   -- true
C_CVar.DoesCVarExist("doesNotExist")        -- false
```

It's true exactly when `C_CVar.GetCVarInfo(name)` returns values, and
`false` for anything that isn't a string.

## `C_CVar.AreCVarsLoaded()`

Returns whether the game has loaded its settings. Always `true` by the time
any addon runs, because settings load when the game starts. It's here so
ported code that checks it keeps working.

## `C_CVar.GetCVarBitfield(name, index)` / `C_CVar.SetCVarBitfield(name, index, value)`

Read or write one bit of a cvar, so one cvar can hold many separate on/off
settings. The index counts from 1.

```lua
RegisterCVar("myAddonSeen", "")

C_CVar.SetCVarBitfield("myAddonSeen", 3, true)
C_CVar.GetCVarBitfield("myAddonSeen", 3)   -- true
C_CVar.GetCVarBitfield("myAddonSeen", 4)   -- false
```

The bits use the same format as the game's own Dungeon Finder settings, so
`C_CVar.GetCVarBitfield("lfdSelectedDungeons", dungeonID + 1)` tells you
whether a dungeon is ticked in the Dungeon Finder. Store your own bits in a
cvar you register for them. The value is no longer a readable number.

The index may be 1 to 1524. An index below 1 raises the usage error.
`GetCVarBitfield` returns `false` for an index above 1524, and `nil` for a
name that isn't a cvar.

`SetCVarBitfield` returns `true` when it wrote the bit. It returns nothing
for an index above 1524, a name that isn't a cvar, and a cvar `SetCVar`
would refuse to change. A write is saved the same way `SetCVar` saves, and
setting one bit leaves the others alone. It takes an optional fourth
argument, `scriptCVar`: when given, the write also fires
`CVAR_UPDATE(scriptCVar, newValue)`, where `newValue` is the cvar's whole
new value.

## `C_CVar.SetTempCVar(name, value)` / `C_CVar.RemoveTempCVar(name)`

`SetTempCVar` changes a cvar for this session only. The game uses the new
value at once but never saves it. `RemoveTempCVar` puts back the value the
cvar had before the first `SetTempCVar`. Neither returns anything.

```lua
-- The saved value of cameraDistanceMax is "15".
C_CVar.SetTempCVar("cameraDistanceMax", "40")
GetCVar("cameraDistanceMax")      -- "40"
-- After /reload or logout, the saved value is still "15".
C_CVar.RemoveTempCVar("cameraDistanceMax")
GetCVar("cameraDistanceMax")      -- "15"
```

Use this pair for a mode that changes several cvars and later turns off,
without touching the user's saved settings.

- Calling `SetTempCVar` twice on one cvar: `RemoveTempCVar` puts back the
  value from before the first call.
- `SetCVar` on a cvar with a temp value replaces it. The game saves the new
  value, and `RemoveTempCVar` then leaves the cvar alone.
- A `nil` value sets an empty string.
- `RemoveTempCVar` does nothing for a cvar without a temp value.

Both raise the same errors as `SetCVar`: for a name that isn't a cvar, and
for a read-only cvar. A cvar that only takes effect after a restart can't be
set for the session, so both raise an error for one of those too.

## `CVAR_UPDATE(cvarName, value)`

Fires in the world when a cvar's value changes, however it changed: `SetCVar`,
`C_CVar.SetCVar`, a `/console` command, an Interface Options control, or the
game itself. `cvarName` is the cvar's name and `value` is its value when the
event fires.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CVAR_UPDATE")
f:SetScript("OnEvent", function(self, event, cvarName, value)
    if cvarName == "cameraDistanceMax" then
        print("Max camera distance is now", value)
    end
end)
```

- The event fires at the start of the next frame, not inside the call that
  changed the cvar. A cvar that changes more than once in one frame fires
  once, with the value it has then. One that changes and changes back within
  a frame fires nothing.
- Setting a cvar to the value it already has fires nothing, and so does
  registering a cvar.
- `cvarName` is spelled as the game spells the cvar, whatever case the call
  that changed it used.
- A cvar that `GetCVar` can't see never fires.
- When `SetCVar`, `C_CVar.SetCVar` or `C_CVar.SetCVarBitfield` gets a
  `scriptCVar` argument, `CVAR_UPDATE(scriptCVar, value)` also fires at once,
  inside the call. The change fires again by the cvar's name at the start of
  the next frame.

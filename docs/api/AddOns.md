# AddOns

Every `C_AddOns` function below takes an addon as `name`: the addon's
folder name, or an index from `1` to `GetNumAddOns()`. Blizzard addons
can only be named, because the index range covers the AddOns list, which
does not include them. An unknown name is not an error. An index out of
range raises
`bad argument #1 to '?' (Invalid index 99. AddOn index must be in the range of 1 to 12 - <usage>)`,
and any other value, `nil` included, raises the function's usage error.

## `C_AddOns.GetAddOnLocalTable(name)`

Returns the addon's private namespace table: the table the addon's own
files receive as their second `...` value, in the
`local addOnName, addon = ...` idiom. Other addons can then read its
shared state without a global.

```lua
-- Inside MyAddon's own files:
local addOnName, addon = ...
addon.shared = { greeting = "hi" }

-- From any other addon, after MyAddon has loaded:
local t = C_AddOns.GetAddOnLocalTable("MyAddon")
print(t.shared.greeting)   -- "hi"
```

The addon must opt in with the TOC line `## AllowAddOnTableAccess: 1`.
Without it, or with the value `0`, the call returns nothing, even for a
loaded addon. The line goes with the other `##` lines, in any order:

```
## Interface: 30300
## Title: MyAddon
## AllowAddOnTableAccess: 1
MyAddon.lua
```

Returns nothing for:

- an unknown addon name
- a loaded addon whose TOC doesn't declare `AllowAddOnTableAccess: 1`
- a load-on-demand addon that hasn't loaded yet

Names are case-insensitive: `C_AddOns.GetAddOnLocalTable("MYADDON")`
finds a folder named `MyAddon`.

## `C_AddOns.IsAddOnLoaded(name)`

Returns two booleans for an addon: `loadedOrLoading`, then `loaded`.

```lua
local loadedOrLoading, loaded = C_AddOns.IsAddOnLoaded("Blizzard_AuctionUI")
if not loadedOrLoading then
    LoadAddOn("Blizzard_AuctionUI")
end
```

`loadedOrLoading` turns `true` as soon as the addon starts loading, so
it is already `true` inside the addon's own files; `loaded` turns `true`
once it has finished, just before its `ADDON_LOADED` fires. Both are `false` for an addon that isn't installed.

## `C_AddOns.GetAddOnOptionalDependencies(name)`

Returns the addons listed in an addon's `## OptionalDeps` TOC line, as
separate return values in the order they appear.

```lua
-- ## OptionalDeps: Ace3, LibSharedMedia-3.0
local deps = { C_AddOns.GetAddOnOptionalDependencies("MyAddon") }
-- deps = { "Ace3", "LibSharedMedia-3.0" }
```

Returns nothing for an addon without optional dependencies or one that
isn't installed. The required list (`## Dependencies`) comes from the
stock `GetAddOnDependencies`.

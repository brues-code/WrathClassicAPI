# Regions

## `Region:SetShown([shown])`

Shows the frame, texture or font string when `shown` is true, and hides it
when `shown` is false, `nil` or missing. Any value other than `false` and
`nil` counts as true.

```lua
closeButton:SetShown(isEditable)
icon:SetShown(texturePath ~= nil)
label:SetShown(not compact)
```

A protected frame obeys the same rules as `Show` and `Hide`: during combat,
addon code cannot show or hide it, and the attempt raises
`ADDON_ACTION_BLOCKED`.

## `Region:GetSourceLocation()`

Returns where a frame, texture or font string was made, as `"file:line"`:

- made by a script (`CreateFrame`, `CreateTexture`, `CreateFontString`): the
  script file and the line of the call;
- defined in XML: the XML file and the line of the element's opening tag.

```lua
local f = CreateFrame("Frame")   -- line 12 of Interface\AddOns\MyAddon\Core.lua
f:GetSourceLocation()             -- "Interface\AddOns\MyAddon\Core.lua:12"
UIParent:GetSourceLocation()      -- "Interface\FrameXML\UIParent.xml:" and a line
```

The file is the nearest one in the call stack. A call from a `/run` line or
other string code counts as the file that ran it, and a file named with
[`AddSourceLocationExclude`](#addsourcelocationexcludefilename) counts as the
file that called into it.

- `CreateFrame` with a template: the frame, and the frames its template makes,
  take the line of the call. The template's textures and font strings keep
  their XML elements. `OnLoad` can already ask.
- `CreateTexture` or `CreateFontString` with a template: the template's
  element.
- An XML object that inherits templates: its own element.
- A texture or font string with no location of its own (one the game makes)
  answers with its frame's. Anything else with no location returns
  `"UnknownFile:0"`.

The `enableSourceLocationLookup` cvar (default `1`) turns file names on. At
`0` the file reads `UnknownFile` and the line stays, and an object made while
it is `0` keeps `UnknownFile` after it is set back to `1`.

## `GetSourceLocation()`

Returns `"@file:line"` for the code that called the function that calls
`GetSourceLocation()`: two calls up. The file keeps its leading `@`.

```lua
local function Where()
    local location = GetSourceLocation()
    return location
end
Where()   -- "@Interface\AddOns\MyAddon\Core.lua:" and the line of this call
```

A C function two calls up gives `"=[C]:-1"`. Past the top of the call stack
it returns nothing.

## `AddSourceLocationExclude(fileName)`

Makes `Region:GetSourceLocation` skip every file whose path ends with
`fileName`, case and all, so the objects a helper file makes report the code
that called the helper.

```lua
-- In Interface\AddOns\MyAddon\Factory.lua:
AddSourceLocationExclude("Factory.lua")
```

It raises the usage error for a `fileName` that isn't a string, and an empty
one does nothing. The names last until the interface reloads. The library's
`Pools.lua` excludes itself, so a frame from `CreateFramePool` reports the
line that acquired it.

## `Region:GetDebugName([preferParentKey])`

Returns a name for a frame, texture or font string that the debug tools can
print:

- an object with a global name: that name;
- an object that its parent's table holds under a key: the parent's debug
  name, a dot and the key (`"CharacterFrame.TitleBg"`). A key that starts with
  a capital letter wins over one that does not;
- an object with a parent but no key: the parent's debug name, a dot and the
  object's address in lowercase hex (`"UIParent.1a2b3c4d"`);
- an object with no parent: its address alone.

With `preferParentKey`, a named object that has a parent uses the parent and
key form too, or `"ParentName, ObjectName"` when no key holds it. The choice
applies at every level of the chain. A parent whose debug name is `""` makes
the result `""`.

```lua
local f = CreateFrame("Frame", "MyFrame", UIParent)
f.Icon = f:CreateTexture()
f.Icon:GetDebugName()           -- "MyFrame.Icon"
f.Child = CreateFrame("Frame", "MyChild", f)
f.Child:GetDebugName()          -- "MyChild"
f.Child:GetDebugName(true)      -- "UIParent, MyFrame.Child"
```

In the last call, `MyFrame` also takes the parent form: `UIParent` holds it
under no key, so it reads `"UIParent, MyFrame"`.

## `Region:IsForbidden()`

Returns whether insecure code is kept from using the frame, texture or font
string. No object is forbidden, so it returns `false`.

## `C_Widget.IsWidget(value)` / `IsFrameWidget(value)` / `IsRenderableWidget(value)`

Each takes any value and returns `true` or `false`. They do not raise an
error.

| Function | `true` for |
|---|---|
| `IsWidget` | a frame, texture or font string |
| `IsFrameWidget` | a frame of any type |
| `IsRenderableWidget` | a texture or font string |

Animations, animation groups, Font objects and plain tables give `false`.

```lua
C_Widget.IsWidget(UIParent)              -- true
C_Widget.IsRenderableWidget(UIParent)    -- false
C_Widget.IsWidget(GameFontNormal)        -- false
```

# Mixins

The table-mixin primitives — global functions for composing a table from
reusable sets of methods and fields.

## `Mixin(object, ...)` / `CreateFromMixins(...)`

`Mixin(object, ...)` shallow-copies every key/value from each following table
argument onto `object` and returns `object`. `CreateFromMixins(...)` is
`Mixin({}, ...)` — it returns a fresh table with the mixins applied. Every
argument must be a table: a `nil` or other non-table argument (usually a
misspelt or not-yet-loaded mixin) raises a usage error.

```lua
local o = Mixin({ x = 1 }, { y = 2 }, { z = 3 })
-- o = { x = 1, y = 2, z = 3 }

local color = CreateFromMixins(ColorMixin)  -- fresh object carrying the mixin's methods
```

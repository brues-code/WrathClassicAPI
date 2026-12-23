# Glyphs

A **glyphID** names one glyph, such as Glyph of Fireball, whichever socket
it is in. `GetGlyphSocketInfo` returns the glyphID of the glyph in a socket,
and the calls below take it.

## `GetGlyphSocketInfo(socket [, talentGroup])` — glyphID

Returns a fifth value after `enabled, glyphType, glyphSpellID, icon`: the
`glyphID` of the glyph in the socket, or `nil` when the socket is empty.

```lua
local enabled, glyphType, glyphSpellID, icon, glyphID = GetGlyphSocketInfo(1)
```

## `C_GlyphInfo.GetGlyphInfoByID(glyphID)`

Returns `name, glyphType, isKnown, icon, spellID, link` for a glyph, or
nothing for an unknown glyphID or a glyph that no glyph item applies.

| Value | Type | Description |
|-------|------|-------------|
| `name` | string | The glyph's name, such as `"Glyph of Fireball"` |
| `glyphType` | number | `1` major, `2` minor, as `GetGlyphSocketInfo` returns it |
| `isKnown` | boolean | Always `false`: glyphs are items, not learned |
| `icon` | string | The icon texture path of the glyph's spell |
| `spellID` | number | The spell the glyph gives you |
| `link` | string | A glyph link, as `GetGlyphLink` makes it |

The first call reads the spell data once, so it can take a moment.

```lua
local name, glyphType, _, icon, spellID, link = C_GlyphInfo.GetGlyphInfoByID(glyphID)
```

## `C_GlyphInfo.GetGlyphLink(glyphIndex, glyphID)`

Returns a glyph link for `glyphID` in your socket `glyphIndex` (1 to 6).
Returns `""` for an empty socket, an unknown glyph, or `glyphIndex` 7 to 9,
and nothing for a higher index. A non-number argument raises a usage error.

```lua
local _, _, _, _, glyphID = GetGlyphSocketInfo(2)
if glyphID then
    ChatEdit_InsertLink(C_GlyphInfo.GetGlyphLink(2, glyphID))
end
```

## `GetPendingGlyphInfo()`

Returns the name of the glyph you are placing: after you use a glyph item,
until you click a socket or cancel. Returns nothing when you are not placing
a glyph.

```lua
local newGlyph = GetPendingGlyphInfo()
if newGlyph then
    print("Choose a socket for " .. newGlyph)
end
```

# Textures

Masks clip a texture to the shape of another image's alpha channel:
where the mask is opaque the texture shows, and where it is transparent
the texture is hidden. Outside the mask's rectangle the texture is
hidden. These are real methods (`:call`) on every Frame and Texture.

A texture takes up to 7 masks at once, and every mask is applied
together. Masks follow the mask's position and size every frame, so
moving, resizing or animating a mask moves the clip with it. Masks do
not follow `SetRotation`. A masked texture ignores `SetDesaturated` and
`SetDesaturation` while it has masks.

In XML, a `<Layer>` takes a `<MaskTexture>` with `<MaskedTextures>`, and a
texture takes `mask="file"`. See
[XMLTemplates](XMLTemplates.md#masktexture-and-maskedtextures).

## `Frame:CreateMaskTexture([name[, layer[, inherits]]])`

Creates a mask and returns it. Takes the same arguments as
`Frame:CreateTexture`. The mask is a hidden Texture: give it an image
with `:SetTexture(path)`, and position it with `:SetPoint` /
`:SetAllPoints` / `:SetSize`. It is never drawn itself.

```lua
local icon = frame:CreateTexture(nil, "ARTWORK")
icon:SetAllPoints()
icon:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark")

local mask = frame:CreateMaskTexture()
mask:SetAllPoints(icon)
mask:SetTexture("Interface\\Minimap\\UI-Minimap-Background")
icon:AddMaskTexture(mask)   -- round icon
```

## `Texture:AddMaskTexture(mask)`

Clips the texture to `mask`. Call it again with other masks to add
more. Adding a mask the texture already has does nothing. `mask` can
be any Texture; one from `CreateMaskTexture` is hidden so only its
shape is used. One mask can clip many textures, including textures on
other frames.

## `Texture:RemoveMaskTexture(mask)`

Removes `mask` from the texture. A missing `mask`, or one that is not a
texture, raises the usage error, as it does for `AddMaskTexture`.

## `Texture:GetNumMaskTextures()`

Returns the number of masks added with `AddMaskTexture`.

## `Texture:GetMaskTexture(index)`

Returns the `index`-th mask (in the order they were added), or `nil`.

## `Texture:SetMask(file)`

Clips the texture to the image at `file`, stretched over the
texture's own rectangle. `SetMask("")` removes it. A missing or
non-string `file` raises the usage error.
An image that can't be loaded leaves the current mask unchanged. This
mask counts toward the 7-mask limit and applies together with any
`AddMaskTexture` masks.

```lua
icon:SetMask("Interface\\Minimap\\UI-Minimap-Background")
```

## `Texture:SetDesaturation(amount)` / `Texture:GetDesaturation()`

Removes some or all of the colour from a texture. `amount` is a number
from `0` (full colour) to `1` (grey). Values outside this range are
clamped. `GetDesaturation` returns the amount.

```lua
icon:SetDesaturation(0.5)   -- half of the colour is gone
icon:GetDesaturation()      -- 0.5
```

`SetDesaturated(true)` is the same as `SetDesaturation(1)`, and
`SetDesaturated(false)` is the same as `SetDesaturation(0)`. All of these
change the same setting, so `SetDesaturated(false)` also clears a partial
amount. `SetDesaturated()` with no argument is `SetDesaturated(false)`.
`SetDesaturated` returns `1` when the client can draw the result, else
`nil`. `IsDesaturated()` returns `true` while the amount is more than `0`.

- A new image file (`SetTexture(path)`) sets the amount back to `0`, as it
  does for `SetDesaturated`. A solid colour (`SetTexture(r, g, b)`) keeps it.
- The grey part does not take the `SetVertexColor` tint, as with
  `SetDesaturated(true)`. At `0.5`, a tinted texture is half tinted colour
  and half plain grey.
- With the `ADD` or `MOD` blend modes, the texture is grey from `0.5` and
  up, and in full colour below `0.5`.

## `Texture:SetTexture(file [, wrapModeHorizontal [, wrapModeVertical [, filterMode]]])`

Shows an image file. Returns `true` when the file loads, else `false`.

`wrapModeHorizontal` and `wrapModeVertical` set what the texture shows where
its texture coordinates go past `0` or `1`, one argument for each axis:

| Value | Result |
|---|---|
| `"REPEAT"` or `true` | The image repeats (tiles). |
| `"CLAMP"`, `"CLAMPTOBLACK"`, `"CLAMPTOBLACKADDITIVE"`, `"CLAMPTOWHITE"`, `"MIRROR"`, `false`, `nil` or no argument | The edge pixels of the image stretch. |

Mode names are not case-sensitive. A name that is not in the table also
clamps. `SetTexture(file, true)` with no fourth argument repeats both axes.

`filterMode` is `"NEAREST"`, `"LINEAR"` or `"TRILINEAR"`. Without it, or
with another value, the texture uses the client's normal filter for UI
textures.

```lua
-- A background that tiles in both directions.
bg:SetTexture("Interface\\DialogFrame\\UI-DialogBox-Background", "REPEAT", "REPEAT")
bg:SetTexCoord(0, 4, 0, 2)
```

A call with the file that the texture already shows and other wrap modes
changes the wrap, and the texture keeps its desaturation. A call with that
file and no wrap arguments changes nothing, so a texture that tiles keeps
tiling.

`SetTexture(r, g, b [, a])` fills the texture with a solid colour.
`SetTexture()` and `SetTexture(nil)` clear the texture.

In XML, use the texture attributes `hWrapMode` and `vWrapMode`. See
[XMLTemplates](XMLTemplates.md#hwrapmode-and-vwrapmode).

## `Texture:SetColorTexture(colorR, colorG, colorB [, a])`

Fills the texture with one solid colour. Each value is a number from `0` to
`1`. Values outside this range are clamped. Without `a`, the colour is
opaque. Returns nothing.

```lua
local bg = frame:CreateTexture(nil, "BACKGROUND")
bg:SetAllPoints()
bg:SetColorTexture(0, 0, 0, 0.5)   -- half-transparent black
```

Each colour value can be a number or a string that holds a number. `a` must
be a number. Any other value raises
`Usage: self:SetColorTexture(color [, a])`.

## `Texture:GetTextureFilePath()`

Returns the path of the file the texture shows, the same path `GetTexture`
returns. Returns `nil` when the texture shows no file: it was never set, or
it is filled with a colour.

```lua
icon:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark")
icon:GetTextureFilePath()   -- "Interface\\Icons\\INV_Misc_QuestionMark"
bg:SetColorTexture(0, 0, 0)
bg:GetTextureFilePath()     -- nil
```

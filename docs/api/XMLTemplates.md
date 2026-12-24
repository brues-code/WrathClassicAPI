# XMLTemplates

Frames and actors take three more things in XML: a `mixin` attribute,
`<KeyValues>` and `method` script handlers. Frames include every frame
type, whether it comes from an XML file or from `CreateFrame` with a
template. All three work through `inherits`, and a template's settings
apply to every frame made from it. Frames, textures and font strings also
take a `parentArray` attribute and anchors with `relativeKey`, and a frame's
script handlers take `inherit`. Frames take `scale`, `registerForDrag` and
`useParentLevel`, a top-level frame element can define a frame type with
`intrinsic`, textures take `desaturated`, `mask`, `hWrapMode` and
`vWrapMode`, a `<Layer>` can
hold a `<MaskTexture>`, and a `<Color>` element can name a global colour.

## `mixin="Name, ..."`

Each name is a global table. Its fields are copied onto the frame's table,
as `Mixin(frame, Name, ...)` does. The copy happens before any part of the
frame loads, so `<KeyValues>`, script handlers and `OnLoad` can use the
mixin's methods. The templates' mixins go first, in `inherits` order, and
the frame's own go last. A name that is not a global table is skipped, and
a warning goes to the XML log.

## `<KeyValues>`

Sets fields on the frame's table when the frame loads, before `OnLoad`.
The template's values apply first, so the frame's own values win.

```xml
<Frame name="MyFrame" mixin="MyFrameMixin">
    <KeyValues>
        <KeyValue key="layoutIndex" value="3" type="number"/>
        <KeyValue key="showTooltip" value="true" type="boolean"/>
        <KeyValue key="tooltipFrame" value="GameTooltip" type="global"/>
    </KeyValues>
</Frame>
```

| Attribute | Notes |
|-----------|-------|
| `key` | The field name. Required. |
| `value` | The value as text. Required unless `type="nil"`. |
| `type` | `string` (the default), `number`, `boolean`, `nil` or `global`. `global` looks the text up as a global; a dotted path such as `"MyMixin.Modes.Large"` walks one field at a time, and gives `nil` where a step is not a table. |
| `keyType` | The key's type, from the same list. The default is `string`. |

## `<Scripts>` `method="Name"`

The handler is the frame's own field `self.Name`. This is usually a
function from its mixin. The field must hold a function when the frame
loads, or the handler stays empty and a warning goes to the XML log.

```xml
<Frame name="MyFrame" mixin="MyFrameMixin">
    <Scripts>
        <OnLoad method="OnLoad"/>
        <OnShow method="OnShow"/>
    </Scripts>
</Frame>
```

## `parentArray="Name"`

On a frame, texture or font string. The object is added to the end of its
parent's `Name` table, in the order the objects load. The children an XML
frame defines are in the table when its `OnLoad` runs. The first object makes
the table, and a `Name` field that holds something other than a table is
replaced. On a template, every object made from it is added, also by
`CreateFrame` and `CreateTexture` with the template. An object with no parent
is not added.

```xml
<Frame name="MyList">
    <Frames>
        <Button parentArray="Buttons"/>
        <Button parentArray="Buttons"/>
    </Frames>
</Frame>
```

`MyList.Buttons[1]` and `MyList.Buttons[2]` are the two buttons.

## `<Anchor relativeKey="$parent.Key">`

On an `<Anchor>` of a frame, texture or font string, in place of
`relativeTo`. The anchor is relative to the object at the key path, so the
objects need no global names:

```xml
<Frame name="MyFrame">
    <Layers>
        <Layer level="ARTWORK">
            <Texture parentKey="Icon">
                <Size x="16" y="16"/>
                <Anchors>
                    <Anchor point="LEFT"/>
                </Anchors>
            </Texture>
            <FontString parentKey="Label" inherits="GameFontNormal">
                <Anchors>
                    <Anchor point="LEFT" relativeKey="$parent.Icon" relativePoint="RIGHT" x="4"/>
                </Anchors>
            </FontString>
        </Layer>
    </Layers>
</Frame>
```

The path starts at the object that has the anchor, and its parts are
separated by dots. `$parent` (in any case) goes to the parent. Any other
part goes to the object at that key of the current object's table, so
`"$parent.Child.Icon"` is the parent's `Child`, then that object's `Icon`.

The path is read while the object loads. A key that is set later is not
found: an object that loads after this one in the XML, or a frame in
`<Frames>` when the anchor is on a texture or font string (the layers load
first). Where a part finds no object, the path stops at the object before
it. These go to the XML log, and the anchor stays on the parent:

- the path stops at the object itself (`... anchored to itself`);
- `$parent` has no parent (`Couldn't find relative key`);
- the object is not a frame, texture or font string (`Attempt to anchor to
  non-region`);
- the anchor also has `relativeTo` (`has relativeTo AND relativeKey`). The
  `relativeTo` anchor is kept.

## `<Scripts>` `inherit="prepend"` / `inherit="append"`

On a frame's script handler. The handler adds to the one that the frame's
templates set, and does not replace it. With `prepend`, the template's
handler runs first. With `append`, this handler runs first. Both get the
same arguments.

```xml
<Button name="MyButton" inherits="MyButtonTemplate">
    <Scripts>
        <OnEnter inherit="prepend">self.Highlight:Show();</OnEnter>
        <OnClick inherit="append" method="OnClick"/>
    </Scripts>
</Button>
```

The handler can be a body, `function` or `method`. An element with
`inherit` and no handler keeps the template's handler. When a frame has
more than one template, the handler that its last template sets is the one
added to. A template's own `inherit` handlers join first, so a chain of
templates adds up in order.

## `intrinsic="true"`

On a top-level frame element. The element defines a new frame type instead
of a frame. Its `name` is the type name, and its tag (`Frame`, `Button`,
`EditBox` and the others) is the type the new type is built on.

```xml
<Frame name="MyEventFrame" mixin="MyEventFrameMixin" intrinsic="true">
    <Scripts>
        <OnLoad method="OnLoad_Intrinsic"/>
        <OnShow method="OnShow_Intrinsic" intrinsicOrder="postcall"/>
    </Scripts>
</Frame>

<MyEventFrame name="MyFrame" parent="UIParent"/>
```

```lua
local frame = CreateFrame("MyEventFrame", nil, UIParent)
frame:GetObjectType()   -- "Frame"
```

A frame of the new type, from XML or from `CreateFrame`, gets the
definition before anything else: its mixins first, then its attributes,
layers, `<KeyValues>` and scripts, then its child frames before the frame's
own. Then come the frame's templates and its own element. A template
element with the new type as its tag also gives every frame made from it
the definition. `GetObjectType` returns the base type.

The definition's script handlers are the frame's
[intrinsic handlers](Frames.md#script-bindings-framegetscriptscripttype--bindingtype--framehookscriptscripttype-handler--bindingtype):
the frame keeps them whatever handlers it is given. `intrinsicOrder` on a
`<Scripts>` element picks the binding:

| `intrinsicOrder` | The handler runs |
|---|---|
| `"precall"`, or no attribute | before the frame's own handler. |
| `"postcall"` | after the frame's own handler and its `HookScript` hooks. |

A definition cannot have `inherits`, and needs a `name` that is not the
name of a virtual template. These go to the XML log, and the element
defines nothing. A name that the client already has as a frame type (such
as `StatusBar`) keeps the client's type, and the element defines nothing.

`EventFrame`, `EventButton`, `EventEditBox` and `EventScrollFrame` are
intrinsic types in the bundled addon.

## `scale="0.8"`

On a frame. Sets the frame's scale, as `Frame:SetScale` does. A value that
is not more than `0` is ignored. On a `Model` frame (and `PlayerModel`,
`DressUpModel`, `TabardModel`), `scale` stays the model's own scale and
does not change the frame's scale.

## `registerForDrag="LeftButton, RightButton"`

On a frame. The mouse buttons that start a drag (`OnDragStart`), as
`Frame:RegisterForDrag` takes them. Separate the names with commas or
spaces. A name that is not a mouse button is ignored.

```xml
<Frame name="MyMovableFrame" movable="true" enableMouse="true" registerForDrag="LeftButton">
    <Scripts>
        <OnDragStart>self:StartMoving()</OnDragStart>
        <OnDragStop>self:StopMovingOrSizing()</OnDragStop>
    </Scripts>
</Frame>
```

## `useParentLevel="true"`

On a frame. The frame is at its parent's frame level, not one level above
it. See [`Frame:SetUsingParentLevel`](Frames.md#framesetusingparentlevelusingparentlevel--frameisusingparentlevel).

## `desaturated="true"`

On a texture, including a button's `<NormalTexture>` and its other state
textures. The texture is grey, as
after `SetDesaturated(true)`. An empty value counts as `false`. A texture
made from a template with `desaturated="true"` is grey also when it sets
its own `file`. A later `SetTexture(path)` sets it back to full colour, as
it does after `SetDesaturated`.

## `<MaskTexture>` and `<MaskedTextures>`

A `<Layer>` can hold a `<MaskTexture>` beside its textures and font
strings. It takes the same attributes and children as a `<Texture>`, and
it is the same as a mask made with
[`Frame:CreateMaskTexture`](Textures.md#framecreatemasktexturename-layer-inherits).
Its `<MaskedTextures>` name the textures it masks, as
[`Texture:AddMaskTexture`](Textures.md#textureaddmasktexturemask) adds
them.

```xml
<Frame name="MyButton">
    <Layers>
        <Layer level="ARTWORK">
            <Texture parentKey="Icon" setAllPoints="true"/>
            <MaskTexture parentKey="IconMask" file="Interface\Minimap\UI-Minimap-Background" setAllPoints="true">
                <MaskedTextures>
                    <MaskedTexture childKey="Icon"/>
                </MaskedTextures>
            </MaskTexture>
        </Layer>
    </Layers>
</Frame>
```

Each `<MaskedTexture>` names one texture:

| Attribute | Notes |
|-----------|-------|
| `childKey` | A key path from the frame that holds the mask, as `relativeKey` takes it: `"Icon"` is the frame's `Icon`, `"Art.Icon"` is its `Art`, then that object's `Icon`, and `"$parent.Icon"` is the `Icon` of the frame's parent. |
| `target` | The global name of the texture. A leading `$parent` stands for the frame's name. When `target` is present, `childKey` is not read. |

The textures are found when the frame's whole `<Layers>` element has
loaded, so a mask can name a texture in a later layer. A texture that the
path or the name does not find gets a warning in the XML log
(`Can't find child texture to be masked`, `Can't find texture to be
masked`). A `<MaskTexture>` with `inherits` also masks the textures that
its template's `<MaskedTextures>` name.

## `hWrapMode` and `vWrapMode`

On a texture (also a `<MaskTexture>`). The wrap mode of each axis, with the
names [`Texture:SetTexture`](Textures.md#texturesettexturefile--wrapmodehorizontal--wrapmodevertical--filtermode)
takes: `REPEAT` tiles the image, and every other name clamps. They win over
`horizTile` and `vertTile`. A texture made from a template keeps the
template's modes also when it sets its own `file`.

```xml
<Texture parentKey="Background" file="Interface\DialogFrame\UI-DialogBox-Background"
         hWrapMode="REPEAT" vWrapMode="REPEAT" setAllPoints="true">
    <TexCoords left="0" right="4" top="0" bottom="2"/>
</Texture>
```

## `mask="file"`

On a texture. Masks the texture with the image file over the texture's own
rectangle, as [`Texture:SetMask(file)`](Textures.md#texturesetmaskfile)
does.

## `<Color color="NAME"/>`

A `<Color>` element can name a colour from
[`C_UIColor.GetColors()`](UIColor.md#c_uicolorgetcolors), in place of `r`,
`g` and `b`. Add `a` to change the colour's alpha. This works on every
`<Color>` element: textures, font strings, shadows, backdrops, button font
colours and model fog.

```xml
<FontString inherits="GameFontNormal">
    <Color color="RED_FONT_COLOR"/>
    <Shadow>
        <Color color="BLACK_FONT_COLOR" a="0.5"/>
    </Shadow>
</FontString>
```

When `color` is present, `r`, `g` and `b` are not read. The name is
case-sensitive. A name that is not in the table gives opaque black.

The functions below look up the virtual frame templates
(`<Frame virtual="true">` and others) that `inherits=` and the template
argument of `CreateFrame` use.

## `DoesTemplateExist(templateName)` / `C_XMLUtil.DoesTemplateExist(templateName)`

Returns `true` if a virtual frame template of that name is registered,
`false` otherwise. Case-insensitive. A `templateName` that is not a
string raises `Usage: DoesTemplateExist("template")` (the
`C_XMLUtil` form: `Usage: C_XMLUtil.DoesTemplateExist("name")`).

```lua
DoesTemplateExist("UIPanelButtonTemplate")            -- true
C_XMLUtil.DoesTemplateExist("NopeNotReal")            -- false
```

## `C_XMLUtil.GetTemplateInfo(templateName)`

Returns a table describing the template, or `nil` if no template of
that name exists. Case-insensitive.

| Field | Type | Notes |
|-------|------|-------|
| `type` | string | The template's frame type — `"Frame"`, `"Button"`, `"CheckButton"`, `"StatusBar"`, etc. |
| `width` | number | Declared `<Size>` width, or `0` if the template declares no size. |
| `height` | number | Declared `<Size>` height, or `0` if the template declares no size. |
| `keyValues` | table | The template's own `<KeyValues>` entries, an array of `{ key, keyType, type, value }`, each as written in the XML. The array is empty when the template has none. |
| `inherits` | string\|nil | The comma-delimited `inherits=` list, or `nil` if the template inherits nothing. |

Most templates declare no `<Size>` (they're sized by whatever consumes
them), so `width`/`height` come back `0` for those.

```lua
C_XMLUtil.GetTemplateInfo("UICheckButtonTemplate")
-- { type = "CheckButton", width = 32, height = 32, keyValues = {} }
C_XMLUtil.GetTemplateInfo("UIPanelButtonTemplate")
-- { type = "Button", width = 0, height = 0, keyValues = {} }
```

## `C_XMLUtil.GetTemplates()`

Returns an array of `{ name = templateName, type = frameType }` over
every registered virtual frame template. Fonts are not included. The
list reflects the XML currently loaded and is rebuilt on `/reload`.

```lua
local templates = C_XMLUtil.GetTemplates()
print(#templates)                                  -- e.g. 317
print(templates[1].name, templates[1].type)        -- FriendsFrameTabTemplate  Button
```

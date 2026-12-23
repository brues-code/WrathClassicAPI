# ModelScene

A `ModelScene` is a frame that shows any number of 3D models, called
actors, through a camera you place yourself. It has its own light and
fog. Create one with `CreateFrame("ModelScene")` or a `<ModelScene>`
XML element.

```lua
local scene = CreateFrame("ModelScene", nil, UIParent)
scene:SetSize(400, 300)
scene:SetPoint("CENTER")

-- A camera 14 yards back and 2 yards up, looking at the origin.
scene:SetCameraPosition(-14, 0, 2)
scene:SetCameraOrientationByYawPitchRoll(0, 0.1, 0)

local horse = scene:CreateActor()
horse:SetModelByCreatureDisplayID(2404)  -- Brown Horse
horse:SetYaw(math.pi / 4)
```

Coordinates are yards, with +Z up. The camera starts at the origin and
looks along +X.

## `ModelScene` frame methods

A `ModelScene` has every `Frame` method. `IsObjectType("Model")` is
false: it has none of the `Model` methods.

A missing or wrong argument raises the method's usage error, such as
`Usage: self:SetCameraPosition(position)`. A number argument must be
finite.

| Method | Description |
|---|---|
| `CreateActor([name [, template]])` | Adds an actor and returns it. `name` makes a global; `"$parent"` in it stands for the scene's name. `template` names an `<Actor virtual="true">` template. |
| `GetNumActors()` | Returns how many actors the scene has. |
| `GetActorAtIndex(index)` | Returns an actor, in creation order, or nothing for an index out of range. A non-number `index` raises `<name>:GetActorAtIndex(): Invalid index passed`. |
| `SetCameraPosition(x, y, z)` / `GetCameraPosition()` | Moves the camera. |
| `SetCameraOrientationByYawPitchRoll(yaw, pitch, roll)` | Points the camera. Yaw turns about +Z; a positive pitch looks down. |
| `SetCameraOrientationByAxisVectors(fx, fy, fz, rx, ry, rz, ux, uy, uz)` | Points the camera by its forward, right and up axes. The axes must be orthonormal: otherwise the camera does not change, and the call raises `<name>:SetCameraOrientationByAxisVectors(): Each vector must be orthonormal`. |
| `GetCameraForward()` / `GetCameraRight()` / `GetCameraUp()` | Return the camera's axes. |
| `SetCameraFieldOfView(fov)` / `GetCameraFieldOfView()` | Field of view in radians, from `0` to `2π`. Default `0.9424778`. |
| `SetCameraNearClip(near)` / `GetCameraNearClip()` | Default `0.2`. A value below `0` is `0`. |
| `SetCameraFarClip(far)` / `GetCameraFarClip()` | Default `100`. A value below `0` is `0`. |
| `Project3DPointTo2D(x, y, z)` | Returns `x, y, depth`: where a scene point appears, from the frame's bottom-left, in the frame's units times its effective scale. Returns nothing for a point at the camera. |
| `SetDrawLayer(layer)` / `GetDrawLayer()` | The layer the models draw on. Default `"ARTWORK"`. `GetDrawLayer` returns the layer and `0` (the sublevel). |
| `SetPaused(paused [, affectsGlobalPause])` | Pauses or resumes each actor that has a model now, as the actor's own `SetPaused` does. `affectsGlobalPause` (default `true`) also sets each actor's global pause. Actors created later are not paused. |
| `SetViewInsets(left, right, top, bottom)` / `GetViewInsets()` | Fits the camera's picture into the frame less these insets. Models still draw to the frame's edges. |
| `SetViewTranslation(x, y)` / `GetViewTranslation()` | Moves the camera's picture in the frame. |
| `SetAllowOverlappedModels(allow)` / `GetAllowOverlappedModels()` | Stored for compatibility. Default `false`. `allow` is required. |
| `SetLightType(type)` / `GetLightType()` | `Enum.ModelLightType`: `Directional` (0, default) or `Point` (1). |
| `SetLightVisible(visible)` / `IsLightVisible()` | Default `true`. |
| `SetLightDirection(x, y, z)` / `GetLightDirection()` | Default `(0, 1, 0)`. The direction is normalized. |
| `SetLightPosition(x, y, z)` / `GetLightPosition()` | Used by a point light. |
| `SetLightAmbientColor(r, g, b)` / `GetLightAmbientColor()` | Default `0.698` for each channel. |
| `SetLightDiffuseColor(r, g, b)` / `GetLightDiffuseColor()` | Default `(0.8, 0.8, 0.639)`. Both light colours are clamped to `0`-`1` and kept in steps of `1/255`. |
| `SetFogColor(r, g, b)` / `GetFogColor()` | Sets the fog colour and turns the fog on. |
| `SetFogNear(near)` / `GetFogNear()` / `SetFogFar(far)` / `GetFogFar()` | Fog distances. The defaults are too far away to fog anything. |
| `ClearFog()` | Turns the fog off. |

XML attributes: `drawLayer`, `fogNear`, `fogFar`. Child elements:
`<FogColor r="" g="" b=""/>` and `<ViewInsets left="" right="" top="" bottom=""/>`.

## `ModelSceneActor` methods

`GetObjectType()` returns `"ModelSceneActor"`. `GetParent()` returns the
scene. An actor is not a `Frame` or a `Region`.

| Method | Description |
|---|---|
| `SetModelByCreatureDisplayID(displayID)` | Shows a creature display, dressed as the world dresses it. Returns `true` on success. |
| `SetModelByPath(path)` | Shows a model file, such as `"Creature\\Murloc\\Murloc.m2"`. Returns `true` on success. A path that gives no model returns `false` and keeps the old model. |
| `SetModelByUnit(unit [, sheatheWeapons [, autoDress [, hideWeapons [, usePlayerNativeForm]]]])` | Shows a unit, such as `"player"` or `"target"`. Returns `true` on success, `false` when the unit does not exist or its model is not ready yet; try again on `UNIT_MODEL_CHANGED`. A player in its native form is shown dressed in what it wears (`autoDress`, default `true`), with weapons sheathed (`sheatheWeapons`, default `false`) or left off (`hideWeapons`, default `false`). With `usePlayerNativeForm` `false` (default `true`), a player in another form, such as cat form, is shown in that form. Any other unit is shown as it looks in the world. |
| `GetModelUnitGUID()` | The GUID of the unit shown, or `nil`. |
| `IsGeoReady()` | `true` once the model and its clothing are ready to show. |
| `TryOn(item [, handSlotName [, spellEnchantmentID]])` | Puts an item on a player shown by `SetModelByUnit`. `item` is an item ID, an item link, an `item:` string, a profession `enchant:` link (the item its recipe makes) or the name of an item. `handSlotName` is `"MAINHANDSLOT"` or `"SECONDARYHANDSLOT"`; without it a one-hander alternates between the hands. `spellEnchantmentID` sets a weapon's glow; the default is the link's enchant. Returns an `Enum.ItemTryOnReason`: `Success` (0), `NotEquippable` (2), or `DataPending` (3) while the item's data loads, after which the item goes on by itself. |
| `Undress([includeWeapons])` | Takes everything off, the weapons too unless `includeWeapons` is `false`. |
| `UndressSlot(inventorySlot)` | Takes off one slot, by inventory slot number (1 head ... 16 main hand, 17 off hand, 19 tabard). |
| `DressPlayerSlot(inventorySlot)` | Puts the unit's own item back in one slot. |
| `Dress()` | Shows the unit again, dressed in what it wears. |
| `SetSheathed(sheathed [, hidden])` / `GetSheathed()` | Weapons at the sheath points or in the hands; `hidden` takes them off until the next call. |
| `SetAutoDress(autoDress)` / `GetAutoDress()` | Whether a unit is shown dressed. `SetModelByUnit` sets it from its argument. |
| `AttachToMount(rider, animation [, spellKitVisualID])` | Seats `rider`, another actor of the same scene, on this actor's saddle, playing `animation` (`0` plays `91`, mounted). `spellKitVisualID` shows a spell visual kit on the rider; without it, the rider's kit is removed. The rider then moves with the mount, and its position, rotation and scale are relative to the saddle. Returns `false` when either actor has no model or the mount has no saddle. A new model on either actor takes the rider off. |
| `DetachFromMount(rider)` | Takes the rider off this actor. The rider keeps its animation. Returns `false` when the rider is not on this actor. |
| `CalculateMountScale(rider)` | The size of this mount, the scale of its creature display (`1` for a model not set by `SetModelByCreatureDisplayID`). The rider fits the mount at `1 / scale`. |
| `ClearModel()` | Removes the model. |
| `IsLoaded()` | `true` once the model is ready to show. |
| `GetModelPath()` | The model's file, or `""`. |
| `SetPosition(x, y, z)` / `GetPosition()` | Where the actor stands. |
| `SetYaw(yaw)` / `SetPitch(pitch)` / `SetRoll(roll)` and their getters | Radians. Yaw turns about +Z. |
| `SetScale(scale)` / `GetScale()` | Default `1`. A scale below `0.01` is `0.01`. |
| `SetAlpha(alpha)` / `GetAlpha()` | `0` to `1`, times the scene's alpha. |
| `SetUseCenterForOrigin(x, y, z)` / `IsUsingCenterForOrigin()` | For each axis, centres the model's current bounding box on the actor's position. |
| `Show()` / `Hide()` / `SetShown(shown)` / `IsShown()` | |
| `IsVisible()` | Shown, and the scene is visible. |
| `SetAnimation(animID [, variation [, speed [, offsetSeconds]]])` | Plays an animation. It loops. A non-number `animID` raises `<name>:SetAnimation(): Invalid animation type used`; an ID of `1866` or more is ignored. |
| `GetAnimation()` / `GetAnimationVariation()` | The variation reads `4294967295` when none was given. |
| `SetAnimationBlendOperation(op)` / `GetAnimationBlendOperation()` | `Enum.ModelBlendOperation`: `None` (0) or `Anim` (1, default), whether a new animation blends from the old one. Any other value raises the usage error. |
| `SetPaused(paused [, affectsGlobalPause])` / `GetPaused()` | Holds the animation on its current frame. `GetPaused` returns the actor's flag, then the global one. |
| `SetSpellVisualKit([kitID [, oneShot]])` / `GetSpellVisualKit()` | Shows a spell visual kit's effects on the model, at the model's attachment points, with the kit's tint and alpha. With `oneShot` the effects play once; without it they stay until the kit or the model changes. `0` or no ID removes the kit. A new model shows the same kit. |
| `PlayAnimationKit(animationKit [, isLooping])` / `StopAnimationKit()` | Have no effect: this client has no animation kits. |
| `GetActiveBoundingBox()` | Six numbers, bottom `x, y, z` then top `x, y, z`, of the current animation, in model space. Six `nil`s until the model loads. |
| `GetMaxBoundingBox()` | The same for the whole model. |
| `GetObjectType()` / `IsObjectType(type)` / `GetName()` / `GetParent()` | |
| `HasScript(type)` / `GetScript(type)` / `SetScript(type, func)` / `HookScript(type, func)` | |

Actor scripts: `OnLoad`, `OnUpdate(self, elapsed)`, `OnModelLoading`
(a model was set), `OnModelLoaded`, `OnModelCleared` and
`OnAnimFinished` (each time the animation reaches its end).

```lua
local murloc = scene:CreateActor()
murloc:SetScript("OnModelLoaded", function(self)
    local bx, by, bz, tx, ty, tz = self:GetActiveBoundingBox()
    print("height", tz - bz)
end)
murloc:SetModelByPath("Creature\\Murloc\\Murloc.m2")
murloc:SetAnimation(4)  -- walk
```

An actor template is a top-level `<Actor>` element. It takes `name`,
`virtual="true"`, `inherits`, `mixin`, `alpha`, `scale` and `file`, and
`<KeyValues>` and `<Scripts>` children. A script element has a body, a
`function="GlobalName"` attribute or a `method="Name"` attribute (see
[XML Templates](XMLTemplates.md)).

```xml
<Actor name="MyActorTemplate" virtual="true" scale="1.5">
    <Scripts>
        <OnLoad>self:SetAlpha(0.8)</OnLoad>
    </Scripts>
</Actor>
```

```lua
local actor = scene:CreateActor(nil, "MyActorTemplate")
```

## Scene templates

These templates give a scene the standard behaviour: an orbit camera and
actors laid out from scene data.

| Template | Behaviour |
|---|---|
| `NonInteractableModelSceneMixinTemplate` | Lays the scene out from scene data. The mouse does nothing. |
| `ModelSceneMixinTemplate` | The same, plus mouse control: drag with the left button to turn the camera, use the wheel to zoom. |
| `NoZoomModelSceneMixinTemplate` | Mouse control without zoom. |
| `PanningModelSceneMixinTemplate` | Mouse control, and the right button moves the camera target. |
| `NoCameraControlModelSceneMixinTemplate` | The mouse does not move the camera. |
| `StoreModelSceneMixinTemplate` | `ModelSceneMixinTemplate` with `allowOverlappedModels` set. |
| `ModelSceneActorTemplate` | The actor template the scene templates use. It scales a model to its scene data. |

`scene:TransitionToModelSceneID(modelSceneID, cameraTransitionType,
cameraModificationType [, forceEvenIfSame])` sets up the scene's camera
and actors from the scene data:

- `cameraTransitionType` is `CAMERA_TRANSITION_TYPE_IMMEDIATE` or
  `CAMERA_TRANSITION_TYPE_INTERPOLATION`.
- `cameraModificationType` is `CAMERA_MODIFICATION_TYPE_DISCARD` or
  `CAMERA_MODIFICATION_TYPE_MAINTAIN`.

`scene:GetActorByTag(tag)` then gives an actor by the tag the scene data
uses. `scene:GetActiveCamera()` gives the orbit camera.

```xml
<ModelScene name="MyMountPreview" inherits="ModelSceneMixinTemplate" parent="UIParent">
    <Size x="300" y="300"/>
    <Anchors><Anchor point="CENTER"/></Anchors>
</ModelScene>
```

```lua
MyMountPreview:TransitionToModelSceneID(4, CAMERA_TRANSITION_TYPE_IMMEDIATE,
    CAMERA_MODIFICATION_TYPE_DISCARD, true)
local mount = MyMountPreview:GetActorByTag("unwrapped")
mount:SetModelByCreatureDisplayID(2404)
```

`scene:AttachPlayerToMount(mountActor, animation, isSelfMount,
disablePlayerMountPreview [, spellVisualKitID [, usePlayerNativeForm]])`
shows your character on the mount, on the scene's `player-rider` actor,
with weapons sheathed and left off. With `isSelfMount` or
`disablePlayerMountPreview` it clears the rider instead.

```lua
MyMountPreview:AttachPlayerToMount(mount, 91, false, false)
```

The scene data covers these scenes:

| Scene | Use | Actor tags |
|---|---|---|
| 4 | A mount | `unwrapped` (the mount), `wrapped`, `player-rider` |
| 44 | A large mount, such as a Qiraji battle tank | `unwrapped`, `wrapped`, `player-rider` |
| 596 | A character | `player` and one tag for each race and gender, such as `orc` or `tauren-male` |

Each scene has one camera, tagged `primary`.

## `C_ModelInfo`

The scene data that the scene templates read.

| Function | Returns |
|---|---|
| `C_ModelInfo.GetModelSceneInfoByID(modelSceneID)` | `modelSceneType, modelCameraIDs, modelActorsIDs, flags`. The two ID lists are arrays. |
| `C_ModelInfo.GetModelSceneCameraInfoByID(modelSceneCameraID)` | `{ modelSceneCameraID, scriptTag, cameraType, target, yaw, pitch, roll, zoomDistance, minZoomDistance, maxZoomDistance, zoomedTargetOffset, zoomedYawOffset, zoomedPitchOffset, zoomedRollOffset, flags }`. `cameraType` is `"OrbitCamera"`; `flags` is `Enum.ModelSceneSetting`. |
| `C_ModelInfo.GetModelSceneActorInfoByID(modelActorID)` | `{ modelActorID, scriptTag, position, yaw, pitch, roll, normalizeScaleAggressiveness, useCenterForOriginX, useCenterForOriginY, useCenterForOriginZ, modelActorDisplayID }`. `normalizeScaleAggressiveness` and `modelActorDisplayID` can be `nil`. |
| `C_ModelInfo.GetModelSceneActorDisplayInfoByID(modelActorDisplayID)` | `{ animation, animationVariation, animSpeed, animationKitID, spellVisualKitID, alpha, scale }`. The two kit IDs can be `nil`. |
| `C_ModelInfo.AddActiveModelScene` / `AddActiveModelSceneActor` / `ClearActiveModelScene` / `ClearActiveModelSceneActor` | Nothing. They have no effect. |

An unknown ID returns nothing. A missing or non-number ID raises the
function's usage error. `target`, `zoomedTargetOffset` and `position`
are `Vector3D` objects.

- `Enum.ModelSceneSetting`: `AlignLightToOrbitDelta` (1).
- `Enum.UIModelSceneActorFlag`: `Deprecated1` (1), `UseCenterForOriginX`
  (2), `UseCenterForOriginY` (4), `UseCenterForOriginZ` (8).
- `Enum.ModelSceneType`, the `modelSceneType` values: `MountJournal` (0)
  to `AzeriteRewardGlow` (15). Scene 596 is `PartyPose` (12).
- `Enum.UIModelSceneFlags`, the scene `flags`: `SheatheWeapon` (1),
  `HideWeapon` (2), `Autodress` (4), `NoCameraSpin` (8).

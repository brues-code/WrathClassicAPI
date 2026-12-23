# Camera

## Field of view (`cameraFov`)

The CVar `cameraFov` sets the camera's field of view in degrees, from `50`
to `90` (default `90`). A value below `50` is set to `50`, and a value
above `90` is set to `90`. A change shows at once. The value is saved with
your settings.

```lua
SetCVar("cameraFov", 75)
```

## Indirect visibility (`cameraIndirectVisibility`)

When something comes between the camera and your character, the camera
moves in front of it. With `cameraIndirectVisibility` set to `1`, the
camera first looks for a clear view around the thing in the way. It tries
four points near your character: above, to the left, to the right, and low
down. If your character can be seen around the obstacle from the camera's
full distance, the camera stays at that distance. So a pole, a tree or a
doorframe does not pull the camera in.

- `cameraIndirectVisibility`: `0` (default) or `1`.
- `cameraIndirectOffset`: how far, in yards, the points above and to the
  sides are from your character (default `6`). The side points are also
  moved out by your character's scale.

The camera stays at full distance only when the clear view is more than
one yard longer than the shortened one. The point above is not used under
a ceiling.

```lua
SetCVar("cameraIndirectVisibility", 1)
```

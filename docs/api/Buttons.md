# Buttons

## `Button:SetEnabled([enabled])`

Enables the button when `enabled` is true, and disables it when `enabled` is
false, `nil` or missing. Any value other than `false` and `nil` counts as
true. This works on buttons and check buttons.

```lua
acceptButton:SetEnabled(GetMoney() >= cost)
nextPageButton:SetEnabled(page < numPages)
```

It does what `Enable` and `Disable` do: when the state changes, the button's
`OnEnable` or `OnDisable` script runs. A protected button obeys the same rules
as `Enable` and `Disable`: during combat, addon code cannot enable or disable
it, and the attempt raises `ADDON_ACTION_BLOCKED`.

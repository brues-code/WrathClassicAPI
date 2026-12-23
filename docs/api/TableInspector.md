# TableInspector

## `/tinspect [expression]`

`/tinspect` (or `/tableinspect`) opens a new table inspector window. With an
expression, the window shows the table that the expression gives:

```
/tinspect ChatTypeInfo
/tinspect PlayerFrame.healthbar
```

With no expression, or one that does not give a table, the window shows the
frame under the cursor, or `UIParent` when there is none. The rest of the
command runs as insecure code.

The window lists the fields of the table, grouped by type: child frames,
booleans, numbers, strings, tables, regions, functions and then other types.
A frame, texture or font string that the table holds is in the child frames
group. For a frame, the list also has its anchors at the top, and its child
frames and regions.

- To change a number, string or boolean, click its value, type the new value
  and press Enter. For a boolean, `1` or `true` (in any case) sets `true`,
  and any other text sets `false`.
- To inspect a table, frame or region in the list, click its value. Shift-click
  opens it in a new window.
- The arrow buttons go back and forward through the tables that the window
  showed. The button at the top left shows the frame's parent. The plus button
  opens a copy of the window.
- **Show** shows or hides the frame. **Highlight** puts a green box on the
  frame. **Dynamic Updates** reads the fields again on every frame. Editing a
  value turns it off.
- The box to the right of the check boxes shows only the lines whose key or
  value contains its text.
- Drag the title to move the window. A title that does not fit shows in full
  in a tooltip.

The `/fstack` tooltip opens the window `TableAttributeDisplay` with Ctrl. To
open it from code:

```lua
TableAttributeDisplay:InspectTable(MyAddonDB)
TableAttributeDisplay:Show()
```

## `DisplayTableInspectorWindow(table [, title [, callback]])`

Opens a new inspector window on `table` and returns the window. The title is
`title`, or `"Table Attributes"` for a table and `"Frame Attributes - "` and the
debug name for a frame. `callback` is called with no arguments each time the
window shows a table.

```lua
local window = DisplayTableInspectorWindow(MyAddonDB, "MyAddon settings")
window:SetDynamicUpdates(true)
```

The window's methods include `InspectTable(table [, title])`,
`SetDynamicUpdates(enabled)`, `NavigateBackward()`, `NavigateForward()` and
`OpenParentDisplay()`.

# ScrollingMessageFrame

## Message values

`smf:AddMessage(text, r, g, b, ...)` keeps every value after `b` with the
message: numbers, strings, booleans, tables and `nil` values, in their order.
The methods on this page give each message to your function as
`text, r, g, b, ...`, with those values at the end.

- `r`, `g` and `b` are the color that the frame shows for the message. After
  `UpdateColorByID` or `AdjustMessageColors` changes the color, they change
  too. The frame keeps each channel in steps of 1/255, so `0.5` comes back as
  `0.50196…`.
- A message that was added without a color gives the color of the frame's
  text.
- The chat frames add most lines as
  `AddMessage(text, r, g, b, chatTypeID, false, accessID, typeID)`, and system
  lines as `AddMessage(text, r, g, b, chatTypeID)`.

`AddMessage` also reads its usual `typeID`, `backFill`, `accessID` and
`extraData` from these values. `GetMessageInfo(index [, accessID])` returns
`text, accessID, typeID, extraData`.

```lua
ChatFrame1:AddMessage("hello", 1, 0.5, 0, 7, false, 0, 0, "myAddon")
ChatFrame1:TransformMessages(function(text, r, g, b, ...)
    return select(5, ...) == "myAddon"   -- the 5th value after b
end, function(text, r, g, b, ...)
    return text .. " (seen)", r, g, b, ...
end)
```

## `smf:TransformMessages(predicate, transformFunction)`

Changes the messages that `predicate` selects. The function calls
`predicate(text, r, g, b, ...)` for each message, from the oldest to the
newest. If `predicate` returns true, the function calls
`transformFunction(text, r, g, b, ...)`, and the message gets the values that
`transformFunction` returns, in the same order.

- The new `text`, `r`, `g`, `b` and values after `b` work as in `AddMessage`
  with a color. Without all three of `r`, `g` and `b`, the message takes the
  color of the frame's text. If `text` is not a string or a number, the
  message shows as an empty line.
- A changed message shows at full alpha, and fades again from the start.
- If one of the two functions gives an error for a message, the error goes to
  the error handler, and the message stays as it was.
- If one of the two functions adds, removes or clears messages, or calls
  `SetMaxLines`, the function stops at that message.
- The frame keeps its scroll position.
- If `predicate` or `transformFunction` is not a function, the function gives
  an error.

```lua
-- show the messages of chat type 7 in red
ChatFrame1:TransformMessages(function(text, r, g, b, chatTypeID)
    return chatTypeID == 7
end, function(text, r, g, b, ...)
    return text, 1, 0, 0, ...
end)
```

## `smf:RemoveMessagesByPredicate(predicate)`

Removes the messages that `predicate` selects. The function calls
`predicate(text, r, g, b, ...)` for each message, from the oldest to the
newest. If `predicate` returns true, the function removes the message. The
other messages keep their order.

- The function calls `predicate` for all messages before it removes any
  message. If `predicate` gives an error for a message, the error goes to the
  error handler, and the frame keeps that message.
- If `predicate` adds, removes or clears messages, or calls `SetMaxLines`, the
  function stops and removes no message.
- The frame keeps its scroll position, counted in lines from the newest
  message. If fewer messages remain, the frame shows the oldest message at the
  bottom.
- If `predicate` is not a function, the function gives an error.

```lua
-- remove the lines that mention "gold"
ChatFrame1:RemoveMessagesByPredicate(function(text)
    return text:find("gold", 1, true) ~= nil
end)
```

## `smf:BackFillMessage(text, [r, g, b,] ...)`

Adds a message as the oldest message of the frame. `AddMessage` adds the
newest message. `BackFillMessage` adds history behind the messages that the
frame already has: walk the history from the newest entry to the oldest, and
add each entry with this function. The messages that the frame already has do
not move.

- The function takes the same arguments as `AddMessage`, and keeps the values
  after `b` in the same way. An empty `text` adds nothing.
- If the frame has as many messages as `GetMaxLines()`, the function drops
  the message, because it is older than every message that the frame keeps.
- The frame shows the message when its lines reach the oldest message and
  there is room above them.
- If `text` is not a string or a number, the function gives an error.

```lua
for i = #history, 1, -1 do
    local entry = history[i]
    frame:BackFillMessage(entry.text, entry.r, entry.g, entry.b)
end
```

## `smf:AdjustMessageColors(transformFunction)`

Changes the color of messages. The function calls
`transformFunction(text, r, g, b, ...)` for each message, from the oldest to
the newest. If it returns `true, r, g, b`, the message takes that color.

- At least one of the returned `r`, `g` and `b` must be a number. A channel
  that is not a number takes that channel of the frame's text color.
- The message keeps its text, its values, and its place in the fade.
- An error in `transformFunction` stops the function and goes to the caller.
  The messages changed before the error keep their new color.
- If `transformFunction` is not a function, the function gives an error.

```lua
-- show red lines in blue
ChatFrame1:AdjustMessageColors(function(text, r, g, b)
    if r > 0.9 and g < 0.1 and b < 0.1 then
        return true, 0, 0, 1
    end
    return false
end)
```

## `smf:GetScrollOffset()` / `smf:GetMaxScrollRange()` / `smf:ScrollByAmount(amount)`

The scroll offset is the number of lines that the frame is scrolled away from
the newest message. When the frame is not scrolled, the offset is 0.

- `GetMaxScrollRange()` returns `GetNumMessages() - 1`, or 0 for an empty
  frame. At that offset, the oldest message is the bottom line.
- `ScrollByAmount(amount)` adds `amount` to the offset. A positive amount
  scrolls to older messages. The function stops where `ScrollUp()` and
  `ScrollDown()` stop: after the oldest message shows on the frame, the offset
  does not increase. As a result, the offset can stay less than
  `GetMaxScrollRange()`.
- `ScrollByAmount` also shows the faded lines again, also when the offset does
  not change.
- If `amount` is not a number, `ScrollByAmount` gives an error.

```lua
ChatFrame1:ScrollByAmount(3)      -- 3 lines up
ChatFrame1:GetScrollOffset()      -- 3
ChatFrame1:ScrollByAmount(-100)   -- back to the newest message
```

## `smf:GetNumVisibleLines()` / `smf:GetPagingScrollAmount()`

`GetNumVisibleLines()` returns the number of lines that the frame has room for
at its scroll position, the same value as `GetNumLinesDisplayed()`.
`GetPagingScrollAmount()` returns one line less than that, and at least 1: the
distance that a page scroll moves while one line stays on screen.

```lua
-- page up with the mouse wheel and Shift
frame:SetScript("OnMouseWheel", function(self, delta)
    if IsShiftKeyDown() then
        delta = delta * self:GetPagingScrollAmount()
    end
    self:ScrollByAmount(delta)
end)
```

## `smf:ResetAllFadeTimes()`

Shows the lines at full alpha, including lines that have faded out. Their fade
starts again from the beginning.

```lua
ChatFrame1:ResetAllFadeTimes()
```

## `smf:SetInsertMode(mode)`

The insert mode tells where the newest message shows. `mode` is one of these
values:

| Value | Newest message |
|---|---|
| `SCROLLING_MESSAGE_FRAME_INSERT_MODE_BOTTOM` (2), or `"BOTTOM"` | At the bottom, with older messages above it. The default. |
| `SCROLLING_MESSAGE_FRAME_INSERT_MODE_TOP` (1), or `"TOP"` | At the top, with older messages below it. |

The names can be in any case. `GetInsertMode()` returns `"TOP"` or
`"BOTTOM"`. Lines keep the mode they were made with, so set the mode before
the frame shows messages, or call `Clear()` after the change. Any other value
gives an error.

```lua
local f = CreateFrame("ScrollingMessageFrame", nil, UIParent)
f:SetInsertMode(SCROLLING_MESSAGE_FRAME_INSERT_MODE_TOP)
f:AddMessage("first")
f:AddMessage("second")   -- shows above "first"
```

## `smf:AddOnDisplayRefreshedCallback(callback)`

Adds a function that the frame calls as `callback(frame)` after it refreshes
the messages that it shows. The frame refreshes after a new message, a scroll,
a resize, a font change, a change of color or text, `ResetAllFadeTimes()`,
`Clear()` and `SetMaxLines()`.

- The callbacks run one time, in the next update of the frame, in the order
  that you added them. Many changes in one update give one run.
- A hidden frame runs its callbacks when it shows again.
- An error in one callback goes to the error handler, and the other callbacks
  still run.
- A change that a callback makes to the frame does not run the callbacks
  again.
- If `callback` is not a function, the method gives an error. You cannot
  remove a callback.

```lua
ChatFrame1:AddOnDisplayRefreshedCallback(function(frame)
    MyScrollLabel:SetText(frame:GetScrollOffset() .. " / " .. frame:GetMaxScrollRange())
end)
```

## `smf:SetOnScrollChangedCallback(callback)` / `smf:GetOnScrollChangedCallback()`

Sets the function that the frame calls as `callback(frame, offset)` each time
its scroll offset (`GetScrollOffset()`) changes. `offset` is the new offset.

- The frame calls the function at once, in the same call that changed the
  offset. A scroll of many lines (`PageUp()`, `ScrollByAmount()`) gives one
  call, with the final offset.
- A message added while the frame is scrolled up also changes the offset,
  because the frame keeps the same lines in view.
- An error in the function goes to the error handler.
- `SetOnScrollChangedCallback(nil)` removes the function.
  `GetOnScrollChangedCallback()` returns the function, or `nil`.
- If `callback` is not a function or `nil`, the method gives an error.

```lua
ChatFrame1:SetOnScrollChangedCallback(function(frame, offset)
    MyNewMessagesButton:SetShown(offset > 0)
end)
```

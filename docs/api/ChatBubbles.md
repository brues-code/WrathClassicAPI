# ChatBubbles

## `C_ChatBubbles.GetAllChatBubbles([includeForbidden])`

Returns an array of the chat-bubble frames currently shown in the world —
the speech balloons drawn over a unit's head when it speaks (`/say`,
`/yell`, monster text). Each entry is a real `Frame`, so frame methods
work on it directly. The spoken text lives in a `FontString` region of
the bubble, also stored as `bubble.String`. The bubble has no child
frames, so `bubble:GetChildren()` returns nothing. Read the text from
`bubble.String`, or walk `GetRegions()` for the first `FontString`:

```lua
for _, bubble in ipairs(C_ChatBubbles.GetAllChatBubbles()) do
    print(bubble.String:GetText())
end

for _, bubble in ipairs(C_ChatBubbles.GetAllChatBubbles()) do
    for _, region in ipairs({ bubble:GetRegions() }) do
        if region:GetObjectType() == "FontString" then
            print(region:GetText())
        end
    end
end
```

The result is empty when no bubble is active. A bubble whose owner has
despawned is removed on the engine's next update, so a just-orphaned
bubble can appear for one frame; filter on `bubble:IsShown()` if that
matters.

The bubbles are created by the engine in C++, not through `CreateFrame`,
so they have no name. The first time a bubble is returned it is given its
Lua wrapper on demand; every later call returns the same wrapper object,
so fields you set on a bubble persist across calls.

`includeForbidden` is accepted for signature compatibility and ignored —
every active bubble is returned.

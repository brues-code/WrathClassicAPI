# Group

You can belong to two groups at once. Your own group is the **home**
group. Inside a battleground or an arena you're also in that match's
group, the **instance** group, and your home group waits for you
outside. `groupType` picks which one to ask about:

| `groupType` | Asks about |
|---|---|
| *(none)* | `IsInGroup`: either group. `IsInRaid`: your instance group when you're in one, else your home group |
| `LE_PARTY_CATEGORY_HOME` (1) | Your home group |
| `LE_PARTY_CATEGORY_INSTANCE` (2) | Your battleground or arena group |

A Dungeon Finder group is a home group.

## `IsInGroup([groupType])`

Returns `true` if you're in a party or a raid.

```lua
if IsInGroup() then
    SendChatMessage("ready check", IsInRaid() and "RAID" or "PARTY")
end

if IsInGroup(LE_PARTY_CATEGORY_INSTANCE) then
    SendChatMessage("incoming", "BATTLEGROUND")
end
```

## `IsInRaid([groupType])`

Returns `true` if you're in a raid. A party returns `false`.

```lua
local channel = IsInRaid() and "RAID" or "PARTY"
```

With no `groupType`, it asks about the group you're playing in: inside an
arena party, it returns `false` even while your home raid waits outside.

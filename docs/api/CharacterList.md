# CharacterList

For login-screen code (GlueXML); not available in the world.

## `SaveCharacterOrder(translationTable)`

Saves the order of the character list for the current realm.

- `translationTable` — one entry for each character. Entry `i` is the
  index (as `GetCharacterInfo` takes it) of the character shown at
  position `i`.

Saves nothing unless the table has a valid index for every character.
The list on screen does not change: the order applies the next time the
character list loads, for example after **Change Realm** or after
leaving the world. From then on, `GetCharacterInfo(1)` is the first
character in the saved order, and `SelectCharacter`, `DeleteCharacter`
and `EnterWorld` use the same indices.

The last character that entered the world is selected when the list
loads, also after the order changes. Characters that are not in the
saved order, such as a new character, come after the saved ones.

The order is saved per realm in
`WTF\Account\<ACCOUNT>\character-list-order.txt`.

```lua
-- After a drag-to-reorder: translationTable[i] is the index shown at i.
SaveCharacterOrder(translationTable)
```

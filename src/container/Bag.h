// This file is part of WrathClassicAPI.
//
// WrathClassicAPI is free software: you can redistribute it and/or modify it under the terms
// of the GNU General Public License as published by the Free Software Foundation, either
// version 3 of the License, or (at your option) any later version.
//
// WrathClassicAPI is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
// PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// WrathClassicAPI. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <cstdint>

// A container's slots, as 3.3.5's bag scripts address them (their bagID
// encoder, 0x005D7380): backpack 0, bags 1..4, bank -1, bank bags 5..11,
// keyring -2.
namespace Container::Bag {

// A container: the slot list it lives in (the player's inventory manager, or a
// bag's own list), the linear index of its first slot there, its slot count,
// and the bag item itself (null for the player's own ranges).
struct View {
    const uint8_t *list = nullptr;
    int first = 0;
    int count = 0;
    const uint8_t *bag = nullptr;
};

// `bagID` as the engine's encoder resolves it. A bank bag resolves only while
// a banker is open; the main bank always. False for an ID it does not name, an
// empty bag slot, and before the player exists.
bool ViewFor(int bagID, View &out);

// Whether a banker's window is open.
bool BankerOpen();

// Whether `bagID` is the bank or one of its bags.
bool IsBank(int bagID);

// Whether 0-based `slot0` is one of `view`'s slots.
bool HasSlot(const View &view, uint32_t slot0);

// The slot's index in `view.list`: with ContainerGuid, how the engine's
// inventory calls name a slot.
inline uint32_t Linear(const View &view, uint32_t slot0) { return static_cast<uint32_t>(view.first) + slot0; }

// The GUID of the container that owns `view.list`: the player's for the
// backpack, bank and keyring, the bag's own otherwise.
uint64_t ContainerGuid(const View &view);

// The GUID in 0-based slot `slot0`, 0 when the slot is empty or out of range.
uint64_t SlotGuid(const View &view, uint32_t slot0);

// The item in 0-based slot `slot0`, null when the slot is empty or out of range.
const uint8_t *ItemAt(const View &view, uint32_t slot0);

// The item in `bagID`'s 0-based slot `slot0`, null for none.
const uint8_t *ItemAt(int bagID, uint32_t slot0);

// Empty slots in `view`.
int CountFree(const View &view);

// The bag's family (CGItem_C::GetBagFamily), 0 for the player's own ranges.
uint32_t Family(const View &view);

// 3.80.2's BagIndex argument (FUN_140BEC680): an int32, with the same range
// error as Game::Lua::Arg::Int32.
int BagArg(void *L, int arg, const char *usage);

// The item at the (containerIndex, slotIndex) arguments 1 and 2, read by
// 3.80.2's BagIndex and luaIndex readers, which raise `usage`. Null for none.
const uint8_t *ItemArg(void *L, const char *usage);

} // namespace Container::Bag

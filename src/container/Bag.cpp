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

#include "container/Bag.h"

#include "Offsets.h"
#include "lua/Arg.h"
#include "object/Object.h"
#include "unit/Player.h"

namespace Container::Bag {

namespace {

using BagGuid_t = uint64_t(__cdecl *)(uint32_t bagIndex0);
using GetContainer_t = const uint8_t *(__thiscall *)(const uint8_t *bag);
using GetItemBySlot_t = const uint8_t *(__thiscall *)(const uint8_t *list, int slot);
using BagCount_t = uint32_t(__thiscall *)(const uint8_t *bag);

uint32_t ListCount(const uint8_t *list) { return Object::Read<uint32_t>(list, Offsets::OFF_INVMGR_SLOT_COUNT); }

bool PlayerRange(int first, int last, View &out) {
    auto *player = static_cast<const uint8_t *>(Unit::LocalPlayer());
    if (player == nullptr)
        return false;
    out = {player + Offsets::OFF_PLAYER_INVENTORY_MANAGER, first, last - first + 1, nullptr};
    return true;
}

} // namespace

bool ViewFor(int bagID, View &out) {
    switch (bagID) {
    case Offsets::BAG_INDEX_BACKPACK:
        return PlayerRange(Offsets::INVMGR_BACKPACK_FIRST_SLOT, Offsets::INVMGR_BACKPACK_LAST_SLOT, out);
    case Offsets::BAG_INDEX_BANK:
        return PlayerRange(Offsets::INVMGR_BANK_MAIN_FIRST_SLOT, Offsets::INVMGR_BANK_MAIN_LAST_SLOT, out);
    case Offsets::BAG_INDEX_KEYRING:
        return PlayerRange(Offsets::INVMGR_KEYRING_FIRST_SLOT, Offsets::INVMGR_KEYRING_LAST_SLOT, out);
    default:
        break;
    }
    if (bagID < 1 || bagID > Offsets::LAST_BANK_BAG_ID || Unit::LocalPlayer() == nullptr)
        return false;
    const uint64_t guid =
        reinterpret_cast<BagGuid_t>(Offsets::FUN_CONTAINER_BAG_GUID)(static_cast<uint32_t>(bagID - 1));
    auto *bag = static_cast<const uint8_t *>(Object::ByGuid(guid, Offsets::OBJ_FLAGS_CONTAINER));
    if (bag == nullptr)
        return false;
    const uint8_t *list = Object::Virtual<GetContainer_t>(bag, Offsets::VTBL_ITEM_GET_CONTAINER)(bag);
    if (list == nullptr)
        return false;
    out = {list, 0, static_cast<int>(ListCount(list)), bag};
    return true;
}

bool BankerOpen() {
    return Object::ReadGlobal<uint64_t>(Offsets::VAR_BANKER_GUID) != 0;
}

bool IsBank(int bagID) { return bagID == Offsets::BAG_INDEX_BANK || bagID >= Offsets::FIRST_BANK_BAG_ID; }

bool HasSlot(const View &view, uint32_t slot0) {
    return slot0 < static_cast<uint32_t>(view.count) && Linear(view, slot0) < ListCount(view.list);
}

uint64_t ContainerGuid(const View &view) { return Object::Read<uint64_t>(view.list, Offsets::OFF_INVMGR_OWNER_GUID); }

uint64_t SlotGuid(const View &view, uint32_t slot0) {
    if (!HasSlot(view, slot0))
        return 0;
    auto *guids = Object::Read<const uint64_t *>(view.list, Offsets::OFF_INVMGR_GUID_ARRAY);
    return guids != nullptr ? guids[Linear(view, slot0)] : 0;
}

const uint8_t *ItemAt(const View &view, uint32_t slot0) {
    if (!HasSlot(view, slot0))
        return nullptr;
    return reinterpret_cast<GetItemBySlot_t>(Offsets::FUN_ITEMMGR_GET_ITEM_BY_SLOT)(
        view.list, static_cast<int>(Linear(view, slot0)));
}

const uint8_t *ItemAt(int bagID, uint32_t slot0) {
    View view;
    return ViewFor(bagID, view) ? ItemAt(view, slot0) : nullptr;
}

int CountFree(const View &view) {
    if (view.bag != nullptr)
        return static_cast<int>(reinterpret_cast<BagCount_t>(Offsets::FUN_CONTAINER_GET_FREE_SLOTS)(view.bag));
    int free = 0;
    for (int i = 0; i < view.count; ++i) {
        if (SlotGuid(view, static_cast<uint32_t>(i)) == 0)
            ++free;
    }
    return free;
}

uint32_t Family(const View &view) {
    return view.bag != nullptr ? reinterpret_cast<BagCount_t>(Offsets::FUN_ITEM_GET_BAG_FAMILY)(view.bag) : 0;
}

int BagArg(void *L, int arg, const char *usage) {
    int32_t bagID = 0;
    Game::Lua::Arg::Int32(L, arg, usage, bagID);
    return bagID;
}

const uint8_t *ItemArg(void *L, const char *usage) {
    const int bagID = BagArg(L, 1, usage);
    uint32_t slot0 = 0;
    Game::Lua::Arg::Index(L, 2, usage, slot0);
    return ItemAt(bagID, slot0);
}

} // namespace Container::Bag

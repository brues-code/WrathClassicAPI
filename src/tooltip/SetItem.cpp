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

// GameTooltip:SetItemByID, SetInventoryItemByID and SetItemByGUID, on
// CGTooltip::SetItem (FUN_TOOLTIP_SET_ITEM) as the engine's own Set* scripts
// call it.
//
// SetItemByID(itemID) and SetInventoryItemByID(itemID), as 3.80.2 has them
// (WowClassicGM-China.exe FUN_141B4B260 / FUN_141B445C0):
//   - The ID must be a number (lua_isnumber), else "Usage: %s:SetItemByID(ID)"
//     (the tooltip's name) or "Usage: SetInventoryItemByID(itemID)"; it is
//     read as x64 lua_tointeger reads it.
//   - SetItemByID fills the tooltip with the item by ID, as SetAction does for
//     an item action with no copy carried.
//   - SetInventoryItemByID fills it with the first copy the player carries
//     (FUN_1415BFCF0's default search: the backpack, each bag slot and then
//     its contents, the keyring, then the equipped slots; no bank), with that
//     copy's cooldown and charges as SetBagItem gives them (FUN_141B43E90).
//     It returns nil, leaving the tooltip alone, when there is no copy.
//   - Both return SetItem's result as a boolean: whether the tooltip needs
//     updates, which SetBagItem returns as hasCooldown.
//
// SetItemByGUID(itemGUID) is not in 3.80.2; modern clients run it through
// TooltipDataHandlerMixin:ProcessInfo with C_TooltipInfo.GetItemByGUID: the
// loaded item with that GUID, as SetInventoryItemByID fills it, and true; or,
// when no loaded item has the GUID, the tooltip hidden and false. A GUID that
// is not a string is "Usage: %s:SetItemByGUID(itemGUID)", in its siblings' form.

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "item/ID.h"
#include "lua/Arg.h"
#include "tooltip/Methods.h"
#include "ui/FrameObject.h"
#include "unit/Player.h"

#include <cstdint>
#include <iterator>

namespace Tooltip::SetItem {

namespace {

template <typename T> T &At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
}

using SetItem_t = int(__thiscall *)(void *tooltip, int itemID, const uint64_t *requester, const uint64_t *itemGuid,
                                    int nameOnly, int compare, int useLinkInfo, int append, uint64_t owner,
                                    int socketPreview, void *stream, int hideCharges, const void *link,
                                    int minimumLevel, int skipLock, int skipSellPrice);
using ItemCall_t = int(__thiscall *)(const void *item);
using GetItemCooldown_t = bool(__cdecl *)(const void *item, int *duration, uint32_t *start, uint32_t *enable);
using Clear_t = void(__thiscall *)(void *info);
using AsyncTime_t = uint32_t(__cdecl *)();
using FindItemOfType_t = const uint8_t *(__thiscall *)(void *bag, int itemID, uint32_t flags);
using Hide_t = int(__thiscall *)(void *frame);

// The places FUN_1415BFCF0 searches by default.
constexpr uint32_t kCarried = Offsets::BAG_SEARCH_EQUIPMENT | Offsets::BAG_SEARCH_BAGS | Offsets::BAG_SEARCH_KEYRING;

void *Self(void *L) {
    return UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_TOOLTIP_OBJECT_TYPE));
}

int Show(void *tooltip, int itemID, uint64_t guid, bool useLinkInfo) {
    return reinterpret_cast<SetItem_t>(Offsets::FUN_TOOLTIP_SET_ITEM)(tooltip, itemID, &guid, &guid, 0, 0,
                                                                      useLinkInfo ? 1 : 0, 0, 0, 0, nullptr, 0,
                                                                      nullptr, 0, 0, 0);
}

// The tooltip of an item copy, with its running cooldown and its charges.
int ShowCopy(void *tooltip, const uint8_t *item) {
    const auto charges = reinterpret_cast<ItemCall_t>(Offsets::FUN_ITEM_GET_SPELL_CHARGES);
    bool useLinkInfo = false;
    if (reinterpret_cast<ItemCall_t>(Offsets::FUN_ITEM_GET_USABLE_SPELL_CHARGES)(item) == 0 || charges(item) != 0) {
        int duration = 0;
        uint32_t start = 0;
        uint32_t enable = 0;
        reinterpret_cast<GetItemCooldown_t>(Offsets::FUN_SPELL_GET_ITEM_COOLDOWN)(item, &duration, &start, &enable);
        if (enable != 0 && duration != 0 && start != 0) {
            void *info = static_cast<uint8_t *>(tooltip) + Offsets::OFF_TOOLTIP_ITEM_LINK_INFO;
            reinterpret_cast<Clear_t>(Offsets::FUN_ITEM_LINK_INFO_CLEAR)(info);
            At<uint32_t>(info, Offsets::OFF_ITEM_LINK_INFO_COOLDOWN) =
                start + static_cast<uint32_t>(duration) - reinterpret_cast<AsyncTime_t>(Offsets::FUN_OS_GET_ASYNC_TIME_MS)();
            At<int>(info, Offsets::OFF_ITEM_LINK_INFO_SPELL_CHARGES) = charges(item);
            useLinkInfo = true;
        }
    }
    return Show(tooltip, Item::ID::FromCGItem(item), Item::ID::GuidOf(item), useLinkInfo);
}

// lua_isnumber, then the ID as x64 lua_tointeger reads it.
bool ReadID(void *L, int &id) {
    if (Game::Lua::IsNumber(L, 2) == 0)
        return false;
    id = static_cast<int>(Game::Lua::Arg::ToInteger64(Game::Lua::ToNumber(L, 2)));
    return true;
}

// `format`'s usage error with the tooltip's name in place of %s.
int Usage(void *L, const void *tooltip, const char *format) {
    using GetName_t = const char *(__thiscall *)(const void *object);
    const char *name = At<GetName_t>(At<const void *>(tooltip, 0), Offsets::VTBL_SCRIPTOBJECT_GET_NAME)(tooltip);
    Game::Lua::Error(L, format, name != nullptr ? name : "<unnamed>");
    return 0;
}

int __cdecl Script_SetItemByID(void *L) {
    void *tooltip = Self(L);
    if (tooltip == nullptr)
        return 0;
    int id = 0;
    if (!ReadID(L, id))
        return Usage(L, tooltip, "Usage: %s:SetItemByID(ID)");
    Game::Lua::PushBool(L, Show(tooltip, id, 0, false) != 0);
    return 1;
}

int __cdecl Script_SetInventoryItemByID(void *L) {
    void *tooltip = Self(L);
    if (tooltip == nullptr)
        return 0;
    int id = 0;
    if (!ReadID(L, id)) {
        Game::Lua::Error(L, "Usage: SetInventoryItemByID(itemID)");
        return 0;
    }
    auto *player = static_cast<uint8_t *>(Unit::LocalPlayer());
    const uint8_t *item = player == nullptr ? nullptr
                                            : reinterpret_cast<FindItemOfType_t>(Offsets::FUN_BAG_FIND_ITEM_OF_TYPE)(
                                                  player + Offsets::OFF_PLAYER_INVENTORY_MANAGER, id, kCarried);
    if (item == nullptr) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Game::Lua::PushBool(L, ShowCopy(tooltip, item) != 0);
    return 1;
}

int __cdecl Script_SetItemByGUID(void *L) {
    void *tooltip = Self(L);
    if (tooltip == nullptr)
        return 0;
    if (Game::Lua::IsString(L, 2) == 0)
        return Usage(L, tooltip, "Usage: %s:SetItemByGUID(itemGUID)");
    const Guid::Pair guid = Guid::Parse(Game::Lua::ToString(L, 2));
    const auto *item =
        guid.valid() ? static_cast<const uint8_t *>(Guid::ResolveObject(guid, Offsets::OBJ_FLAGS_ITEM_ONLY)) : nullptr;
    if (item == nullptr) {
        reinterpret_cast<Hide_t>(Offsets::FUN_SIMPLEFRAME_HIDE)(tooltip);
        Game::Lua::PushBool(L, false);
        return 1;
    }
    ShowCopy(tooltip, item);
    Game::Lua::PushBool(L, true);
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetItemByID", &Script_SetItemByID},
    {"SetInventoryItemByID", &Script_SetInventoryItemByID},
    {"SetItemByGUID", &Script_SetItemByGUID},
};

const Tooltip::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

} // namespace

} // namespace Tooltip::SetItem

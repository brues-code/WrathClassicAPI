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

#include "container/Action.h"

#include "Offsets.h"
#include "item/ID.h"
#include "net/Packet.h"
#include "object/Object.h"

namespace Container::Action {

namespace {

using CanRepair_t = int(__cdecl *)();
using RepairCost_t = int32_t(__cdecl *)(const uint8_t *item);
using GetMoney_t = uint32_t(__thiscall *)(void *player);
using DisplayError_t = void(__cdecl *)(int code, ...);
using PlaySoundByName_t = int(__cdecl *)(const char *name, const void *position, void *object, void *properties);

} // namespace

bool HasControl(const void *player) {
    if (Object::ReadGlobal<uint32_t>(Offsets::VAR_PLAYER_HAS_CONTROL) != 0)
        return true;
    const uint8_t *fields = Object::UnitFields(player);
    return fields != nullptr &&
           (Object::Read<uint32_t>(fields, Offsets::OFF_UNIT_FIELD_FLAGS) & Offsets::UNIT_FLAG_TAXI_FLIGHT) != 0;
}

bool Repair(void *player, const uint8_t *item) {
    if (Object::ReadGlobal<int32_t>(Offsets::VAR_CURSOR_MODE) != Offsets::CURSOR_MODE_REPAIR ||
        reinterpret_cast<CanRepair_t>(Offsets::FUN_MERCHANT_CAN_REPAIR)() == 0)
        return false;
    const auto cost =
        static_cast<uint32_t>(reinterpret_cast<RepairCost_t>(Offsets::FUN_MERCHANT_GET_REPAIR_COST)(item));
    if (cost > reinterpret_cast<GetMoney_t>(Offsets::FUN_PLAYER_GET_MONEY)(player)) {
        reinterpret_cast<DisplayError_t>(Offsets::FUN_DISPLAY_ERROR)(Offsets::ERR_NOT_ENOUGH_MONEY);
        return true;
    }
    reinterpret_cast<PlaySoundByName_t>(Offsets::FUN_SI2_PLAY_SOUND_BY_NAME)("ITEM_REPAIR", nullptr, nullptr,
                                                                          nullptr);
    Net::Packet::Writer(Offsets::CMSG_REPAIR_ITEM)
        .U64(Object::ReadGlobal<uint64_t>(Offsets::VAR_MERCHANT_GUID))
        .U64(Item::ID::GuidOf(item))
        .U8(0)
        .Send();
    return true;
}

} // namespace Container::Action

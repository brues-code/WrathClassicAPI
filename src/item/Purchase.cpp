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

#include "item/Purchase.h"

#include "item/ID.h"
#include "object/Object.h"
#include "unit/Player.h"

namespace Item::Purchase {

namespace {

using HasEnchantments_t = bool(__thiscall *)(const void *item);
using PlayedTime_t = int(__thiscall *)(void *player);

} // namespace

const Cost *Refundable(const uint8_t *item, int *secondsLeft) {
    void *player = Unit::LocalPlayer();
    if (item == nullptr || player == nullptr)
        return nullptr;
    auto *cost = Object::Read<const Cost *>(item, Offsets::OFF_ITEM_PURCHASE_DATA);
    if (cost == nullptr || Item::ID::GuidOf(item) == Object::ReadGlobal<uint64_t>(Offsets::VAR_LOOT_OBJECT_GUID) ||
        reinterpret_cast<HasEnchantments_t>(Offsets::FUN_ITEM_HAS_ENCHANTMENTS)(item))
        return nullptr;
    const int left = cost->playedTime - reinterpret_cast<PlayedTime_t>(Offsets::FUN_PLAYER_GET_PLAYED_TIME)(player) +
                     Offsets::ITEM_REFUND_PERIOD_SECONDS;
    if (left <= 0)
        return nullptr;
    if (secondsLeft != nullptr)
        *secondsLeft = left;
    return cost;
}

} // namespace Item::Purchase

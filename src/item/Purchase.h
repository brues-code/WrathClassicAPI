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

#include "Offsets.h"

#include <cstddef>
#include <cstdint>

// What a held item cost, while it can still be sold back for a refund.
namespace Item::Purchase {

// CGItem_C::m_itemPurchaseData: the item's price, as the merchant charged it.
struct Cost {
    int32_t money;
    int32_t honorPoints;
    int32_t arenaPoints;
    int32_t itemID[Offsets::ITEM_PURCHASE_ITEMS];
    int32_t itemCount[Offsets::ITEM_PURCHASE_ITEMS];
    int32_t reserved;
    int32_t playedTime; // the player's played seconds at the purchase
};
static_assert(offsetof(Cost, honorPoints) == Offsets::OFF_ITEM_PURCHASE_HONOR);
static_assert(offsetof(Cost, arenaPoints) == Offsets::OFF_ITEM_PURCHASE_ARENA);
static_assert(offsetof(Cost, itemID) == Offsets::OFF_ITEM_PURCHASE_ITEM_ID);
static_assert(offsetof(Cost, itemCount) == Offsets::OFF_ITEM_PURCHASE_ITEM_COUNT);
static_assert(offsetof(Cost, playedTime) == Offsets::OFF_ITEM_PURCHASE_PLAYED_TIME);

// The item's cost while it can be refunded, by 3.3.5's rule
// (Script_GetContainerItemPurchaseInfo, 0x005D8D80): it was bought with a
// refund, has no enchantment, is not the object being looted, and its 2-hour
// window (in played time) is open. `secondsLeft`, when given, gets what is
// left of the window. Null otherwise, and for a null item.
const Cost *Refundable(const uint8_t *item, int *secondsLeft = nullptr);

} // namespace Item::Purchase

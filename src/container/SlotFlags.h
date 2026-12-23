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

namespace Container::SlotFlags {

// Enum.BagSlotFlags bits.
constexpr uint32_t DISABLE_AUTO_SORT = 0x1;
constexpr uint32_t CLASS_EQUIPMENT = 0x2;
constexpr uint32_t CLASS_CONSUMABLES = 0x4;
constexpr uint32_t CLASS_PROFESSION_GOODS = 0x8;
constexpr uint32_t CLASS_JUNK = 0x10;
constexpr uint32_t CLASS_QUEST_ITEMS = 0x20;
constexpr uint32_t CLASS_REAGENTS = 0x80;

// The item classes a bag can be assigned.
constexpr uint32_t CLASSES = CLASS_EQUIPMENT | CLASS_CONSUMABLES | CLASS_PROFESSION_GOODS | CLASS_JUNK |
                             CLASS_QUEST_ITEMS | CLASS_REAGENTS;

// The flags of the slot that holds container `bagID`: an equipped bag (1-4)
// or a bank bag (5-11). 0 for every other ID.
uint32_t Of(int bagID);

} // namespace Container::SlotFlags

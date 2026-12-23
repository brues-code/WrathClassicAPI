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

#include <cstddef>
#include <cstdint>

// What a held item (a CGItem_C) says about itself, beyond its item record.
namespace Item::Instance {

// The item's icon texture, as Script_GetContainerItemInfo (0x005D7A90) builds
// it: StringLookups' icon directory, then the icon of its Item.dbc display.
void IconPath(const uint8_t *item, char *out, size_t size);

// The item's name, with its random suffix ("… of the Bear"), from `record`, the
// item's cached record. "" for a null record. A wrapped item has no suffix.
void Name(const uint8_t *item, const uint8_t *record, char *out, size_t size);

// Soulbound (CGItem_C::IsSoulbound), or bound to the account: an heirloom,
// while its record is cached.
bool IsBound(const uint8_t *item);

// Locked by a move, trade or mail still in flight (the client's own flag).
bool IsLocked(const uint8_t *item);

// The charges left on the item's use (CGItem_C::GetCurrentSpellCharges): the
// tooltip's "N Charges". Below 0 when the item goes with its last charge.
int SpellCharges(const uint8_t *item);

// The charges the item's use starts with (CGItem_C::GetUsableSpellCharges);
// 0 when it has no charges.
int UsableSpellCharges(const uint8_t *item);

} // namespace Item::Instance

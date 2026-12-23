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

#include "item/Instance.h"

#include "Offsets.h"
#include "cache/Cache.h"
#include "item/Dbc.h"
#include "item/ID.h"
#include "object/Object.h"

#include <cstdio>

namespace Item::Instance {

namespace {

using IconName_t = const char *(__thiscall *)(const uint8_t *item);
using BuildName_t = const char *(__cdecl *)(char *out, int outSize, uint32_t itemID, int suffixID);
using IsSoulbound_t = bool(__thiscall *)(const uint8_t *item);

// A held item's ITEM_FIELD_* value (relative to the item's field block).
uint32_t Field(const uint8_t *item, int offset) {
    return Object::Read<uint32_t>(Object::Read<const uint8_t *>(item, Offsets::OFF_ITEM_FIELD_BLOCK), offset);
}

const char *EmptyIfNull(const char *s) { return s != nullptr ? s : ""; }

} // namespace

void IconPath(const uint8_t *item, char *out, size_t size) {
    Item::Dbc::IconTexture(reinterpret_cast<IconName_t>(Offsets::FUN_ITEM_ICON_NAME)(item), out, size);
}

void Name(const uint8_t *item, const uint8_t *record, char *out, size_t size) {
    out[0] = '\0';
    if (record == nullptr)
        return;
    // CGItem_C::GetName's rule: a wrapped item shows the wrapping, not a suffix.
    const int suffix = (Field(item, Offsets::OFF_ITEM_FIELD_FLAGS) & Offsets::ITEM_FIELD_FLAG_WRAPPED) != 0
                           ? 0
                           : static_cast<int>(Field(item, Offsets::OFF_ITEM_FIELD_RANDOM_PROPERTIES_ID));
    if (suffix != 0) {
        reinterpret_cast<BuildName_t>(Offsets::FUN_ITEM_BUILD_NAME_FROM_ID)(
            out, static_cast<int>(size), static_cast<uint32_t>(Item::ID::FromCGItem(item)), suffix);
        if (out[0] != '\0')
            return;
    }
    std::snprintf(out, size, "%s", EmptyIfNull(Object::Read<const char *>(record, Offsets::OFF_ITEMSTATS_NAME)));
}

bool IsBound(const uint8_t *item) {
    if (reinterpret_cast<IsSoulbound_t>(Offsets::FUN_ITEM_IS_SOULBOUND)(item))
        return true;
    const int itemID = Item::ID::FromCGItem(item);
    const uint8_t *record = itemID > 0 ? Cache::Record(Cache::KIND_ITEM, static_cast<uint32_t>(itemID)) : nullptr;
    return record != nullptr &&
           (Object::Read<uint32_t>(record, Offsets::OFF_ITEMSTATS_FLAGS) & Offsets::ITEM_PROTO_FLAG_ACCOUNT_BOUND) != 0;
}

bool IsLocked(const uint8_t *item) {
    return (Object::Read<uint32_t>(item, Offsets::OFF_ITEM_CLIENT_FLAGS) & Offsets::ITEM_CLIENT_FLAG_LOCKED) != 0;
}

int SpellCharges(const uint8_t *item) {
    using Charges_t = int(__thiscall *)(const uint8_t *item);
    return reinterpret_cast<Charges_t>(Offsets::FUN_ITEM_GET_SPELL_CHARGES)(item);
}

int UsableSpellCharges(const uint8_t *item) {
    using Charges_t = int(__thiscall *)(const uint8_t *item);
    return reinterpret_cast<Charges_t>(Offsets::FUN_ITEM_GET_USABLE_SPELL_CHARGES)(item);
}

} // namespace Item::Instance

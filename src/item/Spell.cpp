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

// `C_Item.GetItemSpell(itemInfo)` — namespaced version of the stock
// `GetItemSpell` global that returns the modern `(name, spellID)`
// shape rather than 3.3.5's `(name, rank)`. The stock global is
// left untouched. Returns nothing for an item with no use spell, or one
// whose data isn't cached yet (the query is started, as GetItemInfo does).

#include "Game.h"
#include "Offsets.h"
#include "item/Arg.h"
#include "item/Data.h"
#include "spell/Lookup.h"

#include <cstdint>

namespace Item::Spell {

namespace {

using GetOnUseSpellID_t = uint32_t(__cdecl *)(uint32_t itemID);

uint32_t ResolveOnUseSpellID(uint32_t itemID) {
    if (itemID == 0)
        return 0;
    auto fn = reinterpret_cast<GetOnUseSpellID_t>(
        static_cast<uintptr_t>(Offsets::FUN_ITEM_GET_ONUSE_SPELL));
    return fn(itemID);
}

int __cdecl Script_GetItemSpell(void *L) {
    const int itemID =
        Item::Arg::Require(L, 1, "Usage: local spellName, spellID = C_Item.GetItemSpell(itemInfo)")
            .itemID;
    if (itemID <= 0)
        return 0;
    const uint32_t spellID = ResolveOnUseSpellID(static_cast<uint32_t>(itemID));
    if (spellID == 0) {
        Item::Data::WarmCache(static_cast<uint32_t>(itemID));
        return 0;
    }
    const char *name = ::Spell::Lookup::NameForSpell(spellID);
    Game::Lua::PushString(L, name);
    Game::Lua::PushNumber(L, static_cast<double>(spellID));
    return 2;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "GetItemSpell",
                                     &Script_GetItemSpell);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

// Public — exposed so Container::Hearthstone can do spellID
// matching without re-inventing the engine call.
uint32_t OnUseSpellIDForItem(uint32_t itemID) {
    return ResolveOnUseSpellID(itemID);
}

uint32_t UseSpellID(uint32_t itemID) {
    using FindUseEnchant_t = const void *(__cdecl *)(uint32_t itemID);
    using EnchantmentSpell_t = uint32_t(__thiscall *)(const void *item, int effect);
    if (itemID == 0)
        return 0;
    const void *item = reinterpret_cast<FindUseEnchant_t>(Offsets::FUN_ITEM_FIND_USE_ENCHANT)(itemID);
    if (item != nullptr)
        return reinterpret_cast<EnchantmentSpell_t>(Offsets::FUN_ITEM_GET_ENCHANTMENT_SPELL)(item, 0);
    return ResolveOnUseSpellID(itemID);
}

} // namespace Item::Spell

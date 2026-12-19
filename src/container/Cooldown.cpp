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

// Item cooldowns, as 3.80.2's C_Container has them (WowClassicGM-China.exe
// 3.80.2.69496), with 3.3.5's rules. Both answer startTime, duration (seconds,
// on GetTime's clock) and enable (1, or 0 while the cooldown waits on an
// event); 0, 0, 0 when there is none.
//
//   GetContainerItemCooldown(containerIndex, slotIndex)
//                         (FUN_140BE7D50; 3.3.5 0x005D7D90) the cooldown of the
//                         item's spell. An item whose charges have run out has
//                         none, and neither does an empty slot.
//   GetItemCooldown(itemID)
//                         (FUN_140BE9BF0; 3.3.5 0x00510FC0) the cooldown of an
//                         equipped item of that ID with an on-use enchant, else
//                         of the item's own spell. 3.80.2 asks any carried item
//                         of that ID and answers nothing for one whose charges
//                         have run out.

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "lua/Arg.h"

#include <cstdint>

namespace Container::Cooldown {

namespace {

using Charges_t = int(__thiscall *)(const uint8_t *item);
using ItemCooldown_t = bool(__cdecl *)(const void *item, uint32_t *duration, uint32_t *start, uint32_t *enable);
using ItemIDCooldown_t = bool(__cdecl *)(int itemID, uint32_t *duration, uint32_t *start, uint32_t *enable);
using FindUseEnchant_t = const void *(__cdecl *)(int itemID);

struct Times {
    uint32_t duration = 0;
    uint32_t start = 0;
    uint32_t enable = 0;
};

int Push(void *L, const Times &t) {
    Game::Lua::PushNumber(L, static_cast<double>(t.start) * 0.001);
    Game::Lua::PushNumber(L, static_cast<double>(t.duration) * 0.001);
    Game::Lua::PushNumber(L, static_cast<double>(t.enable));
    return 3;
}

int __cdecl Script_GetContainerItemCooldown(void *L) {
    const uint8_t *item = Bag::ItemArg(L, "Usage: local startTime, duration, enable = "
                                          "C_Container.GetContainerItemCooldown(containerIndex, slotIndex)");
    Times t;
    if (item != nullptr &&
        !(reinterpret_cast<Charges_t>(Offsets::FUN_ITEM_GET_USABLE_SPELL_CHARGES)(item) > 0 &&
          reinterpret_cast<Charges_t>(Offsets::FUN_ITEM_GET_SPELL_CHARGES)(item) == 0))
        reinterpret_cast<ItemCooldown_t>(Offsets::FUN_SPELL_GET_ITEM_COOLDOWN)(item, &t.duration, &t.start, &t.enable);
    return Push(L, t);
}

int __cdecl Script_GetItemCooldown(void *L) {
    int32_t itemID = 0;
    Game::Lua::Arg::Int32(L, 1, "Usage: local startTime, duration, enable = C_Container.GetItemCooldown(itemID)",
                          itemID);
    Times t;
    if (itemID != 0) {
        if (const void *item = reinterpret_cast<FindUseEnchant_t>(Offsets::FUN_ITEM_FIND_USE_ENCHANT)(itemID))
            reinterpret_cast<ItemCooldown_t>(Offsets::FUN_SPELL_GET_ITEM_COOLDOWN)(item, &t.duration, &t.start,
                                                                                   &t.enable);
        else
            reinterpret_cast<ItemIDCooldown_t>(Offsets::FUN_SPELL_GET_ITEM_ID_COOLDOWN)(itemID, &t.duration, &t.start,
                                                                                       &t.enable);
    }
    return Push(L, t);
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "GetContainerItemCooldown", &Script_GetContainerItemCooldown);
    Game::Lua::RegisterTableFunction("C_Container", "GetItemCooldown", &Script_GetItemCooldown);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::Cooldown

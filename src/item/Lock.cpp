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

// C_Item.LockItem, LockItemByGUID, UnlockItem and UnlockItemByGUID, as 3.80.2
// has them (WowClassicGM-China.exe 3.80.2.69496, FUN_140ce9b40 /
// FUN_140ce9bf0 / FUN_140cea370 / FUN_140cea420): the item at an itemLocation,
// or with an itemGUID, is locked or unlocked on this client. Both run the
// engine's CGGameUI::LockItem / UnlockItem, which the client's own moves,
// trades and mail use: the item greys out as C_Item.IsLocked and
// GetContainerItemInfo report it, ITEM_LOCK_CHANGED fires, and the action
// bars refresh their usable state.
//
// 3.80.2 keeps a lock per reason (2 for these calls), so a script's unlock
// leaves the client's own locks alone. This client has one lock bit: an
// unlock clears it whoever set it, and the client's own unlock clears a
// script's lock.
//
// The location must hold an item (else the usage error); a GUID that names no
// item the client has loaded changes nothing.

#include "item/Lock.h"

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "item/ID.h"
#include "item/Location.h"
#include "lua/Arg.h"

#include <cstdint>

namespace Item::Lock {

void Set(uint64_t guid, bool locked) {
    using LockItem_t = void(__cdecl *)(uint64_t item);
    reinterpret_cast<LockItem_t>(locked ? Offsets::FUN_UI_LOCK_ITEM : Offsets::FUN_UI_UNLOCK_ITEM)(guid);
}

namespace {

int ByLocation(void *L, const char *usage, bool locked) {
    Set(Item::ID::GuidOf(Item::Location::RequireItem(L, 1, usage)), locked);
    return 0;
}

int ByGuid(void *L, const char *usage, bool locked) {
    const char *text = nullptr;
    Game::Lua::Arg::String(L, 1, usage, text);
    Set(Guid::Parse(text).value(), locked);
    return 0;
}

int __cdecl Script_LockItem(void *L) { return ByLocation(L, "Usage: C_Item.LockItem(itemLocation)", true); }

int __cdecl Script_UnlockItem(void *L) { return ByLocation(L, "Usage: C_Item.UnlockItem(itemLocation)", false); }

int __cdecl Script_LockItemByGUID(void *L) { return ByGuid(L, "Usage: C_Item.LockItemByGUID(itemGUID)", true); }

int __cdecl Script_UnlockItemByGUID(void *L) {
    return ByGuid(L, "Usage: C_Item.UnlockItemByGUID(itemGUID)", false);
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Item", "LockItem", &Script_LockItem);
    Game::Lua::RegisterTableFunction("C_Item", "UnlockItem", &Script_UnlockItem);
    Game::Lua::RegisterTableFunction("C_Item", "LockItemByGUID", &Script_LockItemByGUID);
    Game::Lua::RegisterTableFunction("C_Item", "UnlockItemByGUID", &Script_UnlockItemByGUID);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace
} // namespace Item::Lock

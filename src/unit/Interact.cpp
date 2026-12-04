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

// `C_PlayerInteractionManager.InteractUnit(unit [, exactMatch [,
// looseTargeting]])` — what the INTERACTTARGET / INTERACTMOUSEOVER bindings
// call (input/InteractBindings.cpp), with "anyinteract" for the Interact Key.
//
// It resolves the unit as the engine's own InteractUnit does (Script_
// InteractUnit 0x00527F00): "mouseover" is the hovered object of any kind,
// anything else goes through CGGameUI::ClosestObjectMatch (a token first,
// then a name). Then the engine's own world right-click:
//   - looseTargeting false: CGGameUI::OnSpriteRightClick, which targets the
//     object and runs its OnRightClick (vendor, loot, gossip, mailbox, …);
//   - looseTargeting true (the default): the same while there is no target;
//     with one, only the object's OnRightClick, so the chosen target stays.
//     For a `soft` / `any` token it fires PLAYER_SOFT_TARGET_INTERACTION
//     first, as the 3.80.2 client's InteractUnit does (FUN_1417409e0).
// `anyleftinteract` is refused, as 3.80.2 refuses it. Tainted code gets the
// blocked-action feedback, as with the engine's InteractUnit.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "object/Object.h"
#include "unit/Player.h"

#include <cfloat>
#include <cstdint>
#include <cstring>

namespace Unit::Interact {

namespace {

using ClosestObjectMatch_t = uint64_t(__cdecl *)(const char *name, uint32_t typeMask, int targetType, int exact,
                                                 float maxDistance, int ignoreHostileTotems);
using OnSpriteRightClick_t = int(__cdecl *)(uint32_t guidLo, uint32_t guidHi);
using OnRightClick_t = void(__thiscall *)(void *object);
using BlockedFeedback_t = void(__cdecl *)(void *object, int type);

constexpr const char kInteraction[] = "PLAYER_SOFT_TARGET_INTERACTION";
const Event::Custom::AutoReserve _interaction{kInteraction};

uint64_t ResolveGuid(void *L, const char *token) {
    if (_stricmp(token, "mouseover") == 0)
        return Object::ReadGlobal<uint64_t>(Offsets::VAR_MOUSEOVER_GUID);
    const bool exact = Game::Lua::ToBoolean(L, 2) != 0;
    return reinterpret_cast<ClosestObjectMatch_t>(Offsets::FUN_CLOSEST_OBJECT_MATCH)(
        token, Offsets::OBJ_FLAGS_OBJECT, 0, exact ? 1 : 0, FLT_MAX, 0);
}

bool SpriteRightClick(uint64_t guid) {
    return reinterpret_cast<OnSpriteRightClick_t>(Offsets::FUN_ON_SPRITE_RIGHT_CLICK)(
               static_cast<uint32_t>(guid), static_cast<uint32_t>(guid >> 32)) != 0;
}

bool Interact(void *L, const char *token, bool loose) {
    if (_stricmp(token, "anyleftinteract") == 0)
        return false;
    const uint64_t guid = ResolveGuid(L, token);
    if (Object::ReadGlobal<const char *>(Offsets::VAR_LUA_TAINTED) != nullptr) {
        reinterpret_cast<BlockedFeedback_t>(Offsets::FUN_SHOW_BLOCKED_ACTION_FEEDBACK)(nullptr, 0);
        return false;
    }
    if (!loose)
        return SpriteRightClick(guid);
    void *object = Object::ByGuid(guid, Offsets::OBJ_FLAGS_OBJECT);
    if (object == nullptr || Unit::LocalPlayer() == nullptr)
        return false;
    if (_strnicmp(token, "soft", 4) == 0 || _strnicmp(token, "any", 3) == 0)
        Event::Custom::Fire(Event::Custom::Lookup(kInteraction), "");
    if (Object::ReadGlobal<uint64_t>(Offsets::VAR_TARGET_GUID) == 0)
        return SpriteRightClick(guid);
    Object::Virtual<OnRightClick_t>(object, Offsets::OFF_CGOBJECT_VTBL_ON_RIGHT_CLICK)(object);
    return true;
}

int __cdecl Script_InteractUnit(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: C_PlayerInteractionManager.InteractUnit(unit[, exactMatch[, looseTargeting]])");
        return 0;
    }
    const bool loose = Game::Lua::Type(L, 3) <= Game::Lua::TYPE_NIL || Game::Lua::ToBoolean(L, 3) != 0;
    Game::Lua::PushBool(L, Interact(L, Game::Lua::ToString(L, 1), loose));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_PlayerInteractionManager", "InteractUnit", &Script_InteractUnit);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Unit::Interact

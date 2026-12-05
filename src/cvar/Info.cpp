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

// The C_CVar namespace's core: GetCVar, SetCVar, GetCVarDefault, GetCVarBool,
// GetCVarInfo, RegisterCVar, DoesCVarExist and AreCVarsLoaded. Ported from
// ClassicAPI's src/cvar/.
//
// Native, on 3.80's contract: a missing name argument raises the usage error;
// a cvar that doesn't exist or is hidden returns nothing (GetCVar and
// GetCVarBool: nil); SetCVar returns true, or nothing when it refuses a
// read-only cvar or a protected one while protected actions aren't allowed.
// RegisterCVar is the client's own Lua function registered a second time; the
// login screen has none.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "event/Custom.h"

#include <cstdint>

namespace CVar::Info {

namespace {

using StringToBool_t = int(__cdecl *)(const char *value);

// The cvar named by arg 1, raising `usage` when arg 1 isn't a string; nullptr
// for a cvar that doesn't exist or is hidden.
CVar::Handle Arg(void *L, const char *usage) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::ArgError(L, 1, usage);
        return nullptr;
    }
    return CVar::Find(Game::Lua::ToString(L, 1));
}

// C_CVar.GetCVar(name) — the value, or nil.
int __cdecl Script_GetCVar(void *L) {
    CVar::Handle cvar = Arg(L, "Usage: local value = C_CVar.GetCVar(name)");
    if (cvar == nullptr) {
        Game::Lua::PushNil(L);
        return 1;
    }
    Game::Lua::PushString(L, CVar::Value(cvar));
    return 1;
}

// C_CVar.SetCVar(name [, value, scriptCVar]) — true, or nothing when refused.
// A nil value sets "0", as the global SetCVar does. With `scriptCVar`, fires
// CVAR_UPDATE(scriptCVar, value).
int __cdecl Script_SetCVar(void *L) {
    CVar::Handle cvar = Arg(L, "Usage: local success = C_CVar.SetCVar(name [, value, scriptCVar])");
    if (cvar == nullptr || CVar::IsReadOnly(cvar) || CVar::IsBlocked(cvar))
        return 0;
    const char *value = Game::Lua::IsString(L, 2) ? Game::Lua::ToString(L, 2) : "0";
    CVar::Set(cvar, value, true);
    if (Game::Lua::IsString(L, 3))
        Event::Custom::Fire(Event::Custom::Lookup("CVAR_UPDATE"), "%s%s",
                            Game::Lua::ToString(L, 3), value);
    Game::Lua::PushBool(L, true);
    return 1;
}

// C_CVar.GetCVarDefault(name) — the default value, or nothing.
int __cdecl Script_GetCVarDefault(void *L) {
    CVar::Handle cvar = Arg(L, "Usage: local defaultValue = C_CVar.GetCVarDefault(name)");
    if (cvar == nullptr)
        return 0;
    Game::Lua::PushString(L, CVar::Default(cvar));
    return 1;
}

// C_CVar.GetCVarBool(name) — the value as a boolean, or nil. Same coercion as
// the global GetCVarBool.
int __cdecl Script_GetCVarBool(void *L) {
    CVar::Handle cvar = Arg(L, "Usage: local value = C_CVar.GetCVarBool(name)");
    if (cvar == nullptr) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const auto toBool = reinterpret_cast<StringToBool_t>(Offsets::FUN_STRING_TO_BOOL);
    Game::Lua::PushBool(L, toBool(CVar::Value(cvar)) != 0);
    return 1;
}

// C_CVar.GetCVarInfo(name) — value, defaultValue, isStoredServerAccount,
// isStoredServerCharacter, isLockedFromUser, isSecure, isReadOnly; nothing for
// a cvar that doesn't exist. Each flag is the cvar's own bit.
int __cdecl Script_GetCVarInfo(void *L) {
    CVar::Handle cvar = Arg(L,
        "Usage: local value, defaultValue, isStoredServerAccount, isStoredServerCharacter, "
        "isLockedFromUser, isSecure, isReadOnly = C_CVar.GetCVarInfo(name)");
    if (cvar == nullptr)
        return 0;
    const uint32_t flags = CVar::Flags(cvar);
    Game::Lua::PushString(L, CVar::Value(cvar));
    Game::Lua::PushString(L, CVar::Default(cvar));
    Game::Lua::PushBool(L, (flags & Offsets::CVAR_FLAG_ACCOUNT) != 0);
    Game::Lua::PushBool(L, (flags & Offsets::CVAR_FLAG_CHARACTER) != 0);
    Game::Lua::PushBool(L, (flags & Offsets::CVAR_FLAG_LOCKED_FROM_USER) != 0);
    Game::Lua::PushBool(L, (flags & Offsets::CVAR_FLAG_PROTECTED) != 0);
    Game::Lua::PushBool(L, (flags & Offsets::CVAR_FLAG_READ_ONLY) != 0);
    return 7;
}

// C_CVar.DoesCVarExist(name) — a ClassicAPI extension: whether GetCVar and
// SetCVar can see this name. False for anything that isn't a string.
int __cdecl Script_DoesCVarExist(void *L) {
    Game::Lua::PushBool(L, Game::Lua::IsString(L, 1) &&
                               CVar::Find(Game::Lua::ToString(L, 1)) != nullptr);
    return 1;
}

// C_CVar.AreCVarsLoaded() — the cvar system's own started flag. Always true
// by the time Lua runs: cvars load from Config.wtf at startup.
int __cdecl Script_AreCVarsLoaded(void *L) {
    Game::Lua::PushBool(L, *reinterpret_cast<const uint8_t *>(
                               static_cast<uintptr_t>(Offsets::VAR_CVAR_INITIALIZED)) != 0);
    return 1;
}

void RegisterNative() {
    Game::Lua::RegisterTableFunction("C_CVar", "GetCVar", &Script_GetCVar);
    Game::Lua::RegisterTableFunction("C_CVar", "SetCVar", &Script_SetCVar);
    Game::Lua::RegisterTableFunction("C_CVar", "GetCVarDefault", &Script_GetCVarDefault);
    Game::Lua::RegisterTableFunction("C_CVar", "GetCVarBool", &Script_GetCVarBool);
    Game::Lua::RegisterTableFunction("C_CVar", "GetCVarInfo", &Script_GetCVarInfo);
    Game::Lua::RegisterTableFunction("C_CVar", "DoesCVarExist", &Script_DoesCVarExist);
    Game::Lua::RegisterTableFunction("C_CVar", "AreCVarsLoaded", &Script_AreCVarsLoaded);
}

void RegisterLuaFunctions() {
    RegisterNative();
    Game::Lua::RegisterTableFunction("C_CVar", "RegisterCVar",
                                     reinterpret_cast<Game::Lua::CFunction>(
                                         Offsets::FUN_SCRIPT_REGISTER_CVAR));
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::GlueModuleAutoRegister _glueAutoreg{&RegisterNative};

} // namespace

} // namespace CVar::Info

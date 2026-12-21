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
#include <vector>

// The engine's console variables, as the C_CVar modules use them.
namespace CVar {

using Handle = uint8_t *;

// The registered cvar of this name, hidden ones included, or nullptr: the
// engine's LookupRegistered. For the engine's own state, such as the hidden
// `accountName`.
Handle Lookup(const char *name);

// The cvar Lua can see by this name, or nullptr: Lookup minus hidden cvars,
// which every Lua getter treats as missing.
Handle Find(const char *name);

// Every cvar record, hidden ones included:
// `for (Handle c = First(); c != nullptr; c = Next(c))`.
Handle First();
Handle Next(Handle cvar);

uint32_t Flags(Handle cvar);
const char *Name(Handle cvar);    // never null; the case it was created with
const char *Value(Handle cvar);   // never null
const char *Default(Handle cvar); // never null
const char **ValueSlot(Handle cvar);

bool IsReadOnly(Handle cvar);
// A protected cvar while protected actions aren't allowed: SetCVar refuses.
bool IsBlocked(Handle cvar);

// Sets the value through the engine (change callback included). `persist`
// marks the config for writing, as SetCVar does.
void Set(Handle cvar, const char *value, bool persist);

// The value as the engine parses it on every set (empty or non-numeric
// reads 0).
int Int(Handle cvar);
float Float(Handle cvar);

// A change callback: true accepts `value`. Registration runs the default
// through it too.
using Callback = bool(__cdecl *)(Handle cvar, const char *prev, const char *value, void *arg);

// Registers a game cvar the way the engine registers its own, or returns the
// one already registered (the value Config.wtf or this session set stays).
// `name`, `help` and `value` must outlive the process (string literals).
// `flags` are the engine's: where it is saved (Offsets::CVAR_FLAG_ACCOUNT or
// CVAR_FLAG_CHARACTER; neither saves to Config.wtf) and CVAR_FLAG_HIDDEN.
Handle Register(const char *name, const char *help, const char *value,
                Callback callback = nullptr, uint32_t flags = 0);

// A cvar this DLL registered without CVAR_FLAG_HIDDEN, with the help text it
// passed. The engine's own copy of the help is no use here: a cvar Config.wtf
// created first keeps an empty one.
struct Registered {
    const char *name;
    const char *help; // never null
};

// Every such cvar, sorted by name without regard to case.
std::vector<Registered> RegisteredByDll();

} // namespace CVar

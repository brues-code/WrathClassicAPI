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

#include "cvar/CVar.h"

#include "Offsets.h"
#include "storm/List.h"

#include <algorithm>
#include <cstring>

namespace CVar {

namespace {

// Each name once: a module registers again on every UI reload.
std::vector<Registered> g_registered;

void Remember(const char *name, const char *help) {
    for (const Registered &r : g_registered)
        if (_stricmp(r.name, name) == 0)
            return;
    g_registered.push_back({name, help != nullptr ? help : ""});
}

using LookupRegistered_t = Handle(__cdecl *)(const char *name);
using Set_t = bool(__thiscall *)(Handle cvar, const char *value, bool setValue, bool setReset,
                                 bool setDefault, bool setNeedsSave);
using Register_t = Handle(__cdecl *)(const char *name, const char *help, uint32_t flags,
                                     const char *value, Callback callback, uint32_t category,
                                     bool setCommand, void *arg, bool unk);

const char *StringAt(Handle cvar, int offset) {
    const char *s = *reinterpret_cast<const char *const *>(cvar + offset);
    return s != nullptr ? s : "";
}

Handle NodeOrNull(uintptr_t link) {
    return Storm::IsNode(link) ? reinterpret_cast<Handle>(link) : nullptr;
}

} // namespace

Handle First() {
    return NodeOrNull(
        *reinterpret_cast<const uintptr_t *>(static_cast<uintptr_t>(Offsets::VAR_CVAR_LIST_HEAD)));
}

Handle Next(Handle cvar) {
    const int32_t linkOffset = *reinterpret_cast<const int32_t *>(
        static_cast<uintptr_t>(Offsets::VAR_CVAR_LIST_LINK_OFFSET));
    return NodeOrNull(*reinterpret_cast<const uintptr_t *>(cvar + linkOffset + 4));
}

Handle Lookup(const char *name) {
    if (name == nullptr)
        return nullptr;
    return reinterpret_cast<LookupRegistered_t>(Offsets::FUN_CVAR_LOOKUP_REGISTERED)(name);
}

Handle Find(const char *name) {
    Handle cvar = Lookup(name);
    if (cvar == nullptr || (Flags(cvar) & Offsets::CVAR_FLAG_HIDDEN) != 0)
        return nullptr;
    return cvar;
}

uint32_t Flags(Handle cvar) {
    return *reinterpret_cast<const uint32_t *>(cvar + Offsets::OFF_CVAR_FLAGS);
}

const char *Name(Handle cvar) { return StringAt(cvar, Offsets::OFF_CVAR_NAME); }
const char *Value(Handle cvar) { return StringAt(cvar, Offsets::OFF_CVAR_VALUE_STR); }
const char *Default(Handle cvar) { return StringAt(cvar, Offsets::OFF_CVAR_DEFAULT_STR); }

const char **ValueSlot(Handle cvar) {
    return reinterpret_cast<const char **>(cvar + Offsets::OFF_CVAR_VALUE_STR);
}

bool IsReadOnly(Handle cvar) {
    return (Flags(cvar) & (Offsets::CVAR_FLAG_READ_ONLY | Offsets::CVAR_FLAG_LOCKED_FROM_USER)) != 0;
}

bool IsBlocked(Handle cvar) {
    if ((Flags(cvar) & Offsets::CVAR_FLAG_PROTECTED) == 0)
        return false;
    const auto *top = *reinterpret_cast<const uint8_t *const *>(
        static_cast<uintptr_t>(Offsets::VAR_SIMPLE_TOP));
    return top == nullptr ||
           *reinterpret_cast<const int *>(top + Offsets::OFF_SIMPLE_TOP_ALLOW_PROTECTED) == 0;
}

void Set(Handle cvar, const char *value, bool persist) {
    reinterpret_cast<Set_t>(Offsets::FUN_CVAR_SET)(cvar, value, true, false, false, persist);
}

int Int(Handle cvar) { return *reinterpret_cast<const int32_t *>(cvar + Offsets::OFF_CVAR_INT_VALUE); }

float Float(Handle cvar) {
    return *reinterpret_cast<const float *>(cvar + Offsets::OFF_CVAR_FLOAT_VALUE);
}

Handle Register(const char *name, const char *help, const char *value, Callback callback, uint32_t flags) {
    // As the engine registers its own (CGObject_C::Initialize's
    // ObjectSelectionCircle): with setCommand and the last argument false
    // the cvar is code-registered, `value` is its default, and Config.wtf
    // saves it when it differs. A SET line in Config.wtf has already created
    // it at startup, so its value stays. Lua's RegisterCVar passes both true,
    // which adds CVAR_FLAG_NOT_SAVED: the value would be lost at every exit.
    Handle cvar = reinterpret_cast<Register_t>(Offsets::FUN_CVAR_REGISTER)(
        name, help, flags, value, callback, Offsets::CVAR_CATEGORY_GAME, false, nullptr, false);
    if (cvar != nullptr && (flags & Offsets::CVAR_FLAG_HIDDEN) == 0)
        Remember(name, help);
    return cvar;
}

std::vector<Registered> RegisteredByDll() {
    std::vector<Registered> sorted = g_registered;
    std::sort(sorted.begin(), sorted.end(),
              [](const Registered &a, const Registered &b) { return _stricmp(a.name, b.name) < 0; });
    return sorted;
}

} // namespace CVar

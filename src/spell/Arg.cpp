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

#include "spell/Arg.h"

#include "Game.h"
#include "Offsets.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace Spell::Arg {

namespace {

using NameToSpellID_t = int(__cdecl *)(const char *name, int *outBookType);

// Parses the spellID out of a spell hyperlink ("…|Hspell:N:…|h[Name]|h|r") or a
// bare "spell:N" fragment. Returns 0 when the string carries no "spell:" token,
// so the caller falls through to the numeric / name paths.
int SpellIDFromLink(const char *s) {
    const char *p = std::strstr(s, "spell:");
    if (p == nullptr)
        return 0;
    return std::atoi(p + 6); // past "spell:"
}

} // namespace

int NameToSpellID(const char *name) {
    if (name == nullptr || *name == '\0')
        return 0;
    int bookType = 0;
    auto fn = reinterpret_cast<NameToSpellID_t>(
        static_cast<uintptr_t>(Offsets::FUN_SPELL_NAME_TO_ID));
    return fn(name, &bookType);
}

int ResolveSpellID(void *L, int idx, const char *usage) {
    // Key on the concrete Lua type: a numeric string is still a string in Lua
    // 5.1, so it flows through the string branch's atoi below rather than being
    // mistaken for a name.
    if (Game::Lua::Type(L, idx) == Game::Lua::TYPE_NUMBER)
        return static_cast<int>(Game::Lua::ToNumber(L, idx));
    if (Game::Lua::Type(L, idx) != Game::Lua::TYPE_STRING)
        return Game::Lua::ArgError(L, idx, usage);
    const char *s = Game::Lua::ToString(L, idx);
    if (s == nullptr || *s == '\0')
        return 0;

    if (const int fromLink = SpellIDFromLink(s))
        return fromLink;
    if (const int numeric = std::atoi(s); numeric > 0)
        return numeric;
    return NameToSpellID(s);
}

int ResolveSpellOrBookSlot(void *L, const char *function, const char *usage) {
    if (Game::Lua::IsNumber(L, 1)) {
        const int top = Game::Lua::GetTop(L);
        if (top == 1 || (top == 2 && Game::Lua::IsNumber(L, 2)))
            return static_cast<int>(Game::Lua::ToNumber(L, 1));
        if (Game::Lua::IsString(L, 2)) {
            const double slot = Game::Lua::ToNumber(L, 1) - 1.0;
            if (!(slot >= 0.0 && slot < Offsets::SPELLBOOK_MAX_SLOTS))
                return Game::Lua::Error(L, "%s(): Invalid spell slot", function);
            const int pet = _stricmp(Game::Lua::ToString(L, 2), "pet") == 0 ? 1 : 0;
            using GetSpellIdBySlot_t = int(__cdecl *)(int slot, int petSpell);
            return reinterpret_cast<GetSpellIdBySlot_t>(Offsets::FUN_GET_SPELL_ID_BY_SLOT)(static_cast<int>(slot), pet);
        }
    }
    if (!Game::Lua::IsString(L, 1))
        return Game::Lua::Error(L, usage);
    return ResolveSpellID(L, 1, usage);
}

} // namespace Spell::Arg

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

// The soft-target unit tokens, added to Script_GetGUIDFromToken — the one
// token -> GUID resolver every Unit* function, macro condition, cast target
// and InteractUnit goes through:
//
//   softenemy / softfriend      Target::SoftUnit::Get
//   anyenemy / anyfriend        Target::SoftUnit::GetAny
//   anytarget                   Target::SoftUnit::AnyTarget
//   softinteract                Target::SoftInteract::Get
//   anyinteract / anyleftinteract  Target::SoftInteract::GetAny
//
// None of these prefixes starts an engine token. Each takes the engine's own
// trailing hops (`softenemytarget`, `anyfriend-pet`) through its
// ParseTrailingTokens, and answers as the engine answers a known token:
// true, with the empty-token GUID when it names nobody right now. A prefix
// whose rest does not parse is left to the engine, which tries it as a name.
// softinteract / anyinteract can name a game object; UnitGUID answers it,
// the unit readers answer nil.
//
// A SoftTargetForce target (Target::Reason::Hidden) is the engine's target
// but no one's `target`: `target`, `targettarget` and every longer `target`
// chain name nobody while it is.

#include "Game.h"
#include "Offsets.h"
#include "target/Reason.h"
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"
#include "unit/Player.h"

#include <cstring>

namespace Unit::TokenExtensions {

namespace {

using Resolve_t = bool(__cdecl *)(const char *token, uint64_t *guid, bool defaultToTarget);
using Trailing_t = bool(__cdecl *)(const char *rest, uint64_t *guid, void *player);

Resolve_t g_original = nullptr;

struct Soft {
    const char *prefix;
    size_t len;
    uint64_t (*guid)();
};

using Target::SoftUnit::Side;
const Soft kSoft[] = {
    {"softenemy", 9, [] { return Target::SoftUnit::Get(Side::Enemy); }},
    {"softfriend", 10, [] { return Target::SoftUnit::Get(Side::Friend); }},
    {"anyenemy", 8, [] { return Target::SoftUnit::GetAny(Side::Enemy); }},
    {"anyfriend", 9, [] { return Target::SoftUnit::GetAny(Side::Friend); }},
    {"anytarget", 9, &Target::SoftUnit::AnyTarget},
    {"softinteract", 12, &Target::SoftInteract::Get},
    {"anyinteract", 11, &Target::SoftInteract::GetAny},
    {"anyleftinteract", 15, &Target::SoftInteract::GetAny},
};

constexpr uint64_t kEmptyToken =
    (static_cast<uint64_t>(Offsets::GUID_EMPTY_UNIT_TOKEN_HI) << 32) | Offsets::GUID_EMPTY_UNIT_TOKEN_LO;

// `token` is `target` once or more, nothing else.
bool IsTargetChain(const char *token) {
    if (*token == '\0')
        return false;
    for (; *token != '\0'; token += 6)
        if (_strnicmp(token, "target", 6) != 0)
            return false;
    return true;
}

bool __cdecl Resolve_h(const char *token, uint64_t *guid, bool defaultToTarget) {
    if (token != nullptr && guid != nullptr) {
        if (Target::Reason::Hidden() && IsTargetChain(token)) {
            *guid = kEmptyToken;
            return true;
        }
        for (const Soft &soft : kSoft) {
            if (_strnicmp(token, soft.prefix, soft.len) != 0)
                continue;
            const char *rest = token + soft.len;
            uint64_t g = soft.guid();
            if ((g != 0 || *rest == '\0') &&
                reinterpret_cast<Trailing_t>(Offsets::FUN_PARSE_TRAILING_TOKENS)(rest, &g, Unit::LocalPlayer())) {
                *guid = g != 0 ? g : kEmptyToken;
                return true;
            }
            break;
        }
    }
    return g_original(token, guid, defaultToTarget);
}

const Game::HookAutoRegister _hook{Offsets::FUN_TOKEN_TO_GUID, reinterpret_cast<void *>(&Resolve_h),
                                   reinterpret_cast<void **>(&g_original)};

} // namespace

} // namespace Unit::TokenExtensions

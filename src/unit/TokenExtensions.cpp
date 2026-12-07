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

// The soft-target and nameplate unit tokens, added to
// Script_GetGUIDFromToken — the one token -> GUID resolver every Unit*
// function, macro condition, cast target and InteractUnit goes through:
//
//   nameplateN                  NamePlate::TokenGuid(N)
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
//
// The reverse, Script_GetTokenFromGUID (the token GameTooltip:GetUnit
// answers), follows 3.80.2's order (FUN_141b8f7b0): the engine's player,
// vehicle, pet, party and raid tokens, then nameplateN, then the rest of the
// engine's list, then softenemy, softfriend, softinteract. For a Force target
// the engine's `target` is passed over for the rest of its list.

#include "Game.h"
#include "Offsets.h"
#include "nameplate/Plates.h"
#include "object/Object.h"
#include "target/Reason.h"
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"
#include "unit/Player.h"

#include <cstdio>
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

// `nameplate` and its number, then the engine's trailing hops
// (`nameplate3target`). False, for the engine to try, when there is no number
// or the rest does not parse.
bool ResolveNamePlate(const char *token, uint64_t *guid) {
    if (_strnicmp(token, "nameplate", 9) != 0)
        return false;
    const char *rest = token + 9;
    int index = 0;
    int digits = 0;
    for (; *rest >= '0' && *rest <= '9' && digits < 6; ++rest, ++digits)
        index = index * 10 + (*rest - '0');
    if (digits == 0)
        return false;
    uint64_t g = NamePlate::TokenGuid(index);
    if ((g == 0 && *rest != '\0') ||
        !reinterpret_cast<Trailing_t>(Offsets::FUN_PARSE_TRAILING_TOKENS)(rest, &g, Unit::LocalPlayer()))
        return false;
    *guid = g != 0 ? g : kEmptyToken;
    return true;
}

bool __cdecl Resolve_h(const char *token, uint64_t *guid, bool defaultToTarget) {
    if (token != nullptr && guid != nullptr) {
        if (Target::Reason::Hidden() && IsTargetChain(token)) {
            *guid = kEmptyToken;
            return true;
        }
        if (ResolveNamePlate(token, guid))
            return true;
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

using TokenOf_t = const char *(__cdecl *)(const uint64_t *guid);
TokenOf_t g_tokenOfOriginal = nullptr;

const char *__cdecl TokenOf_h(const uint64_t *guid) {
    const char *token = g_tokenOfOriginal(guid);
    if (guid == nullptr || *guid == 0)
        return token;
    if (token == nullptr || !NamePlate::RanksAheadOfToken(token)) {
        if (const int index = NamePlate::TokenIndex(*guid)) {
            static char nameplate[24];
            std::snprintf(nameplate, sizeof(nameplate), "nameplate%d", index);
            return nameplate;
        }
    }
    const bool hiddenTarget = token != nullptr && Target::Reason::Hidden() && _stricmp(token, "target") == 0;
    if (token != nullptr && !hiddenTarget)
        return token;
    if (hiddenTarget) {
        if (*guid == Object::ReadGlobal<uint64_t>(Offsets::VAR_FOCUS_GUID))
            return "focus";
        if (*guid == Object::ReadGlobal<uint64_t>(Offsets::VAR_INTERACT_TARGET_GUID))
            return "npc";
        if (*guid == Object::ReadGlobal<uint64_t>(Offsets::VAR_MOUSEOVER_GUID))
            return "mouseover";
    }
    if (*guid == Target::SoftUnit::Get(Side::Enemy))
        return "softenemy";
    if (*guid == Target::SoftUnit::Get(Side::Friend))
        return "softfriend";
    if (*guid == Target::SoftInteract::Get())
        return "softinteract";
    return nullptr;
}

const Game::HookAutoRegister _tokenOfHook{Offsets::FUN_SCRIPT_GET_TOKEN_FROM_GUID, reinterpret_cast<void *>(&TokenOf_h),
                                          reinterpret_cast<void **>(&g_tokenOfOriginal)};

} // namespace

} // namespace Unit::TokenExtensions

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

// Every unit event the engine fires (UNIT_HEALTH, UNIT_AURA, …) reaches
// `nameplateN`, `softenemy`, `softfriend` and `softinteract` as it reaches
// `target`, in two steps, the way the engine makes its own tokens:
//
// Watching. A unit's field changes fire events only while its script
// registration mask (CGUnit_C::m_scriptRegistration) is nonzero.
// UpdateScriptRegistration rebuilds the mask from the engine's own reasons
// (player, pet, party, raid, target, arena) on every target / group / pet
// change, dropping any other bit; a post-hook puts UNIT_SCRIPT_REG_SOFT back
// on a unit that holds one of these tokens, through the engine's
// RegisterScript, which starts the field watch on 0 -> nonzero. The soft and
// nameplate drivers call Refresh when a unit gains or loses a token.
//
// Naming. Script_GetTokenIDsFromGUID is the engine's one GUID -> tokens map
// for unit events (Script_SendUnitSignal fires each event once per token).
// A post-hook returns the engine's tokens plus ours, from buffers of our own:
// the engine's holds eight, and other client mods that hook the same function
// append into whatever array it returns. `nameplateN` goes where 3.80.2 lists
// it (after player, vehicle, pet, party and raid tokens), the soft tokens
// last. For a SoftTargetForce target it drops `target`
// (Target::Reason::Hidden). A `nameplate` token in the list it is handed is
// another client mod's (the engine has none), numbered as that mod numbers
// its plates, not as ours are, so it is dropped.

#include "unit/TokenEvents.h"

#include "Game.h"
#include "Offsets.h"
#include "nameplate/Plates.h"
#include "object/Object.h"
#include "target/Reason.h"
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"

#include <cstdio>
#include <cstring>

namespace Unit::TokenEvents {

namespace {

using Update_t = void(__thiscall *)(void *unit);
using ScriptBits_t = void(__thiscall *)(void *unit, uint32_t bits);
using TokenIds_t = char **(__cdecl *)(const uint64_t *guid, int *count);

constexpr int kSlots = 16;
constexpr size_t kTokenSize = 32;

bool HasToken(uint64_t guid) {
    using Target::SoftUnit::Side;
    return guid != 0 && (guid == Target::SoftUnit::Get(Side::Enemy) || guid == Target::SoftUnit::Get(Side::Friend) ||
                         guid == Target::SoftInteract::Get() || NamePlate::TokenIndex(guid) != 0);
}

// --- watching ----------------------------------------------------------------

Update_t g_updateOriginal = nullptr;

void __fastcall Update_h(void *unit, void * /*edx*/) {
    g_updateOriginal(unit);
    if (unit != nullptr && HasToken(Object::Guid(unit)))
        reinterpret_cast<ScriptBits_t>(static_cast<uintptr_t>(Offsets::FUN_UNIT_REGISTER_SCRIPT))(
            unit, Offsets::UNIT_SCRIPT_REG_SOFT);
}

const Game::HookAutoRegister _updateHook{Offsets::FUN_UNIT_UPDATE_SCRIPT_REGISTRATION,
                                         reinterpret_cast<void *>(&Update_h),
                                         reinterpret_cast<void **>(&g_updateOriginal)};

// --- naming ------------------------------------------------------------------

TokenIds_t g_tokenIdsOriginal = nullptr;

char g_buffers[kSlots][kTokenSize];
char *g_tokens[kSlots];

void Append(int &n, uint64_t guid, uint64_t soft, const char *token) {
    if (n < kSlots && soft != 0 && soft == guid)
        strncpy_s(g_tokens[n++], kTokenSize, token, _TRUNCATE);
}

void AppendNamePlate(int &n, int index) {
    if (n < kSlots)
        std::snprintf(g_tokens[n++], kTokenSize, "nameplate%d", index);
}

bool IsNamePlateToken(const char *token) { return _strnicmp(token, "nameplate", 9) == 0; }

bool HasNamePlateToken(char *const *tokens, int count) {
    for (int i = 0; i < count; ++i)
        if (IsNamePlateToken(tokens[i]))
            return true;
    return false;
}

char **__cdecl TokenIds_h(const uint64_t *guid, int *count) {
    char **engine = g_tokenIdsOriginal(guid, count);
    if (engine == nullptr || guid == nullptr)
        return engine;
    // A SoftTargetForce target is no one's `target`.
    const bool hidden = Target::Reason::Hidden() && *guid == Target::Reason::Selection();
    if (!hidden && !HasToken(*guid) && !HasNamePlateToken(engine, *count))
        return engine;
    const int total = *count < kSlots ? *count : kSlots;
    for (int i = 0; i < kSlots; ++i)
        g_tokens[i] = g_buffers[i];
    int n = 0;
    int nameplate = NamePlate::TokenIndex(*guid);
    for (int i = 0; i < total && n < kSlots; ++i) {
        if ((hidden && _stricmp(engine[i], "target") == 0) || IsNamePlateToken(engine[i]))
            continue;
        if (nameplate != 0 && !NamePlate::RanksAheadOfToken(engine[i])) {
            AppendNamePlate(n, nameplate);
            nameplate = 0;
            if (n >= kSlots)
                break;
        }
        if (engine[i] != g_tokens[n])
            strncpy_s(g_tokens[n], kTokenSize, engine[i], _TRUNCATE);
        ++n;
    }
    if (nameplate != 0)
        AppendNamePlate(n, nameplate);
    using Target::SoftUnit::Side;
    Append(n, *guid, Target::SoftUnit::Get(Side::Enemy), "softenemy");
    Append(n, *guid, Target::SoftUnit::Get(Side::Friend), "softfriend");
    Append(n, *guid, Target::SoftInteract::Get(), "softinteract");
    *count = n;
    return g_tokens;
}

const Game::HookAutoRegister _tokenIdsHook{Offsets::FUN_GUID_TO_UNIT_KEYWORDS,
                                           reinterpret_cast<void *>(&TokenIds_h),
                                           reinterpret_cast<void **>(&g_tokenIdsOriginal)};

} // namespace

void Refresh(uint64_t guid) {
    // The watch start / stop walks the object manager, which is gone out of
    // the world.
    if (guid == 0 || !Object::InWorld())
        return;
    if (void *unit = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT))
        reinterpret_cast<Update_t>(static_cast<uintptr_t>(Offsets::FUN_UNIT_UPDATE_SCRIPT_REGISTRATION))(unit);
}

} // namespace Unit::TokenEvents

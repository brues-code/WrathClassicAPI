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

// `UNIT_POWER_UPDATE`, `UNIT_POWER_FREQUENT` and `UNIT_MAXPOWER` — the generic
// power events, `(unitTarget, powerType)`, beside 3.3.5's per-type UNIT_MANA /
// UNIT_RAGE / … and UNIT_MAXMANA / …. Ported from ClassicAPI's
// src/unit/PowerEvents.cpp.
//
// 4.3.4 fires them from its power and max-power field handlers through
// Script_SendUnitSignal with the power-type token, once per token naming the
// unit, and from its party dispatcher for a group member's stats.
//
// 3.3.5 sends every per-type power event through the same function
// (FUN_SCRIPT_SEND_UNIT_SIGNAL): the unit field watchers, the group-member
// stats dispatcher and the dead/alive refresh (see the event-ID block in
// Offsets.h). So a post-hook there turns each UNIT_<POWER> into
// UNIT_POWER_UPDATE and UNIT_POWER_FREQUENT, and each UNIT_MAX<POWER> into
// UNIT_MAXPOWER, for the same tokens — including the ones other client mods
// add to the token list (FUN_GUID_TO_UNIT_KEYWORDS). 3.3.5 predicts no power,
// so every change is a server update and UNIT_POWER_FREQUENT fires with
// UNIT_POWER_UPDATE, as 4.3.4's handler does on a server update.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "unit/Power.h"
#include "unit/Resolve.h"

#include <cstdint>
#include <cstring>

namespace Unit::PowerEvents {

namespace {

const Event::Custom::AutoReserve _update{"UNIT_POWER_UPDATE"};
const Event::Custom::AutoReserve _frequent{"UNIT_POWER_FREQUENT"};
const Event::Custom::AutoReserve _max{"UNIT_MAXPOWER"};

// The engine's token list is a shared static buffer of 32-byte strings that
// any handler may refill, so it is copied before the first fire.
constexpr int kMaxTokens = 16;
constexpr int kTokenSize = 32;

struct Tokens {
    char text[kMaxTokens][kTokenSize];
    int count = 0;
};

Tokens CopyTokens(const uint64_t *guid) {
    Tokens out;
    int count = 0;
    const char *const *tokens = Unit::GuidToTokens(reinterpret_cast<const uint32_t *>(guid), &count);
    if (tokens == nullptr)
        return out;
    for (int i = 0; i < count && out.count < kMaxTokens; ++i)
        strncpy_s(out.text[out.count++], tokens[i], _TRUNCATE);
    return out;
}

void Signal(const Tokens &tokens, const char *eventName, const char *powerToken) {
    const int eventID = Event::Custom::Lookup(eventName);
    for (int i = 0; i < tokens.count; ++i)
        Event::Custom::Fire(eventID, "%s%s", tokens.text[i], powerToken);
}

using SendUnitSignal_t = void(__cdecl *)(const uint64_t *guid, int eventID);
SendUnitSignal_t g_orig = nullptr;

void __cdecl SendUnitSignal_h(const uint64_t *guid, int eventID) {
    g_orig(guid, eventID);
    const int power = eventID - Offsets::EVENT_UNIT_MANA;
    const int maxPower = eventID - Offsets::EVENT_UNIT_MAXMANA;
    const bool isPower = power >= 0 && power < Offsets::UNIT_POWER_TYPE_COUNT;
    const bool isMax = maxPower >= 0 && maxPower < Offsets::UNIT_POWER_TYPE_COUNT;
    if (!isPower && !isMax)
        return;
    const char *powerToken = Unit::Power::TypeToken(isPower ? power : maxPower);
    const Tokens tokens = CopyTokens(guid);
    if (isMax) {
        Signal(tokens, "UNIT_MAXPOWER", powerToken);
        return;
    }
    Signal(tokens, "UNIT_POWER_UPDATE", powerToken);
    Signal(tokens, "UNIT_POWER_FREQUENT", powerToken);
}

const Game::HookAutoRegister _hook{Offsets::FUN_SCRIPT_SEND_UNIT_SIGNAL,
                                   reinterpret_cast<void *>(&SendUnitSignal_h),
                                   reinterpret_cast<void **>(&g_orig)};

} // namespace

} // namespace Unit::PowerEvents

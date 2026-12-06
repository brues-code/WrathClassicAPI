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

// Pet actions and emotes with no unit given take AnyTarget, as in 3.80.2.
//
// 3.3.5 falls back to the target where the 3.80.2 client calls AnyTarget
// (FUN_1405dd690, Target::SoftUnit::AnyTarget): the soft enemy, else the soft
// friend, else the soft interact while the target is empty or loose, else
// the target. 3.80.2's pet action dispatcher (FUN_1419c09f0: PetAttack,
// CastPetAction, a pet spell cast) and its emote core (FUN_1418cc340, for an
// empty or `%` target name) take it (ClassicAPI's
// docs/notes/soft-targeting-3802.md, "Coverage audit"). Without it the pet
// ignored the soft enemy with no target (or a loose one), and `/wave` waved
// at nothing while a soft friend stood in front of you.
//
//   - Pet actions: every one goes through CGPetInfo::SendPetAction. With no
//     unit given — no GUID, or the target, which is what a Lua call with no
//     unit hands it, as for Target::SoftCast — and the target empty or
//     loose, the action goes to AnyTarget as a given unit, so the pet's
//     attack does not select it. A chosen target is AnyTarget itself: the
//     action runs as before.
//   - Emotes: Script_DoEmote with no name makes its SendTextEmote go to
//     AnyTarget instead of the target.

#include "Game.h"
#include "Offsets.h"
#include "target/Reason.h"
#include "target/SoftUnit.h"

#include <cstdint>

namespace Target::AnyTargetFallback {

namespace {

using SendPetAction_t = void(__cdecl *)(const uint32_t *action, const uint64_t *target, int useGiven);
using DoEmote_t = int(__cdecl *)(void *L);
using SendTextEmote_t = void(__thiscall *)(void *player, const void *emote, uint64_t target);

SendPetAction_t g_sendPetActionOriginal = nullptr;
DoEmote_t g_doEmoteOriginal = nullptr;
SendTextEmote_t g_sendTextEmoteOriginal = nullptr;

bool g_emoteNoName = false; // inside Script_DoEmote, with no target name

void __cdecl SendPetAction_h(const uint32_t *action, const uint64_t *target, int useGiven) {
    const uint64_t selection = Reason::Selection();
    if (useGiven == 0 && target != nullptr && (*target == 0 || *target == selection) &&
        (selection == 0 || Reason::IsLoose())) {
        const uint64_t any = SoftUnit::AnyTarget();
        if (any != 0) {
            g_sendPetActionOriginal(action, &any, 1);
            return;
        }
    }
    g_sendPetActionOriginal(action, target, useGiven);
}

const Game::HookAutoRegister _petHook{Offsets::FUN_PET_SEND_PET_ACTION, reinterpret_cast<void *>(&SendPetAction_h),
                                      reinterpret_cast<void **>(&g_sendPetActionOriginal)};

int __cdecl DoEmote_h(void *L) {
    const char *name = Game::Lua::ToString(L, 2);
    g_emoteNoName = name == nullptr || *name == '\0' || *name == '%';
    const int results = g_doEmoteOriginal(L);
    g_emoteNoName = false;
    return results;
}

const Game::HookAutoRegister _emoteHook{Offsets::FUN_SCRIPT_DO_EMOTE, reinterpret_cast<void *>(&DoEmote_h),
                                        reinterpret_cast<void **>(&g_doEmoteOriginal)};

void __fastcall SendTextEmote_h(void *player, void * /*edx*/, const void *emote, uint64_t target) {
    g_sendTextEmoteOriginal(player, emote, g_emoteNoName ? SoftUnit::AnyTarget() : target);
}

const Game::HookAutoRegister _textEmoteHook{Offsets::FUN_PLAYER_SEND_TEXT_EMOTE,
                                            reinterpret_cast<void *>(&SendTextEmote_h),
                                            reinterpret_cast<void **>(&g_sendTextEmoteOriginal)};

} // namespace

} // namespace Target::AnyTargetFallback

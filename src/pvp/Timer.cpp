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

// `PVP_TIMER_UPDATE(unitTarget)` — as the 3.80.2 client fires it, where it
// restarts a player's PvP timer:
//   - 0x141462FA0, its CGPlayer_C::SetPvpCooldownTimestamp, from the
//     PLAYER_FLAGS watcher of any player (0x14145F2D0) when a PvP bit
//     changes: not with PLAYER_FLAG_PVP_DESIRED (that clears the timer and
//     fires nothing), else unless PLAYER_FLAG_PVP_TIMER was set before and
//     still is. So the timer starting, and running out, fire it.
//   - 0x141420B10, the active player's post-create step, for the player
//     without PLAYER_FLAG_PVP_DESIRED, after it has entered the world
//     (CGGameUI::EnterWorld 0x14168FED0: PLAYER_LOGIN, PLAYER_ENTERING_WORLD).
// It fires for the unit's GUID, so once per token the unit has.
//
// 3.3.5 has the same function (FUN_PLAYER_SET_PVP_COOLDOWN_TIMESTAMP) and the
// same post-create step inline in CGPlayer_C::PostInitActivePlayer, after its
// own CGGameUI::EnterWorld, so each is post-hooked and the event fires under
// 3.80.2's test, before PLAYER_FLAGS_CHANGED as there. The post-create step
// runs at login only: a loading screen re-enables the player
// (CGPlayer_C::Reenable) and a /reload enters the world from
// CGGameUI::Initialize. IsPVPTimerRunning and GetPVPTimer give the new
// values when it fires.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "object/Object.h"

#include <cstdint>

namespace Pvp::Timer {

namespace {

constexpr const char *kName = "PVP_TIMER_UPDATE";
const Event::Custom::AutoReserve _reserve{kName};

uint32_t PlayerFlags(const void *player) {
    return Object::Read<uint32_t>(Object::Read<const uint8_t *>(player, Offsets::OFF_CGPLAYER_INFO),
                                  Offsets::OFF_PLAYER_FIELD_FLAGS);
}

void Fire(const void *player) {
    const int eventID = Event::Custom::Lookup(kName);
    if (eventID < 0)
        return;
    const uint64_t guid = Object::Guid(player);
    using SendUnitSignal_t = void(__cdecl *)(const uint64_t *guid, int eventID);
    reinterpret_cast<SendUnitSignal_t>(Offsets::FUN_SCRIPT_SEND_UNIT_SIGNAL)(&guid, eventID);
}

using SetCooldown_t = void(__fastcall *)(void *player, void *edx, uint32_t oldFlags);
SetCooldown_t g_setCooldownOriginal = nullptr;

void __fastcall SetCooldown_h(void *player, void *edx, uint32_t oldFlags) {
    g_setCooldownOriginal(player, edx, oldFlags);
    const uint32_t flags = PlayerFlags(player);
    if ((flags & Offsets::PLAYER_FLAG_PVP_DESIRED) != 0)
        return;
    if ((flags & Offsets::PLAYER_FLAG_PVP_TIMER) != 0 && (oldFlags & Offsets::PLAYER_FLAG_PVP_TIMER) != 0)
        return;
    Fire(player);
}

using PostInit_t = void(__fastcall *)(void *player, void *edx);
PostInit_t g_postInitOriginal = nullptr;

void __fastcall PostInit_h(void *player, void *edx) {
    g_postInitOriginal(player, edx);
    if ((PlayerFlags(player) & Offsets::PLAYER_FLAG_PVP_DESIRED) == 0)
        Fire(player);
}

const Game::HookAutoRegister _setCooldownHook{Offsets::FUN_PLAYER_SET_PVP_COOLDOWN_TIMESTAMP,
                                              reinterpret_cast<void *>(&SetCooldown_h),
                                              reinterpret_cast<void **>(&g_setCooldownOriginal)};
const Game::HookAutoRegister _postInitHook{Offsets::FUN_PLAYER_POST_INIT_ACTIVE_PLAYER,
                                           reinterpret_cast<void *>(&PostInit_h),
                                           reinterpret_cast<void **>(&g_postInitOriginal)};

} // namespace

} // namespace Pvp::Timer

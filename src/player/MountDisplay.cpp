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

// `PLAYER_MOUNT_DISPLAY_CHANGED` (no payload) — the player mounted,
// dismounted or changed mount, as the 3.80.2 client fires it. Ported from
// ClassicAPI's src/player/MountDisplay.cpp.
//
// 3.80.2 fires it at the end of its CGUnit_C::OnMountDisplayChanged
// (0x14149B000) for the active player, once the unit's mount display ID has
// changed; the player's own dismount (0x1414AF360) and SMSG_DISMOUNT
// (0x14148BBB0) both go through it with 0. 3.3.5's OnMountDisplayChanged is
// the same function, but its Dismount and SMSG_DISMOUNT clear the ID inline
// (see OFF_UNIT_MOUNT_DISPLAY_ID). So all three are post-hooked, and the
// event fires when the player's ID differs from before the call.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "object/Object.h"
#include "unit/Player.h"

#include <cstdint>

namespace Player::MountDisplay {

namespace {

constexpr const char *kName = "PLAYER_MOUNT_DISPLAY_CHANGED";
const Event::Custom::AutoReserve _reserve{kName};

int MountDisplayID(const void *unit) { return Object::Read<int32_t>(unit, Offsets::OFF_UNIT_MOUNT_DISPLAY_ID); }

void FireIfPlayerChanged(const void *unit, int before) {
    if (MountDisplayID(unit) != before && unit == Unit::LocalPlayer())
        Event::Custom::Fire(Event::Custom::Lookup(kName), "");
}

using OnMountDisplayChanged_t = void(__fastcall *)(void *unit, void *edx, int displayID);
OnMountDisplayChanged_t g_changedOriginal = nullptr;

void __fastcall OnMountDisplayChanged_h(void *unit, void *edx, int displayID) {
    const int before = MountDisplayID(unit);
    g_changedOriginal(unit, edx, displayID);
    FireIfPlayerChanged(unit, before);
}

using Dismount_t = void(__fastcall *)(void *unit, void *edx);
Dismount_t g_dismountOriginal = nullptr;

void __fastcall Dismount_h(void *unit, void *edx) {
    const int before = MountDisplayID(unit);
    g_dismountOriginal(unit, edx);
    FireIfPlayerChanged(unit, before);
}

using PacketHandler_t = int(__cdecl *)(void *param, int msgID, uint32_t time, void *msg);
PacketHandler_t g_packetOriginal = nullptr;

int __cdecl SmsgDismount_h(void *param, int msgID, uint32_t time, void *msg) {
    const void *player = Unit::LocalPlayer();
    const int before = player != nullptr ? MountDisplayID(player) : 0;
    const int result = g_packetOriginal(param, msgID, time, msg);
    if (player != nullptr)
        FireIfPlayerChanged(player, before);
    return result;
}

const Game::HookAutoRegister _changedHook{Offsets::FUN_UNIT_ON_MOUNT_DISPLAY_CHANGED,
                                          reinterpret_cast<void *>(&OnMountDisplayChanged_h),
                                          reinterpret_cast<void **>(&g_changedOriginal)};
const Game::HookAutoRegister _dismountHook{Offsets::FUN_UNIT_DISMOUNT, reinterpret_cast<void *>(&Dismount_h),
                                           reinterpret_cast<void **>(&g_dismountOriginal)};
const Game::HookAutoRegister _packetHook{Offsets::FUN_PACKET_SMSG_DISMOUNT,
                                         reinterpret_cast<void *>(&SmsgDismount_h),
                                         reinterpret_cast<void **>(&g_packetOriginal)};

} // namespace

} // namespace Player::MountDisplay

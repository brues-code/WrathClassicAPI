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

#include "Guid.h"
#include "Offsets.h"
#include "object/Object.h"

#include <cstdint>

namespace Unit {

// The local player's GUID; invalid before char select has logged in.
//
// The ObjectMgr slot is set only when the server's self-create update arrives
// (with the player object, after FrameXML and the addons have loaded). Until
// then the answer is the character char select logged in as
// (CGlueMgr::GetActive): the GUID sent in CMSG_PLAYER_LOGIN, so the same value
// the slot will hold. Both reads are main-thread TLS.
inline Guid::Pair LocalPlayerGuid() {
    using GetGuid_t = uint64_t(__cdecl *)();
    const Guid::Pair live = Guid::Split(
        reinterpret_cast<GetGuid_t>(static_cast<uintptr_t>(Offsets::FUN_LOCAL_PLAYER_GUID))());
    if (live.valid())
        return live;
    return Guid::Split(reinterpret_cast<GetGuid_t>(
        static_cast<uintptr_t>(Offsets::FUN_GLUEMGR_GET_ACTIVE_CHARACTER))());
}

// The local player's CGPlayer object — the pointer the engine's `__thiscall`
// player helpers (cost calculators, skill lookups, …) expect. Resolved the same
// way the engine's own script functions do: LocalPlayerGuid looked up with the
// PLAYER type mask. Returns nullptr until the object manager has created it.
inline void *LocalPlayer() {
    const Guid::Pair guid = LocalPlayerGuid();
    if (!guid.valid())
        return nullptr;
    return Guid::ResolveObject(guid, Offsets::OBJ_FLAGS_PLAYER);
}

// The player, or the vehicle the player drives: the active mover, where the
// player's geometry is measured from. nullptr until the player exists.
inline void *Mover() {
    void *mover = Object::ByGuid(Object::ReadGlobal<uint64_t>(Offsets::VAR_ACTIVE_MOVER_GUID), Offsets::OBJ_FLAGS_UNIT);
    return mover != nullptr ? mover : LocalPlayer();
}

// The local player is dead or a ghost, as the server's IsAlive sees it: no
// health, or PLAYER_FLAGS_GHOST (a released spirit is left with 1 health).
// True before the player exists.
inline bool LocalPlayerDeadOrGhost() {
    const auto *player = static_cast<const uint8_t *>(LocalPlayer());
    if (player == nullptr)
        return true;
    const auto *unitFields = *reinterpret_cast<const uint8_t *const *>(player + Offsets::OFF_UNIT_DESCRIPTOR);
    const auto *playerFields = *reinterpret_cast<const uint8_t *const *>(player + Offsets::OFF_CGPLAYER_INFO);
    if (unitFields == nullptr || playerFields == nullptr)
        return true;
    return *reinterpret_cast<const uint32_t *>(unitFields + Offsets::OFF_UNIT_FIELD_HEALTH) == 0 ||
           (*reinterpret_cast<const uint32_t *>(playerFields + Offsets::OFF_PLAYER_FIELD_FLAGS) &
            Offsets::PLAYER_FLAG_GHOST) != 0;
}

} // namespace Unit

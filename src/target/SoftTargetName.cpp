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

// The soft-target names: `softenemy`, `softfriend` and a `softinteract` unit
// show their overhead name as the target does, whatever the UnitName* cvars
// say. No cvar of their own: they follow SoftTargetEnemy / SoftTargetFriend /
// SoftTargetInteract.
//
// 3.80.2's name test (FUN_141378cf0): after the hidden-object checks and "a
// unit with a nameplate or a chat bubble has no name", the target and the
// three soft GUIDs show their name unless the object is the active player;
// only other objects get the per-type UnitName* rule.
//
// Here that rule is CGUnit_C::ShouldRenderName (vtable +0xD0), which the
// name draw asks every frame. A soft unit gets its target branch: CanSelect,
// then no name while the interface shows and the unit has a nameplate or a
// chat bubble (they carry the name), then 1. The active-player test does not
// apply: the player is never a soft unit. Game objects draw no overhead
// name, so only units get one.

#include "Game.h"
#include "Offsets.h"
#include "object/Object.h"
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"
#include "tick/FrameTick.h"

#include <cstdint>

namespace Target::SoftTargetName {

namespace {

using ShouldRenderName_t = uint32_t(__fastcall *)(void *unit, void *edx, uint32_t mask);
using CanSelect_t = int(__thiscall *)(void *unit);

ShouldRenderName_t g_original = nullptr;

// The soft units (FrameTick): enemy, friend, interact; 0 for a side that is
// off.
uint64_t g_soft[3] = {};

bool IsSoft(uint64_t guid) { return guid != 0 && (guid == g_soft[0] || guid == g_soft[1] || guid == g_soft[2]); }

// 0x00729CC3-0x00729CF8 and the target's `return 1`.
uint32_t __fastcall ShouldRenderName_h(void *unit, void *edx, uint32_t mask) {
    if (!IsSoft(Object::Guid(unit)))
        return g_original(unit, edx, mask);
    if (Object::Virtual<CanSelect_t>(unit, Offsets::OFF_CGOBJECT_VTBL_CAN_SELECT)(unit) == 0)
        return 0;
    if (Object::ReadGlobal<int>(Offsets::VAR_UI_VISIBLE) != 0 &&
        (Object::Read<void *>(unit, Offsets::OFF_UNIT_NAMEPLATE) != nullptr ||
         Object::Read<void *>(unit, Offsets::OFF_UNIT_CHAT_BUBBLE) != nullptr))
        return 0;
    return 1;
}

const Game::HookAutoRegister _hook{Offsets::FUN_CGUNIT_SHOULD_RENDER_NAME,
                                   reinterpret_cast<void *>(&ShouldRenderName_h),
                                   reinterpret_cast<void **>(&g_original)};

void OnFrameTick() {
    using SoftUnit::Side;
    g_soft[0] = SoftUnit::Enabled(Side::Enemy) ? SoftUnit::Get(Side::Enemy) : 0;
    g_soft[1] = SoftUnit::Enabled(Side::Friend) ? SoftUnit::Get(Side::Friend) : 0;
    g_soft[2] = SoftInteract::Get();
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrameTick};

} // namespace

} // namespace Target::SoftTargetName

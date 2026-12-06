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

// SoftTargetNameplateFriend / SoftTargetNameplateInteract — "Always show
// nameplates" for the soft friend and the soft interact unit, as the 3.80.2
// client's unit test (FUN_1415d54e0) applies them: with friendly nameplates
// off, the soft friend still gets its plate while SoftTargetNameplateFriend
// is on, and the soft interact unit while SoftTargetNameplateInteract is.
// The per-kind tests (pets, guardians, totems) and the engine's other rules
// still apply. Both are off by default, as in 3.80.2.
//
// 3.3.5's friendly switch is nameplateShowFriends, which
// CGUnit_C::ShouldShowNamePlate reads for each unit every frame. For those
// two units it reads as on for the length of the call.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "object/Object.h"
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"

#include <cstdint>

namespace Target::SoftTargetNameplate {

namespace {

using ShouldShow_t = int(__thiscall *)(void *unit, void *worldFrame, float *position);

ShouldShow_t g_original = nullptr;

CVar::Handle g_friend = nullptr;
CVar::Handle g_interact = nullptr;

bool On(CVar::Handle cvar) { return cvar != nullptr && CVar::Int(cvar) != 0; }

bool AlwaysShown(void *unit) {
    const uint64_t guid = Object::Guid(unit);
    return guid != 0 && ((On(g_friend) && guid == SoftUnit::Get(SoftUnit::Side::Friend)) ||
                         (On(g_interact) && guid == SoftInteract::Get()));
}

int __fastcall ShouldShow_h(void *unit, void * /*edx*/, void *worldFrame, float *position) {
    CVar::Handle showFriends = Object::ReadGlobal<CVar::Handle>(Offsets::VAR_CVAR_NAMEPLATE_SHOW_FRIENDS);
    if (showFriends == nullptr || CVar::Int(showFriends) != 0 || !AlwaysShown(unit))
        return g_original(unit, worldFrame, position);
    auto &value = *reinterpret_cast<int32_t *>(showFriends + Offsets::OFF_CVAR_INT_VALUE);
    value = 1;
    const int shown = g_original(unit, worldFrame, position);
    value = 0;
    return shown;
}

const Game::HookAutoRegister _hook{Offsets::FUN_UNIT_SHOULD_SHOW_NAMEPLATE, reinterpret_cast<void *>(&ShouldShow_h),
                                   reinterpret_cast<void **>(&g_original)};

void Register() {
    g_friend = CVar::Register("SoftTargetNameplateFriend", "Always show nameplates for soft friend target", "0");
    g_interact = CVar::Register("SoftTargetNameplateInteract", "Always show nameplates for soft interact target", "0");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Target::SoftTargetNameplate

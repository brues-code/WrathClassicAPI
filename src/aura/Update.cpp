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

// Sole owner of the hook on CGUnit_C::OnAuraUpdate
// (`Offsets::FUN_CGUNIT_ON_AURA_UPDATE`), the one writer of a unit's auras.
// A hook target may carry only one detour, so the features that read a unit
// after its auras change register nothing themselves: this module calls them
// in a fixed order once the engine's update has run.

#include "Game.h"
#include "Offsets.h"
#include "aura/Instance.h"
#include "spell/NotInterruptible.h"

#include <cstdint>

namespace Aura::Update {

namespace {

using OnAuraUpdate_t = void(__fastcall *)(uint8_t *unit, void *edx, void *msg, int updateAll);
OnAuraUpdate_t g_orig = nullptr;

void __fastcall OnAuraUpdate_h(uint8_t *unit, void *edx, void *msg, int updateAll) {
    g_orig(unit, edx, msg, updateAll);

    // 1. Number the auras. No Lua runs, so step 2's handlers read the new IDs.
    Aura::Instance::OnAuraUpdate(unit);

    // 2. Check again whether the unit's cast can be interrupted. Fires
    //    an event, so Lua runs.
    Spell::NotInterruptible::OnAuraUpdate(unit);
}

const Game::HookAutoRegister _hook{Offsets::FUN_CGUNIT_ON_AURA_UPDATE, reinterpret_cast<void *>(&OnAuraUpdate_h),
                                   reinterpret_cast<void **>(&g_orig)};

} // namespace

} // namespace Aura::Update

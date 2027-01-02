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

// `COMBO_TARGET_CHANGED` — as the 3.80.2 client fires it. Ported from
// ClassicAPI's src/target/ComboPoints.cpp.
//
// 3.80.2 fires it, with no payload, from a watcher on the player's combo-target
// field (0x14148ADF0). 3.3.5 keeps that target in CGGameUI instead, set by
// FUN_GAMEUI_UPDATE_COMBO_POINTS, so a post-hook there fires the event when
// the stored target is a different unit, after UNIT_COMBO_POINTS, when
// GetComboPoints already reads the new target.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"

#include <cstdint>

namespace Target::ComboTarget {

namespace {

constexpr const char *kName = "COMBO_TARGET_CHANGED";
const Event::Custom::AutoReserve _reserve{kName};

uint64_t ComboTarget() {
    return *reinterpret_cast<const uint64_t *>(static_cast<uintptr_t>(Offsets::VAR_COMBO_TARGET_GUID));
}

using Update_t = void(__cdecl *)(const uint64_t *target, uint32_t points);
Update_t g_original = nullptr;

void __cdecl Update_h(const uint64_t *target, uint32_t points) {
    const uint64_t before = ComboTarget();
    g_original(target, points);
    if (ComboTarget() != before)
        Event::Custom::Fire(Event::Custom::Lookup(kName), "");
}

const Game::HookAutoRegister _hook{Offsets::FUN_GAMEUI_UPDATE_COMBO_POINTS, reinterpret_cast<void *>(&Update_h),
                                   reinterpret_cast<void **>(&g_original)};

} // namespace

} // namespace Target::ComboTarget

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

// Nameplate dimming under soft targeting. CGNamePlateFrame::OnLayerUpdate
// dims every plate but the target's (alpha 0x7F) whenever there is a target.
// 3.80.2's plate update (FUN_14194e8b0) dims only under a locked target: a
// loose one (Target::Reason) leaves every plate at its no-target alpha, and
// the plates of the soft units are never dimmed (FUN_14194f0f0 counts them as
// selected). Without this, every SoftTargetForce pick dimmed the other plates
// while no target showed, flickering as the soft enemy moved.
//
// The engine keeps its own decision and its own write: the plate update's
// first SetFrameAlpha on its plate is that decision, and only that call is
// turned from dim to full. The plate's Lua OnUpdate runs after it, inside
// the same update, so an alpha it sets stays.

#include "Game.h"
#include "Offsets.h"
#include "object/Object.h"
#include "target/Reason.h"

#include <cstdint>

namespace Target::NameplateDim {

namespace {

using OnLayerUpdate_t = void(__fastcall *)(void *plate, void *edx, float elapsedSec);
using SetFrameAlpha_t = void(__fastcall *)(void *frame, void *edx, uint8_t alpha);

OnLayerUpdate_t g_updateOriginal = nullptr;
SetFrameAlpha_t g_alphaOriginal = nullptr;

// The plate whose next SetFrameAlpha is the engine's dim decision.
void *g_plate = nullptr;

bool Undimmed(void *plate) {
    return Reason::IsLoose() || Reason::IsSoftTarget(Object::Read<uint64_t>(plate, Offsets::OFF_NAMEPLATE_GUID));
}

void __fastcall OnLayerUpdate_h(void *plate, void *edx, float elapsedSec) {
    g_plate = plate;
    g_updateOriginal(plate, edx, elapsedSec);
    g_plate = nullptr;
}

void __fastcall SetFrameAlpha_h(void *frame, void *edx, uint8_t alpha) {
    if (frame != nullptr && frame == g_plate) {
        g_plate = nullptr;
        if (alpha == Offsets::NAMEPLATE_ALPHA_DIM && Undimmed(frame))
            alpha = Offsets::NAMEPLATE_ALPHA_FULL;
    }
    g_alphaOriginal(frame, edx, alpha);
}

const Game::HookAutoRegister _updateHook{Offsets::FUN_NAMEPLATE_ON_LAYER_UPDATE,
                                         reinterpret_cast<void *>(&OnLayerUpdate_h),
                                         reinterpret_cast<void **>(&g_updateOriginal)};
const Game::HookAutoRegister _alphaHook{Offsets::FUN_FRAME_SET_FRAME_ALPHA, reinterpret_cast<void *>(&SetFrameAlpha_h),
                                        reinterpret_cast<void **>(&g_alphaOriginal)};

} // namespace

} // namespace Target::NameplateDim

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

// A nameplate's alpha, as 3.80.2's plate update works it out each frame
// (FUN_14194e8b0):
//   - a plate is selected when its unit is the target or a soft target
//     (FUN_14194f0f0). Only a locked target dims the plates that are not
//     selected: under a loose one (Target::Reason) every plate keeps its
//     no-target alpha;
//   - in that no-target alpha, a plate that is not selected and whose unit
//     the player (or what the player drives) does not have in line of sight
//     (Unit::Sight, without the camera) takes nameplateOccludedAlphaMult
//     times it (registered at 0x140196f50, the help text below);
//   - the plate's alpha then moves to the new value, each frame
//     clamp(elapsed * 0.25 * 60) of the way (FUN_14194e040 at 0x14415b994:
//     25% at 60 fps).
// Occlusion is opt-in: nameplateOccludedAlphaMult defaults to 1 here (3.80.2:
// 0.4), and at 1 nothing is tested. The alpha moves only into the occluded
// alpha and back out of it, until it is there; every other change is the
// engine's, at once, as without occlusion.
// 3.3.5 decides the alpha itself in CGNamePlateFrame::OnLayerUpdate: no
// target and the target's plate full, the others dimmed (alpha 0x7F). That
// decision is the update's first SetFrameAlpha on its plate, and only that
// write is turned into 3.80.2's alpha here; the plate's Lua OnUpdate runs
// after it, inside the same update, so an alpha it sets stays. A plate that
// shows a new unit takes its alpha at once. The written alpha is rounded,
// where 3.80.2 cuts it (and so never quite reaches 255).
// Not in 3.3.5, so not here: the distance alphas (nameplateMinAlpha and
// the rest), widget-only plates (always selected in 3.80.2) and an active
// player flag (0x2000) that skips the line-of-sight test.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "frame/Lifetime.h"
#include "nameplate/Focus.h"
#include "object/Object.h"
#include "target/Reason.h"
#include "unit/Player.h"
#include "unit/Sight.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>

namespace NamePlate::Alpha {

namespace {

using OnLayerUpdate_t = void(__fastcall *)(void *plate, void *edx, float elapsedSec);
using SetFrameAlpha_t = void(__fastcall *)(void *frame, void *edx, uint8_t alpha);

constexpr float kGlideRate = 0.25f;
constexpr float kSettled = 0.5f / 255.0f;

struct Shown {
    uint64_t guid;
    float alpha;
    bool away; // occluded, or moving back from it
};

OnLayerUpdate_t g_updateOriginal = nullptr;
SetFrameAlpha_t g_alphaOriginal = nullptr;
CVar::Handle g_occludedMult = nullptr;

// The plate whose next SetFrameAlpha is the engine's decision, and the
// update's elapsed time.
void *g_plate = nullptr;
float g_elapsed = 0.0f;

std::unordered_map<const void *, Shown> g_shown;

float Clamp01(float v) { return std::min(std::max(v, 0.0f), 1.0f); }

// The engine's decision, as 3.80.2 decides: dimmed only under a locked
// target, and in the no-target alpha, occluded or not.
float Decide(uint64_t guid, uint8_t engine, bool &occluded) {
    occluded = false;
    const bool undimmed = engine == Offsets::NAMEPLATE_ALPHA_FULL ||
                          (engine == Offsets::NAMEPLATE_ALPHA_DIM &&
                           (Target::Reason::IsLoose() || Target::Reason::IsSoftTarget(guid)));
    if (!undimmed)
        return engine / 255.0f;
    const float mult = Clamp01(CVar::Float(g_occludedMult));
    if (mult == 1.0f || Focus::Rank(guid) != 0 || Unit::Sight::Sees(guid, Unit::Mover(), false))
        return 1.0f;
    occluded = true;
    return mult;
}

uint8_t Show(const void *plate, uint64_t guid, float target, bool occluded) {
    Shown &s = g_shown[plate];
    if (s.guid != guid) {
        s = Shown{guid, target, occluded};
    } else if (occluded || s.away) {
        const float k = Clamp01(g_elapsed * kGlideRate * 60.0f);
        s.alpha = (1.0f - k) * s.alpha + k * target;
        s.away = occluded || std::fabs(s.alpha - target) >= kSettled;
        if (!s.away)
            s.alpha = target;
    } else {
        s.alpha = target;
    }
    return static_cast<uint8_t>(s.alpha * 255.0f + 0.5f);
}

void __fastcall OnLayerUpdate_h(void *plate, void *edx, float elapsedSec) {
    g_plate = plate;
    g_elapsed = elapsedSec;
    g_updateOriginal(plate, edx, elapsedSec);
    g_plate = nullptr;
}

void __fastcall SetFrameAlpha_h(void *frame, void *edx, uint8_t alpha) {
    if (frame != nullptr && frame == g_plate) {
        g_plate = nullptr;
        const uint64_t guid = Object::Read<uint64_t>(frame, Offsets::OFF_NAMEPLATE_GUID);
        bool occluded;
        const float target = Decide(guid, alpha, occluded);
        alpha = Show(frame, guid, target, occluded);
    }
    g_alphaOriginal(frame, edx, alpha);
}

const Game::HookAutoRegister _updateHook{Offsets::FUN_NAMEPLATE_ON_LAYER_UPDATE,
                                         reinterpret_cast<void *>(&OnLayerUpdate_h),
                                         reinterpret_cast<void **>(&g_updateOriginal)};
const Game::HookAutoRegister _alphaHook{Offsets::FUN_FRAME_SET_FRAME_ALPHA, reinterpret_cast<void *>(&SetFrameAlpha_h),
                                        reinterpret_cast<void **>(&g_alphaOriginal)};

void OnFrameDestroyed(void *frame) { g_shown.erase(frame); }

const Frame::Lifetime::OnDestroyed _destroyed{&OnFrameDestroyed};

void Register() {
    g_occludedMult = CVar::Register("nameplateOccludedAlphaMult", "Alpha multiplier of nameplates for occluded targets.",
                                    "1");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace NamePlate::Alpha

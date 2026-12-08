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

// cameraFov — the world camera's field of view in degrees, as 3.80.2 has it
// (registered at 0x1401a5500; default 90, help "Default camera field of
// view"). Its change callback (0x141b555d0) sets a value outside 50..90 to
// the nearest end, and puts the value, in radians, into the live camera at
// once (FUN_141b65870: camera +0x40 = degrees * pi / 180).
//
// 3.3.5's world camera takes 90 degrees when CGWorldFrame makes it, and
// nothing in the world changes it after. So the change callback writes the
// live camera, and a camera made later starts from the cvar too.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"

#include <cstdio>
#include <cstdlib>

namespace Camera::Fov {

namespace {

constexpr float kMin = 50.0f;
constexpr float kMax = 90.0f;
constexpr float kDegreesToRadians = 0.017453292f;

CVar::Handle g_fov = nullptr;

void Apply(uint8_t *camera, float degrees) {
    if (camera != nullptr)
        *reinterpret_cast<float *>(camera + Offsets::OFF_CAMERA_FIELD_OF_VIEW) = degrees * kDegreesToRadians;
}

uint8_t *LiveCamera() {
    auto *worldFrame = *reinterpret_cast<uint8_t **>(static_cast<uintptr_t>(Offsets::VAR_WORLD_FRAME));
    return worldFrame != nullptr ? *reinterpret_cast<uint8_t **>(worldFrame + Offsets::OFF_WORLD_FRAME_CAMERA)
                                 : nullptr;
}

bool __cdecl OnChange(CVar::Handle cvar, const char *, const char *value, void *) {
    const float degrees = static_cast<float>(std::atof(value != nullptr ? value : ""));
    if (degrees < kMin || degrees > kMax) {
        char clamped[16];
        std::snprintf(clamped, sizeof(clamped), "%g", degrees < kMin ? kMin : kMax);
        CVar::Set(cvar, clamped, true);
        return false;
    }
    Apply(LiveCamera(), degrees);
    return true;
}

using Constructor_t = uint8_t *(__thiscall *)(uint8_t *camera);
Constructor_t g_original = nullptr;

uint8_t *__fastcall Constructor_h(uint8_t *camera, void * /*edx*/) {
    uint8_t *made = g_original(camera);
    if (g_fov != nullptr)
        Apply(made, CVar::Float(g_fov));
    return made;
}

const Game::HookAutoRegister _hook{Offsets::FUN_CGCAMERA_CONSTRUCTOR, reinterpret_cast<void *>(&Constructor_h),
                                   reinterpret_cast<void **>(&g_original)};

void Register() { g_fov = CVar::Register("cameraFov", "Default camera field of view", "90", &OnChange); }

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Camera::Fov

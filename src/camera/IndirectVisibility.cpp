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

// cameraIndirectVisibility / cameraIndirectOffset, as 3.80.2 has them
// (CGCamera_ProbeIndirectVisibility 0x141b5e280 with its probe
// FUN_141b5d8e0; cvars at 0x1401a6580 / 0x1401a6640). Ported from
// ClassicAPI's camera/Collision.cpp.
//
// When something cuts the camera's boom short and the wanted distance is at
// least a yard past the cut one, four probes start beside the character:
// above it (cameraIndirectOffset along the camera's up row, and at least 2.5
// yards up; not under a ceiling), left and right of it (cameraIndirectOffset
// plus the object's scale along the left row), and low (5/6 yard up, only
// for an eye above that). Each sweeps from the eye height over the
// character to its start (pulled back 0.2 yard short of a hit), and from
// there to the eye at the wanted distance (0.2 yard past it). The first
// probe with both legs clear whose distance is over a yard past the cut one
// puts the camera at that distance and clears the boom hit: the character
// stays seen around the thing in the way, so a pole, a tree or a doorframe
// does not pull the camera in.
//
// 3.3.5's boom is CGCamera::CollideCameraWithWorld, which is hooked: after
// it cut the distance, the probes run with its own eye height, its sweep
// mask and its eye placement.
//
// 3.80.2 turns it on by default. Here it is off by default, so the camera
// behaves as it always has until it is turned on.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "object/Object.h"

#include <cmath>
#include <cstdint>

namespace Camera::IndirectVisibility {

namespace {

constexpr float kMinExtent = 0.001f;
constexpr float kProbeMargin = 0.2f;
constexpr float kProbeMinUp = 2.5f;
constexpr float kProbeLow = 0.8333333f;
constexpr float kProbeGain = 1.0f; // a probe must beat the cut distance by a yard

CVar::Handle g_enabled = nullptr;
CVar::Handle g_offset = nullptr;

struct Vec {
    float x, y, z;
};

Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float Length(Vec v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

Vec Row(void *camera, uintptr_t slot) {
    using Row_t = Vec *(__thiscall *)(void *camera, Vec *out);
    auto **vtable = *reinterpret_cast<void ***>(camera);
    Vec out{};
    reinterpret_cast<Row_t>(vtable[slot / 4])(camera, &out);
    return out;
}

Vec Eye(void *camera, Vec top, float distance, const Vec &offset) {
    using GetPosition_t = Vec *(__thiscall *)(void *camera, Vec *out, const Vec *target, float distance,
                                              const Vec *offset);
    Vec out{};
    reinterpret_cast<GetPosition_t>(Offsets::FUN_CAMERA_GET_POSITION)(camera, &out, &top, distance, &offset);
    return out;
}

// World::Intersect with the hit fraction in 0..1; false for no hit.
bool Sweep(Vec start, Vec end, uint32_t mask, float &t) {
    using Intersect_t = bool(__cdecl *)(const Vec *start, const Vec *end, Vec *hit, float *t, uint32_t flags,
                                        void *debug);
    Vec hit{};
    t = 1.0f;
    if (!reinterpret_cast<Intersect_t>(Offsets::FUN_WORLD_INTERSECT)(&start, &end, &hit, &t, mask, nullptr) ||
        t > 1.0f)
        return false;
    if (t < 0.0f)
        t = 0.0f;
    return true;
}

// FUN_141b5d8e0 for one start point: true when both legs are clear, with the
// eye's distance from the top in `distance`.
bool Probe(Vec top, Vec start, Vec eye, uint32_t mask, float &distance) {
    Vec v = start - top;
    const float length = Length(v);
    if (length < kMinExtent)
        return false;
    v = v * (1.0f / length);
    float t;
    if (Sweep(top, start, mask, t)) {
        const float reach = t * length;
        if (reach <= kProbeMargin)
            return false;
        start = top + v * (reach - kProbeMargin);
    }
    Vec w = eye - start;
    const float leg = Length(w);
    if (leg < kMinExtent)
        return false;
    w = w * (1.0f / leg);
    if (Sweep(start, eye + w * kProbeMargin, mask, t))
        return false;
    distance = Length(eye - top);
    return true;
}

float TargetScale(const uint8_t *camera) {
    const uint64_t guid = *reinterpret_cast<const uint64_t *>(camera + Offsets::OFF_CAMERA_TARGET_GUID);
    const auto *object = static_cast<const uint8_t *>(Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT));
    if (object == nullptr)
        return 0.0f;
    const auto *fields = *reinterpret_cast<const uint8_t *const *>(object + Offsets::OFF_OBJECT_DESCRIPTORS);
    return fields != nullptr ? *reinterpret_cast<const float *>(fields + Offsets::OFF_OBJECT_FIELD_SCALE_X) : 0.0f;
}

// CGCamera_ProbeIndirectVisibility: true when it set `distance`.
bool Probes(uint8_t *camera, Vec feet, float height, const Vec &offset, uint32_t state, float &distance) {
    const float wanted = *reinterpret_cast<const float *>(camera + Offsets::OFF_CAMERA_DISTANCE);
    if (wanted - distance < kProbeGain)
        return false;
    const uint32_t mask = reinterpret_cast<uint32_t(__cdecl *)()>(Offsets::FUN_CAMERA_GET_COLLISION_FLAGS)();
    const Vec left = Row(camera, Offsets::VTBL_CAMERA_LEFT);
    const Vec up = Row(camera, Offsets::VTBL_CAMERA_UP);
    const float reach = CVar::Float(g_offset);
    const float side = reach + TargetScale(camera);
    const Vec top{feet.x, feet.y, feet.z + height};
    const Vec eye = Eye(camera, top, wanted, offset);
    for (int i = 0; i < 4; ++i) {
        Vec start;
        if (i == 0) {
            if ((state & Offsets::CAMERA_STATE_HEIGHT_COLLISION) != 0)
                continue;
            start = feet + up * reach;
            start.z += height > kProbeMinUp ? height : kProbeMinUp;
        } else if (i == 1 || i == 2) {
            start = feet + left * (i == 1 ? side : -side);
        } else {
            if (height <= kProbeLow)
                continue;
            start = {feet.x, feet.y, feet.z + kProbeLow};
        }
        float probed = 0.0f;
        if (Probe(top, start, eye, mask, probed) && distance + kProbeGain < probed) {
            distance = probed < wanted ? probed : wanted;
            return true;
        }
    }
    return false;
}

using Collide_t = uint32_t(__thiscall *)(void *camera, const Vec *target, float *distance, float *height,
                                         const Vec *offset, float liquid, float *extent);
Collide_t g_original = nullptr;

uint32_t __fastcall Collide_h(uint8_t *camera, void * /*edx*/, const Vec *target, float *distance, float *height,
                              const Vec *offset, float liquid, float *extent) {
    uint32_t state = g_original(camera, target, distance, height, offset, liquid, extent);
    if (g_enabled != nullptr && CVar::Int(g_enabled) != 0 &&
        (state & Offsets::CAMERA_STATE_DISTANCE_COLLISION) != 0 &&
        Probes(camera, *target, *height, *offset, state, *distance))
        state &= ~static_cast<uint32_t>(Offsets::CAMERA_STATE_DISTANCE_COLLISION);
    return state;
}

const Game::HookAutoRegister _hook{Offsets::FUN_CAMERA_COLLIDE_WITH_WORLD, reinterpret_cast<void *>(&Collide_h),
                                   reinterpret_cast<void **>(&g_original)};

void Register() {
    g_enabled = CVar::Register("cameraIndirectVisibility", nullptr, "0");
    g_offset = CVar::Register("cameraIndirectOffset", nullptr, "6.000000");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Camera::IndirectVisibility

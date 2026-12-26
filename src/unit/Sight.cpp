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

// Line of sight as 3.80.2 tests it for soft targeting and for the nameplates'
// occlusion (FUN_1405f48b0, cache FUN_1405f4fe0, test FUN_1405f4940):
//   - each end is a body (FUN_1405f46e0): its position, a radius, and a
//     height 80% of the way up its model's box times its scale. An object
//     that is not a unit stands 2 high, and a flat box twice its scale;
//   - from the viewer: when both are units in melee range (FUN_1414c71e0,
//     CGUnit_C::IsInMeleeRange's formula), or when the two bodies overlap,
//     the target is in sight, from the camera too. Past 150 yards it is out
//     of sight. Otherwise a ray goes from the viewer's height to the
//     target's; on a hit both heights halve and the ray goes again, while one
//     is above 3;
//   - from the camera: in sight when the camera is inside the target's body,
//     out of sight past 150 yards, otherwise the same rays to the target's
//     height, which halves;
//   - a ray that hits the target itself is clear. 3.3.5's trace
//     (WORLD_TRACE_LOS) never hits a unit, so that needs nothing here;
//   - the answers are kept per target for 50 to 55 ms, a random time each
//     round. The viewer's and the camera's are worked out apart, each when it
//     is first asked for in the round.
// 3.80.2's body radius is a model value 3.3.5 does not have. Here it is half
// the larger width of the box.

#include "unit/Sight.h"

#include "Offsets.h"
#include "object/Object.h"
#include "time/Clock.h"
#include "unit/Position.h"

#include <algorithm>
#include <iterator>
#include <random>
#include <unordered_map>

namespace Unit::Sight {

namespace {

using Object::Read;

using Intersect_t = bool(__cdecl *)(const float *start, const float *end, float *hit, float *t,
                                    uint32_t flags, void *debug);
using UnitPair_t = bool(__thiscall *)(void *unit, void *other);
using FloatVirtual_t = float(__thiscall *)(void *object);
using GetModel_t = void *(__thiscall *)(void *object);
using GetBox_t = float *(__thiscall *)(void *model, float *out);

constexpr float kMaxDistance = 150.0f;
constexpr float kMinHeight = 3.0f;
constexpr float kBodyHeight = 0.8f;
constexpr float kObjectHeight = 2.0f;
constexpr float kFlat = 2.3841858e-07f;
constexpr uint32_t kSweepMs = 1000;

struct Body {
    void *object;
    void *unit; // the object when it is a unit
    float pos[3];
    float radius;
    float height;
};

struct Answers {
    uint32_t expires;
    bool viewerDone, viewerSees;
    bool cameraDone, cameraSees;
};

std::unordered_map<uint64_t, Answers> g_answers;
uint32_t g_lastSweep = 0;
std::minstd_rand g_random;

bool IsUnit(const void *object) {
    const int type = Object::TypeId(object);
    return type == Offsets::OBJECT_TYPE_UNIT || type == Offsets::OBJECT_TYPE_PLAYER;
}

bool ReadBody(void *object, Body &b) {
    Box box;
    if (!Position::Read(object, b.pos) || !ReadBox(object, box))
        return false;
    b.object = object;
    b.unit = IsUnit(object) ? object : nullptr;
    b.radius = box.radius;
    if (b.unit == nullptr)
        b.height = kObjectHeight;
    else if (box.height < kFlat)
        b.height = 2.0f * Object::Virtual<FloatVirtual_t>(object, Offsets::OFF_CGOBJECT_VTBL_GET_TRUE_SCALE)(object);
    else
        b.height = box.base + kBodyHeight * box.height;
    return true;
}

const float *CameraPosition() {
    const auto *worldFrame = Object::ReadGlobal<const uint8_t *>(Offsets::VAR_WORLD_FRAME);
    const auto *camera = worldFrame ? Read<const uint8_t *>(worldFrame, Offsets::OFF_WORLD_FRAME_CAMERA) : nullptr;
    return camera ? reinterpret_cast<const float *>(camera + Offsets::OFF_CAMERA_POSITION) : nullptr;
}

bool ClearRay(const float *start, const float *end) {
    float hit[3];
    float t = 1.0f;
    return !reinterpret_cast<Intersect_t>(Offsets::FUN_WORLD_INTERSECT)(start, end, hit, &t, Offsets::WORLD_TRACE_LOS,
                                                                        nullptr);
}

float FlatDistSq(const float *a, const float *b) {
    const float dx = a[0] - b[0], dy = a[1] - b[1];
    return dx * dx + dy * dy;
}

bool WithinReach(const float *a, const float *b) {
    const float dz = a[2] - b[2];
    return FlatDistSq(a, b) + dz * dz < kMaxDistance * kMaxDistance;
}

void TestViewer(Answers &a, const Body &viewer, const Body &target) {
    a.viewerDone = true;
    const float reach = target.radius + viewer.radius;
    if (viewer.pos[2] < target.pos[2] + target.height && target.pos[2] < viewer.pos[2] + viewer.height &&
        FlatDistSq(viewer.pos, target.pos) < reach * reach) {
        a.viewerSees = a.cameraSees = a.cameraDone = true;
        return;
    }
    if (!WithinReach(viewer.pos, target.pos))
        return;
    float viewerHeight = viewer.height, targetHeight = target.height;
    do {
        const float start[3] = {viewer.pos[0], viewer.pos[1], viewer.pos[2] + viewerHeight};
        const float end[3] = {target.pos[0], target.pos[1], target.pos[2] + targetHeight};
        if (ClearRay(start, end)) {
            a.viewerSees = true;
            return;
        }
        viewerHeight *= 0.5f;
        targetHeight *= 0.5f;
    } while (viewerHeight > kMinHeight || targetHeight > kMinHeight);
}

void TestCamera(Answers &a, const Body &target) {
    a.cameraDone = true;
    const float *camera = CameraPosition();
    if (camera == nullptr)
        return;
    if (camera[2] > target.pos[2] && camera[2] < target.pos[2] + target.height &&
        FlatDistSq(camera, target.pos) < target.radius * target.radius) {
        a.cameraSees = true;
        return;
    }
    if (!WithinReach(camera, target.pos))
        return;
    float targetHeight = target.height;
    do {
        const float end[3] = {target.pos[0], target.pos[1], target.pos[2] + targetHeight};
        if (ClearRay(camera, end)) {
            a.cameraSees = true;
            return;
        }
        targetHeight *= 0.5f;
    } while (targetHeight > kMinHeight);
}

// 52.5 ms give or take 2.5, cut to whole milliseconds.
uint32_t RoundMs() {
    std::uniform_real_distribution<float> spread(-1.0f, 1.0f);
    return static_cast<uint32_t>(spread(g_random) * 2.5f + 52.5f);
}

bool Expired(uint32_t now, uint32_t expires) { return static_cast<int32_t>(now - expires) >= 0; }

void Sweep(uint32_t now) {
    if (now - g_lastSweep < kSweepMs)
        return;
    g_lastSweep = now;
    for (auto it = g_answers.begin(); it != g_answers.end();)
        it = Expired(now, it->second.expires + kSweepMs) ? g_answers.erase(it) : std::next(it);
}

Answers &Current(uint64_t guid) {
    const uint32_t now = Time::Clock::NowMs();
    Sweep(now);
    auto [it, added] = g_answers.try_emplace(guid);
    Answers &a = it->second;
    if (added || Expired(now, a.expires))
        a = Answers{now + RoundMs()};
    return a;
}

} // namespace

bool ReadBox(void *object, Box &box) {
    void *model = Object::Virtual<GetModel_t>(object, Offsets::OFF_CGOBJECT_VTBL_GET_MODEL)(object);
    if (model == nullptr)
        return false;
    const uint8_t *shared = Read<const uint8_t *>(model, Offsets::OFF_M2MODEL_SHARED_PTR);
    if (shared == nullptr || (Read<uint32_t>(shared, Offsets::OFF_M2SHARED_FLAGS) & Offsets::M2SHARED_LOADED) == 0)
        return false;
    float raw[6];
    const float *b = reinterpret_cast<GetBox_t>(Offsets::FUN_M2MODEL_GET_BOUNDING_BOX)(model, raw);
    if (b == nullptr)
        return false;
    const float scale = Object::Virtual<FloatVirtual_t>(object, Offsets::OFF_CGOBJECT_VTBL_GET_TRUE_SCALE)(object);
    box.radius = 0.5f * std::max(b[3] - b[0], b[4] - b[1]) * scale;
    box.base = b[2] * scale;
    box.height = (b[5] - b[2]) * scale;
    return true;
}

bool Sees(uint64_t guid, void *viewer, bool orCamera) {
    void *object = Object::ByGuid(guid, Offsets::OBJ_FLAGS_OBJECT);
    Body target;
    if (object == nullptr || !ReadBody(object, target))
        return false;
    Answers &a = Current(guid);
    if ((viewer != nullptr && !a.viewerDone) || (orCamera && !a.cameraDone)) {
        Body from;
        const bool haveViewer = viewer != nullptr && ReadBody(viewer, from);
        if (haveViewer && from.unit != nullptr && target.unit != nullptr &&
            reinterpret_cast<UnitPair_t>(Offsets::FUN_UNIT_IS_IN_MELEE_RANGE)(from.unit, target.unit)) {
            a = Answers{a.expires, true, true, true, true};
        } else {
            if (haveViewer && !a.viewerDone)
                TestViewer(a, from, target);
            if (orCamera && !a.cameraDone)
                TestCamera(a, target);
        }
    }
    return a.viewerSees || (orCamera && a.cameraSees);
}

} // namespace Unit::Sight

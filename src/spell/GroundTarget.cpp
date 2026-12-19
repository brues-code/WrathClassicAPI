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

// Ground spells placed without a click, as 3.80.2's cast and use functions
// place them (CastSpellByName FUN_141756f10, CastSpellByID FUN_141757490,
// C_Item.UseItemByName FUN_141ba12e0, UseInventoryItem FUN_1419be400), at a
// unit or at the cursor. 3.80.2 marks the cast's options with what the target
// argument names: "unit given" (+0x1F) when it is a non-empty token that
// resolves, "at cursor" (+0x20) for "cursor" in any case, which casts with no
// unit; any other token that does not resolve casts nothing. UseAction
// (FUN_141760580) marks neither.
//
// At a unit: when the cast core (FUN_1413d2af0) leaves a spell waiting for
// targets and the cast was "unit given", it binds the spell's ground point at
// the unit (position FUN_140287b80, transport FUN_1402040d0, terrain click
// FUN_1413d4cd0), set on the floor under it (FUN_141596180: the highest
// ground from 20 yd below the unit up to 10 yd above it, under any ceiling
// there). So `/cast [@player] Death and Decay` drops it at your feet and
// `/cast [@focus] Blizzard` on your focus. A unit the client holds no object
// for leaves the spell waiting for a click.
//
// At the cursor: the cast lands at the cursor's ground point. So
// `/cast [@cursor] Blizzard`, a secure button with unit "cursor", and
// `/use [@cursor] item` place the circle without a click. Ported from
// ClassicAPI's spell/Placement.cpp, which follows 3.80.2's at-cursor cast:
//   - nothing under the cursor cancels the cast with SPELL_FAILED_NOT_HERE;
//   - a spell that wants a unit or an item is cancelled: "cursor" names no
//     unit;
//   - with spellClampingEnable (default on), a point past the spell's max
//     range is pulled back to ground within it, and one nearer than its min
//     range (but not nearer than spellClampingMinRange, 1.75 yd when 0) is
//     pushed out to it (FUN_1411948b0, FUN_141195430, FUN_141194f10).
//
// 3.3.5's four functions read the target with Script_GetGUIDFromToken,
// which refuses "cursor", and cast a ground spell given a unit by waiting for
// a click like any other. Each is hooked. Any spell already waiting for a
// target is cancelled first (as a new cast does; without it, a cast of the
// spell already waiting would only cancel it). With "cursor" at argument 2
// the target is dropped; with a unit it stays. Then the engine's own function
// runs, and a ground spell it leaves waiting is bound through
// Spell_C_HandleTerrainClick: at a unit, its position (in its transport's
// space while it rides one, as the cast keeps it); at the cursor, where a
// click would bind it, the world frame's default-action pick at the mouse
// (which tests only the ground while a spell waits for one). The pick is
// taken with the cursor counted as shown, so a cast under mouselook lands
// where the hidden cursor is.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "object/Object.h"
#include "unit/Player.h"
#include "unit/Position.h"
#include "unit/Resolve.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace Spell::GroundTarget {

namespace {

constexpr uint64_t kGlobalTypeMask = 0xFFF0000000000000ull;
constexpr uint64_t kTypeMoTransport = 0x1FC0000000000000ull;
constexpr int kMouseButtonLeft = 1;

struct TerrainClick {
    uint64_t transport;
    float point[3];
    int button;
};

CVar::Handle g_clampEnable = nullptr;
CVar::Handle g_clampMinRange = nullptr;

template <typename T>
T &Global(uintptr_t address) {
    return *reinterpret_cast<T *>(address);
}

void *TargetingCast() { return Global<void *>(Offsets::VAR_SPELL_TARGETING_CAST); }

void StopTargeting() { reinterpret_cast<void(__cdecl *)()>(Offsets::FUN_SPELL_STOP_TARGETING)(); }

// Cancels the waiting spell with `reason` shown, as a failed cast shows it.
void FailTargeting(int reason) {
    using CancelSpell_t = void(__cdecl *)(void *cast, bool stopRecast, bool notifyServer, int reason);
    if (void *cast = TargetingCast())
        reinterpret_cast<CancelSpell_t>(Offsets::FUN_SPELL_CANCEL_SPELL)(cast, true, true, reason);
}

float Distance(const float a[3], const float b[3]) {
    const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// The first ground on the line from `p` to `drop` yards below it.
bool GroundBelow(const float p[3], float drop, float out[3]) {
    using Intersect_t = bool(__cdecl *)(const float *start, const float *end, float *hit, float *t, uint32_t flags,
                                        void *debug);
    const float end[3] = {p[0], p[1], p[2] - drop};
    float t = 1.0f;
    return reinterpret_cast<Intersect_t>(Offsets::FUN_WORLD_INTERSECT)(p, end, out, &t, Offsets::WORLD_TRACE_LOS,
                                                                       nullptr);
}

// 3.80.2's floor under a unit at `p`, to 20 yd below it. 3.80.2 also takes a
// floor up to 10 yd above, under any ceiling; a unit stands on its floor, so
// the trace starts just above its feet, which also keeps a floor overhead
// (a balcony, a bridge) out.
void SnapToFloor(float p[3]) {
    const float above[3] = {p[0], p[1], p[2] + 0.5f};
    float floor[3];
    if (GroundBelow(above, 20.5f, floor))
        std::memcpy(p, floor, sizeof(floor));
}

// 3.80.2's at-cursor range clamp, from the ray's near point `rayNear`.
void ClampToRange(const float rayNear[3], float point[3]) {
    if (g_clampEnable == nullptr || CVar::Int(g_clampEnable) == 0)
        return;
    void *player = Unit::LocalPlayer();
    void *cast = TargetingCast();
    float caster[3];
    if (player == nullptr || cast == nullptr || !Unit::Position::Read(player, caster))
        return;
    using GetSpellRange_t = void(__cdecl *)(void *caster, int spellID, float *min, float *max, void *target);
    const int spellID = *reinterpret_cast<const int *>(static_cast<const uint8_t *>(cast) +
                                                       Offsets::OFF_PENDING_CAST_SPELL_ID);
    float minRange = 0.0f, maxRange = 0.0f;
    reinterpret_cast<GetSpellRange_t>(Offsets::FUN_SPELL_GET_RANGE)(player, spellID, &minRange, &maxRange, nullptr);
    if (maxRange <= 0.0f)
        return;
    const float dist = Distance(point, caster);

    if (dist > maxRange) {
        // Q: the ray's point at the caster's depth, the plane taken square to
        // the ray (3.80.2 squares it to the camera's forward).
        const float ray[3] = {point[0] - rayNear[0], point[1] - rayNear[1], point[2] - rayNear[2]};
        const float len2 = ray[0] * ray[0] + ray[1] * ray[1] + ray[2] * ray[2];
        if (len2 <= 0.0f)
            return;
        const float k = ((caster[0] - rayNear[0]) * ray[0] + (caster[1] - rayNear[1]) * ray[1] +
                         (caster[2] - rayNear[2]) * ray[2]) /
                        len2;
        const float q[3] = {rayNear[0] + ray[0] * k, rayNear[1] + ray[1] * k, rayNear[2] + ray[2] * k};
        float u[3] = {point[0] - q[0], point[1] - q[1], point[2] - q[2]};
        const float ulen = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
        if (ulen <= 0.0f)
            return;
        for (float &c : u)
            c /= ulen;

        auto groundAt = [&](float s, float out[3]) {
            const float p[3] = {q[0] + u[0] * s, q[1] + u[1] * s, q[2] + u[2] * s};
            return GroundBelow(p, 50.0f, out);
        };
        float s = maxRange - 0.001f;
        for (int step = 0; step < 15 && s > 0.0f; ++step) {
            float ground[3];
            if (!groundAt(s, ground) || Distance(ground, caster) > maxRange - 0.001f) {
                s -= 1.0f;
                continue;
            }
            if (Distance(ground, caster) < minRange + 0.001f)
                return;
            std::memcpy(point, ground, sizeof(ground));
            while (++step < 15 && maxRange - Distance(point, caster) > 0.1f) {
                float next[3];
                if (!groundAt(s + 0.05f, next) || Distance(next, caster) > maxRange - 0.001f)
                    break;
                s += 0.05f;
                std::memcpy(point, next, sizeof(next));
            }
            return;
        }
        return;
    }

    float floor = g_clampMinRange != nullptr ? CVar::Float(g_clampMinRange) : 0.0f;
    if (floor == 0.0f)
        floor = 1.75f;
    if (minRange > 0.0f && dist < minRange && dist >= floor) {
        // Out along the caster-to-hit line, level, to just past min range.
        const float dx = point[0] - caster[0], dy = point[1] - caster[1];
        const float flat = std::sqrt(dx * dx + dy * dy);
        if (flat <= 0.0f)
            return;
        const float r = (minRange + 0.001f) / flat;
        const float above[3] = {caster[0] + dx * r, caster[1] + dy * r, point[2] + 25.0f};
        float ground[3];
        if (GroundBelow(above, 50.0f, ground))
            std::memcpy(point, ground, sizeof(ground));
    }
}

// The world frame's default-action pick at the mouse, the cursor counted as
// shown.
int PickAtMouse(void *worldFrame) {
    auto *input = Global<uint8_t *>(Offsets::VAR_INPUT_CONTROL);
    if (input == nullptr)
        return Offsets::HIT_NONE;
    auto &mode = *reinterpret_cast<uint32_t *>(input + Offsets::OFF_INPUT_CONTROL_MOUSE_MODE);
    const uint32_t saved = mode;
    mode |= Offsets::INPUT_MOUSE_MODE_CURSOR_ON;
    const int kind = reinterpret_cast<int(__thiscall *)(void *)>(Offsets::FUN_WORLDFRAME_SETUP_DEFAULT_ACTION)(
        worldFrame);
    mode = saved;
    return kind;
}

// Hands `click` to the spell waiting for a ground target; a spell that does
// not take it, or still waits after, is cancelled.
void Bind(const TerrainClick &click) {
    using HandleTerrainClick_t = bool(__cdecl *)(const TerrainClick *);
    const bool bound = reinterpret_cast<HandleTerrainClick_t>(Offsets::FUN_SPELL_HANDLE_TERRAIN_CLICK)(&click);
    if (!bound || TargetingCast() != nullptr)
        StopTargeting();
}

// Binds the spell waiting for a ground target at the cursor's ground point;
// a spell that waits for anything else, or still waits after, is cancelled.
void LandAtCursor() {
    if (TargetingCast() == nullptr)
        return; // the cast went out, or failed, without waiting
    if ((Global<uint32_t>(Offsets::VAR_SPELL_NEED_TARGETS) & Offsets::SPELL_NEED_TARGETS_GROUND) == 0) {
        StopTargeting();
        return;
    }
    void *worldFrame = Global<void *>(Offsets::VAR_WORLD_FRAME);
    if (worldFrame == nullptr) {
        StopTargeting();
        return;
    }
    const int kind = PickAtMouse(worldFrame);
    if (kind == Offsets::HIT_NONE) {
        FailTargeting(Offsets::SPELL_FAILED_NOT_HERE);
        return;
    }
    if (kind != Offsets::HIT_GROUND && kind != Offsets::HIT_WORLD_OBJECT) {
        StopTargeting();
        return;
    }

    const auto *hit = static_cast<const uint8_t *>(worldFrame) + Offsets::OFF_WORLD_FRAME_HIT;
    const uint64_t guid = *reinterpret_cast<const uint64_t *>(hit);
    TerrainClick click{};
    click.transport = (guid & kGlobalTypeMask) == kTypeMoTransport ? guid : 0;
    std::memcpy(click.point, hit + Offsets::OFF_HIT_POINT, sizeof(click.point));
    click.button = kMouseButtonLeft;
    // A point on a transport is in the transport's space; the clamp works in
    // the world's.
    if (click.transport == 0)
        ClampToRange(reinterpret_cast<const float *>(hit + Offsets::OFF_HIT_RAY_START), click.point);
    Bind(click);
}

// Binds the spell waiting for a ground target at `guid`'s unit, on the floor
// under it. With no object for the unit, or a spell that waits for anything
// else, the spell waits on for a click, as 3.80.2 leaves it.
void LandAtUnit(uint64_t guid) {
    if (TargetingCast() == nullptr ||
        (Global<uint32_t>(Offsets::VAR_SPELL_NEED_TARGETS) & Offsets::SPELL_NEED_TARGETS_GROUND) == 0)
        return;
    void *unit = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT);
    if (unit == nullptr)
        return;
    TerrainClick click{};
    click.transport = Unit::Position::TransportGuid(unit);
    click.button = kMouseButtonLeft;
    // On a transport the unit stands on its deck, and the point is in the
    // transport's space, as the cast keeps it.
    if (click.transport != 0) {
        if (!Unit::Position::ReadLocal(unit, click.point))
            return;
    } else {
        if (!Unit::Position::Read(unit, click.point))
            return;
        SnapToFloor(click.point);
    }
    Bind(click);
}

// What argument 2 names, as 3.80.2 reads it: nothing (absent, not a string,
// or empty), the cursor ("cursor" in any case), or a unit.
enum class Target { None, Cursor, Unit };

Target TargetOf(void *L) {
    if (Game::Lua::Type(L, 2) != Game::Lua::TYPE_STRING)
        return Target::None;
    const char *token = Game::Lua::ToString(L, 2);
    if (token == nullptr || *token == '\0')
        return Target::None;
    return _stricmp(token, "cursor") == 0 ? Target::Cursor : Target::Unit;
}

using Script_t = int(__cdecl *)(void *L);

// Runs `original` and lands the ground spell it leaves waiting: at the
// cursor (the target dropped), or at the unit the target names. A target
// that names no unit goes through untouched.
int Run(void *L, Script_t original) {
    switch (TargetOf(L)) {
    case Target::Cursor: {
        Game::Lua::SetTop(L, 1);
        StopTargeting();
        const int results = original(L);
        LandAtCursor();
        return results;
    }
    case Target::Unit: {
        const uint64_t guid = Unit::GuidForToken(Game::Lua::ToString(L, 2));
        if (guid == 0)
            return original(L);
        StopTargeting();
        const int results = original(L);
        LandAtUnit(guid);
        return results;
    }
    default:
        return original(L);
    }
}

Script_t g_castByName = nullptr;
Script_t g_castByID = nullptr;
Script_t g_useItemByName = nullptr;
Script_t g_useInventoryItem = nullptr;

int __cdecl CastSpellByName_h(void *L) { return Run(L, g_castByName); }
int __cdecl CastSpellByID_h(void *L) { return Run(L, g_castByID); }
int __cdecl UseItemByName_h(void *L) { return Run(L, g_useItemByName); }
int __cdecl UseInventoryItem_h(void *L) { return Run(L, g_useInventoryItem); }

const Game::HookAutoRegister _castByName{Offsets::FUN_SCRIPT_CAST_SPELL_BY_NAME,
                                         reinterpret_cast<void *>(&CastSpellByName_h),
                                         reinterpret_cast<void **>(&g_castByName)};
const Game::HookAutoRegister _castByID{Offsets::FUN_SCRIPT_CAST_SPELL_BY_ID, reinterpret_cast<void *>(&CastSpellByID_h),
                                       reinterpret_cast<void **>(&g_castByID)};
const Game::HookAutoRegister _useItemByName{Offsets::FUN_SCRIPT_USE_ITEM_BY_NAME,
                                            reinterpret_cast<void *>(&UseItemByName_h),
                                            reinterpret_cast<void **>(&g_useItemByName)};
const Game::HookAutoRegister _useInventoryItem{Offsets::FUN_SCRIPT_USE_INVENTORY_ITEM,
                                               reinterpret_cast<void *>(&UseInventoryItem_h),
                                               reinterpret_cast<void **>(&g_useInventoryItem)};

void Register() {
    g_clampEnable = CVar::Register("spellClampingEnable", "Enable/Disable Spell Reticle Clamping", "1");
    g_clampMinRange =
        CVar::Register("spellClampingMinRange", "Set the range Min min Reticle Clamping starts at", "0.0f");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Spell::GroundTarget

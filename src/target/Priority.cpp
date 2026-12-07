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

// Priority targeting — the 3.80.2 Classic client's candidate list, which its
// soft targets read (ClassicAPI's docs/notes/soft-targeting-3802.md). Every
// TargetPriorityUpdateDelay ms (100) the list is rebuilt in three steps, as
// 3.80.2's FUN_1405e3ee0 / 4b30 / 5800 do:
//
//   1. Gather: every unit in the object manager within the bank's far range
//      plus both reaches (dead units: 16 yd) and every game object within
//      16 yd, never the player, the vehicle the player drives, a unit the
//      player possesses, or an object whose model has not loaded. Interact:
//      the world cursor over it would show an interact mode (Cursor::Hover);
//      OwnObject: the player's channel object (the fishing bobber). A unit is
//      also classified: Enemy (alive and attackable; outside a PvP context a
//      PvP unit never, while the player is not one), Friend (alive, friendly
//      either way, selectable, assistable), Critter (the creature type's
//      never-tab-target flag), Boss, CombatLock (an enemy in combat while the
//      player is engaged), for a living player Party (and Raid) or Raid, and
//      in a PvP context (a duel, free-for-all PvP, a battleground or an arena)
//      PvpPriority / CombatLock by TargetPriorityPvp.
//   2. Geometry, measured from the player's mover (the player, or the vehicle
//      the player drives): InFrustum (the model's box against the view
//      frustum pulled in by 0.2 on every side), Visible (and, for an enemy
//      that is not a player, in line of sight of the player or the camera;
//      seen by the camera alone costs the NoLOS term), PointBlank, InMelee,
//      the angles to the facing and to the camera's yaw, InRange (the bank's
//      range shrinking from 51 yd within 20° to 3 yd past 90°), Excluded
//      (more than 90° behind both, not hitting the player in melee — and
//      always for a unit riding the player's vehicle), InCone, CameraRay /
//      FacingRay.
//   3. Score: the bank's weighted terms, then the soft order, best first.
//      The tab score adds the casting term (an enemy casting or
//      channeling), and the tab order (Target::Tab) sorts by it.
//
// The tables are 3.80.2's bank 1 (its TargetPriorityValueBank default), and
// bank 2 while a hold-to-target is active (Target::Tab), as 3.80.2 switches.
// Where 3.3.5 has the input, it is 3.3.5's own: the model's box is the loaded
// model's bounds times the object's render scale, the frustum is the world
// frame's view-projection, melee range is CGUnit_C::IsInMeleeRange (3.80.2's
// formula), and line of sight is World::Intersect between the two at half
// their model height.
//
// Not in 3.3.5, so not here: unit flags3, the "untargetable by client"
// flags2 bit, the second template-flags word (the 0x1000 term), the "in PvP
// combat" flag of the PvP context, and the "trivial" term.

#include "target/Priority.h"

#include "Game.h"
#include "Offsets.h"
#include "cursor/Hover.h"
#include "cvar/CVar.h"
#include "object/Object.h"
#include "target/Tab.h"
#include "time/Clock.h"
#include "unit/Player.h"
#include "unit/Position.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace Target::Priority {

namespace {

using Object::Read;

using Transform_t = float *(__cdecl *)(float *out, const float *v, const float *m);
using Row_t = float *(__thiscall *)(void *camera, float *out);
using Intersect_t = bool(__cdecl *)(const float *start, const float *end, float *hit, float *t,
                                    uint32_t flags, void *debug);
using UnitPair_t = bool(__thiscall *)(void *unit, void *other);
using CanAssist_t = bool(__thiscall *)(void *unit, void *other, bool ignoreFlags);
using Reaction_t = int(__thiscall *)(void *unit, void *other);
using RootVehicle_t = void *(__thiscall *)(void *unit, void *stop);
using CreatureType_t = int(__thiscall *)(void *unit);
using RecordPtr_t = const uint8_t *(__thiscall *)(void *anchor, int id);
using InGroup_t = int(__cdecl *)(const uint64_t *guid);
using FloatVirtual_t = float(__thiscall *)(void *object);
using GetModel_t = void *(__thiscall *)(void *object);
using GetBox_t = float *(__thiscall *)(void *model, float *out);

constexpr float kPi = 3.14159265f;
constexpr float kDeg = 0.017453292f;

// 3.80.2's banks 1 and 2 (decoded from its .rdata): bank 1 always, bank 2
// while a hold-to-target is active (Target::Tab).
struct Bank {
    float rangeFar, rangeNear, angInner, angOuter, expA, expB, coneAng, interactRange;
    float fwd, distMix, distW, sideW, fromTargetW, melee, faceIn, faceOut, camIn, camOut;
    float cone, camRay, close, pvpPlayer, pvpNpc, combat, boss, critter, noLos, ownObject;
    float casting;
};
constexpr Bank kNormalBank = {51,   3,     20 * kDeg, 90 * kDeg, 1,    2,      18 * kDeg, 16,    200,   0.5f,
                              -10,  -10,   -50,       200,       100,  400,    300,       500,   2000,  0,
                              1500, 30000, 10000,     40000,     1000, -20000, -4000,     20000, 4000};
constexpr Bank kHoldBank = {100, 1,    5 * kDeg, 6 * kDeg, 0.4f, 10,     5 * kDeg, 16,  200, 0.25f,
                            -1,  0,    0,        200,      0,    0,      0,        0,   1600, 3000,
                            0,   100,  50,       100,      0,    -20000, 0,        100, 500};

const Bank *g_bank = &kNormalBank; // the bank of the last rebuild

// The engine's registered values of its internal cvars: the rebuild delay
// and the frustum pull-in.
constexpr uint32_t kUpdateDelayMs = 100;
constexpr float kFrustumPullIn = 0.2f;
constexpr float kMinRadius = 0.5f;
constexpr float kCloseDistance = 1.5f;

struct Entry {
    uint64_t guid;
    void *object;
    uint32_t flags;
    float pos[3];
    float radius;
    float base;
    float height;
    float aFace;
    float aCam;
    float cone;
    float score;
    float tabScore;
    bool playerLos; // Visible came from the player's ray, not only the camera's
};

std::vector<Entry> g_entries;
std::vector<const Entry *> g_softOrder;
std::vector<const Entry *> g_tabOrder;
uint32_t g_allFlags = 0;
uint32_t g_lastBuild = 0;
bool g_built = false;
bool g_lockedInCone = false;

CVar::Handle g_combatLock = nullptr;
CVar::Handle g_relaxation = nullptr;
CVar::Handle g_pvp = nullptr;

float Wrap(float a) {
    while (a > kPi)
        a -= 2 * kPi;
    while (a < -kPi)
        a += 2 * kPi;
    return a;
}

float Clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

float Dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

bool WithinRange(const float *a, const float *b, float range) {
    const float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz <= range * range;
}

// --- Unit reads ----------------------------------------------------------

uint32_t UnitFlags(const void *unit) {
    const uint8_t *f = Object::UnitFields(unit);
    return f ? Read<uint32_t>(f, Offsets::OFF_UNIT_FIELD_FLAGS) : 0;
}

float CombatReach(const void *unit) {
    const uint8_t *f = Object::UnitFields(unit);
    return f ? Read<float>(f, Offsets::OFF_UNIT_FIELD_COMBAT_REACH) : 0.0f;
}

bool Attacking(const void *unit) { return Read<uint64_t>(unit, Offsets::OFF_UNIT_MELEE_VICTIM) != 0; }

bool IsUnitObject(const void *object) {
    const int type = Object::TypeId(object);
    return type == Offsets::OBJECT_TYPE_UNIT || type == Offsets::OBJECT_TYPE_PLAYER;
}

bool IsPlayerObject(const void *object) { return Object::TypeId(object) == Offsets::OBJECT_TYPE_PLAYER; }

// --- Camera --------------------------------------------------------------

// The camera, its position, forward and second (left) rows. False without one.
struct Camera {
    const uint8_t *worldFrame;
    const float *pos;
    float nearClip;
    float forward[3];
    float left[3];
    float yaw;
};

bool ReadCamera(Camera &c) {
    c.worldFrame = Object::ReadGlobal<const uint8_t *>(Offsets::VAR_WORLD_FRAME);
    void *camera = c.worldFrame ? Read<void *>(c.worldFrame, Offsets::OFF_WORLD_FRAME_CAMERA) : nullptr;
    if (camera == nullptr)
        return false;
    c.pos = reinterpret_cast<const float *>(static_cast<uint8_t *>(camera) + Offsets::OFF_CAMERA_POSITION);
    c.nearClip = Read<float>(camera, Offsets::OFF_CAMERA_NEAR_CLIP);
    const float *f = Object::Virtual<Row_t>(camera, Offsets::VTBL_CAMERA_FORWARD)(camera, c.forward);
    if (f != c.forward)
        std::copy(f, f + 3, c.forward);
    const float *l = Object::Virtual<Row_t>(camera, Offsets::VTBL_CAMERA_LEFT)(camera, c.left);
    if (l != c.left)
        std::copy(l, l + 3, c.left);
    if (c.forward[0] == 0 && c.forward[1] == 0)
        return false;
    c.yaw = std::atan2(c.forward[1], c.forward[0]);
    return true;
}

// The model's box (radius about the position, height up from it) against the
// view frustum, sides pulled in: rejected when every corner is outside one
// plane. Clip space is the world frame's view-projection of the offset from
// the camera, as GetScreenCoordinates builds it; a corner nearer than the
// near clip is behind.
bool BoxInFrustum(const Camera &c, const Entry &e) {
    const float *m =
        reinterpret_cast<const float *>(c.worldFrame + Offsets::OFF_WORLD_FRAME_VIEW_PROJECTION);
    const float k = 1.0f - kFrustumPullIn;
    uint32_t outside = 0x1F;
    for (int i = 0; i < 8; ++i) {
        const float corner[4] = {e.pos[0] + ((i & 1) ? e.radius : -e.radius) - c.pos[0],
                                 e.pos[1] + ((i & 2) ? e.radius : -e.radius) - c.pos[1],
                                 e.pos[2] + e.base + ((i & 4) ? e.height : 0.0f) - c.pos[2], 0.0f};
        float clip[4];
        reinterpret_cast<Transform_t>(Offsets::FUN_C44_TRANSFORM)(clip, corner, m);
        uint32_t out = 0;
        if (clip[0] < -k * clip[3])
            out |= 0x1;
        if (clip[0] > k * clip[3])
            out |= 0x2;
        if (clip[1] < -k * clip[3])
            out |= 0x4;
        if (clip[1] > k * clip[3])
            out |= 0x8;
        if (clip[2] < c.nearClip)
            out |= 0x10;
        outside &= out;
        if (outside == 0)
            return true;
    }
    return false;
}

// Line of sight is needed for an enemy that is not a player (FUN_1405e7030).
bool NeedsLos(uint32_t flags) { return (flags & (Enemy | Player)) == Enemy; }

// 3.80.2's line-of-sight rays (FUN_1405f4940, uncached): a ray reaches an
// entry's box top first, and on a hit the heights above the positions halve
// and the ray goes again, while one is above kLosMinHeight. Past kLosMaxDist
// a unit is out of sight. 3.80.2 counts a hit on the unit itself as clear;
// 3.3.5's trace (WORLD_TRACE_LOS) never hits a unit, so that needs nothing.
constexpr float kLosMaxDist = 150.0f;
constexpr float kLosMinHeight = 3.0f;

bool ClearRay(const float *start, const float *end) {
    float hit[3];
    float t = 1.0f;
    return !reinterpret_cast<Intersect_t>(Offsets::FUN_WORLD_INTERSECT)(start, end, hit, &t,
                                                                        Offsets::WORLD_TRACE_LOS, nullptr);
}

float Top(const Entry &e) { return e.base + e.height; }

float FlatDistSq(const float *a, const float *b) {
    const float dx = a[0] - b[0], dy = a[1] - b[1];
    return dx * dx + dy * dy;
}

// The player's ray: clear when the two boxes overlap.
bool PlayerLos(const Entry &player, const Entry &e) {
    float playerTop = Top(player), unitTop = Top(e);
    const float flat = FlatDistSq(player.pos, e.pos);
    const float reach = player.radius + e.radius;
    if (player.pos[2] < e.pos[2] + unitTop && e.pos[2] < player.pos[2] + playerTop && flat < reach * reach)
        return true;
    const float dz = player.pos[2] - e.pos[2];
    if (flat + dz * dz >= kLosMaxDist * kLosMaxDist)
        return false;
    do {
        const float start[3] = {player.pos[0], player.pos[1], player.pos[2] + playerTop};
        const float end[3] = {e.pos[0], e.pos[1], e.pos[2] + unitTop};
        if (ClearRay(start, end))
            return true;
        playerTop *= 0.5f;
        unitTop *= 0.5f;
    } while (playerTop > kLosMinHeight || unitTop > kLosMinHeight);
    return false;
}

// The camera's ray: clear when the camera is inside the entry's box.
bool CameraLos(const Camera &c, const Entry &e) {
    float unitTop = Top(e);
    const float flat = FlatDistSq(c.pos, e.pos);
    if (c.pos[2] > e.pos[2] && c.pos[2] < e.pos[2] + unitTop && flat < e.radius * e.radius)
        return true;
    const float dz = c.pos[2] - e.pos[2];
    if (flat + dz * dz >= kLosMaxDist * kLosMaxDist)
        return false;
    do {
        const float end[3] = {e.pos[0], e.pos[1], e.pos[2] + unitTop};
        if (ClearRay(c.pos, end))
            return true;
        unitTop *= 0.5f;
    } while (unitTop > kLosMinHeight);
    return false;
}

bool MeleeRange(void *a, void *b) {
    return reinterpret_cast<UnitPair_t>(Offsets::FUN_UNIT_IS_IN_MELEE_RANGE)(a, b);
}

// FUN_1405e3490: the player is engaged (a pet in combat, or attacking), and
// the unit is in it — by TargetPriorityCombatLock 1 any of in combat, a pet
// in combat or attacking; otherwise in combat and one of the other two.
bool CombatLocked(const void *player, const void *unit) {
    if ((UnitFlags(player) & Offsets::UNIT_FLAG_PET_IN_COMBAT) == 0 && !Attacking(player))
        return false;
    const uint32_t flags = UnitFlags(unit);
    const bool engaged = (flags & Offsets::UNIT_FLAG_PET_IN_COMBAT) != 0 || Attacking(unit);
    const bool inCombat = (flags & Offsets::UNIT_FLAG_IN_COMBAT) != 0;
    if (CVar::Int(g_combatLock) == 1)
        return engaged || inCombat;
    return engaged && inCombat;
}

bool IsBoss(const void *unit) {
    const uint8_t *rec = Read<const uint8_t *>(unit, Offsets::OFF_UNIT_CREATURE_CACHE);
    return rec != nullptr &&
           (Read<uint32_t>(rec, Offsets::OFF_CREATURE_CACHE_TYPE_FLAGS) & Offsets::CREATURE_TYPE_FLAG_BOSS) != 0;
}

// The creature type's never-tab-target flag (critters), as the engine's Tab.
bool IsCritter(void *unit) {
    const int type = reinterpret_cast<CreatureType_t>(Offsets::FUN_UNIT_GET_CREATURE_TYPE)(unit);
    if (type <= 0)
        return false;
    const uint8_t *rec = reinterpret_cast<RecordPtr_t>(Offsets::FUN_DBC_GET_RECORD_PTR)(
        reinterpret_cast<void *>(static_cast<uintptr_t>(Offsets::VAR_CREATURETYPE_DBC_ANCHOR)), type);
    return rec != nullptr &&
           (Read<uint32_t>(rec, Offsets::OFF_CREATURETYPE_FLAGS) & Offsets::CREATURETYPE_FLAG_NO_TAB_TARGET) != 0;
}

// --- PvP (FUN_1405e35d0 / 3530 / 6cf0) on 3.3.5's fields -------------------

const uint8_t *PlayerData(const void *player) {
    return IsPlayerObject(player) ? Read<const uint8_t *>(player, Offsets::OFF_CGPLAYER_INFO) : nullptr;
}

uint32_t PlayerFlags(const void *player) {
    const uint8_t *data = PlayerData(player);
    return data ? Read<uint32_t>(data, Offsets::OFF_PLAYER_DATA_FLAGS) : 0;
}

int DuelTeam(const void *player) {
    const uint8_t *data = PlayerData(player);
    return data ? Read<int>(data, Offsets::OFF_PLAYER_DATA_DUEL_TEAM) : 0;
}

uint8_t PvpFlags(const void *unit) {
    const uint8_t *f = Object::UnitFields(unit);
    return f ? Read<uint8_t>(f, Offsets::OFF_UNIT_FIELD_PVP_FLAGS) : 0;
}

int MapInstanceType() {
    const int map = Object::ReadGlobal<int>(Offsets::VAR_CURRENT_MAP_ID);
    const int min = Object::ReadGlobal<int>(Offsets::VAR_MAP_DBC_MIN_INDEX);
    const int max = Object::ReadGlobal<int>(Offsets::VAR_MAP_DBC_MAX_INDEX);
    if (map < min || map > max)
        return 0;
    const auto *const *index = Object::ReadGlobal<const uint8_t *const *>(Offsets::VAR_MAP_DBC_INDEX_TABLE);
    const uint8_t *rec = index != nullptr ? index[map - min] : nullptr;
    return rec != nullptr ? Read<int>(rec, Offsets::OFF_MAP_INSTANCE_TYPE) : 0;
}

// FUN_1405e35d0: the player is in a PvP context — dueling, free-for-all PvP,
// on a battleground or in an arena.
bool PvpContext(const void *player) {
    const int instance = MapInstanceType();
    return DuelTeam(player) != 0 || (PvpFlags(player) & Offsets::UNIT_PVP_FLAG_FFA) != 0 ||
           instance == Offsets::MAP_INSTANCE_TYPE_BATTLEGROUND || instance == Offsets::MAP_INSTANCE_TYPE_ARENA;
}

// FUN_1405e3530: the unit is a PvP unit. A creature: player-controlled and
// PvP flagged. A player: PvP flagged, free-for-all, wanting PvP or on the PvP
// timer, or in a duel with the player.
bool PvpUnit(void *player, void *unit) {
    const uint8_t pvp = PvpFlags(unit);
    if (!IsPlayerObject(unit))
        return (UnitFlags(unit) & Offsets::UNIT_FLAG_PLAYER_CONTROLLED) != 0 &&
               (pvp & Offsets::UNIT_PVP_FLAG_PVP) != 0;
    if ((pvp & (Offsets::UNIT_PVP_FLAG_PVP | Offsets::UNIT_PVP_FLAG_FFA)) != 0 ||
        (PlayerFlags(unit) & (Offsets::PLAYER_FLAG_PVP_DESIRED | Offsets::PLAYER_FLAG_PVP_TIMER)) != 0)
        return true;
    return unit != player && DuelTeam(unit) != 0 &&
           reinterpret_cast<UnitPair_t>(Offsets::FUN_UNIT_IS_DUELING_WITH)(player, unit);
}

// The rebuild's PvP inputs: the context, the player as a PvP unit (or in the
// context), and TargetPriorityPvp.
struct Pvp {
    bool context;
    bool self;
    int mode;
};

// FUN_1405e6de0's enemy test, as the engine's own Tab tests an enemy:
// attackable, alive, not shown as dead, not lying dead.
bool EnemyOf(void *player, void *unit) {
    const uint8_t *f = Object::UnitFields(unit);
    return f != nullptr && reinterpret_cast<UnitPair_t>(Offsets::FUN_UNIT_CAN_ATTACK)(player, unit) &&
           Read<int32_t>(f, Offsets::OFF_UNIT_FIELD_HEALTH) > 0 &&
           (Read<uint32_t>(f, Offsets::OFF_UNIT_FIELD_DYNAMIC_FLAGS) & Offsets::UNIT_DYNFLAG_DEAD) == 0 &&
           Read<uint8_t>(f, Offsets::OFF_UNIT_FIELD_STAND_STATE) != Offsets::UNIT_STAND_STATE_DEAD;
}

// FUN_1405e87c0's friendly test: either side's reaction is friendly (4+).
bool Friendly(void *player, void *unit) {
    const auto reaction = reinterpret_cast<Reaction_t>(Offsets::FUN_UNIT_REACTION);
    return reaction(player, unit) >= 4 || reaction(unit, player) >= 4;
}

bool CanAssist(void *player, void *unit) {
    return reinterpret_cast<CanAssist_t>(Offsets::FUN_UNIT_CAN_ASSIST)(player, unit, false);
}

// The loaded model's box and the object's render scale: the half width about
// the position, and the bottom and height. False while the model loads.
bool ReadBox(void *object, Entry &e) {
    void *model = Object::Virtual<GetModel_t>(object, Offsets::OFF_CGOBJECT_VTBL_GET_MODEL)(object);
    if (model == nullptr)
        return false;
    const uint8_t *shared = Read<const uint8_t *>(model, Offsets::OFF_M2MODEL_SHARED_PTR);
    if (shared == nullptr || (Read<uint32_t>(shared, Offsets::OFF_M2SHARED_FLAGS) & Offsets::M2SHARED_LOADED) == 0)
        return false;
    float box[6];
    const float *b = reinterpret_cast<GetBox_t>(Offsets::FUN_M2MODEL_GET_BOUNDING_BOX)(model, box);
    if (b == nullptr)
        return false;
    const float scale =
        Object::Virtual<FloatVirtual_t>(object, Offsets::OFF_CGOBJECT_VTBL_GET_TRUE_SCALE)(object);
    e.radius = 0.5f * std::max(b[3] - b[0], b[4] - b[1]) * scale;
    e.base = b[2] * scale;
    e.height = (b[5] - b[2]) * scale;
    return true;
}

// 3.80.2's interact test (FUN_1405e6f70), on the engine's own judgement: the
// world cursor over the object shows an interact mode. OwnObject is the
// player's channel object (the fishing bobber).
void ClassifyInteract(const void *player, uint64_t guid, void *object, Entry &e) {
    if (Cursor::Hover::InteractReach(object) == Cursor::Hover::Reach::None)
        return;
    e.flags |= Interact;
    const uint8_t *fields = Object::UnitFields(player);
    if ((e.flags & GameObject) != 0 && fields != nullptr &&
        Read<uint64_t>(fields, Offsets::OFF_UNIT_FIELD_CHANNEL_OBJECT) == guid)
        e.flags |= OwnObject;
}

// The rebuild's fixed inputs.
struct Context {
    void *player;     // the active player
    uint64_t playerGuid;
    uint64_t moverGuid;
    Entry mover;      // where the geometry is measured from
    Pvp pvp;
};

// Step 1 for one object (the gather callback and the classifiers): the
// entry, or false to leave it out.
bool Admit(const Context &ctx, uint64_t guid, Entry &e) {
    if (guid == ctx.playerGuid || guid == ctx.moverGuid)
        return false;
    void *object = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT | Offsets::OBJ_FLAGS_GAMEOBJECT);
    if (object == nullptr || object == ctx.player || !Unit::Position::Read(object, e.pos))
        return false;
    e.guid = guid;
    e.object = object;

    if (!IsUnitObject(object)) {
        e.flags = GameObject;
        if (!WithinRange(e.pos, ctx.mover.pos, g_bank->interactRange))
            return false;
        ClassifyInteract(ctx.player, guid, object, e);
        return (e.flags & Interact) != 0 && ReadBox(object, e);
    }

    const uint8_t *fields = Object::UnitFields(object);
    if (fields == nullptr)
        return false;
    const uint32_t unitFlags = Read<uint32_t>(fields, Offsets::OFF_UNIT_FIELD_FLAGS);
    if ((unitFlags & Offsets::UNIT_FLAG_POSSESSED) != 0 &&
        Read<uint64_t>(fields, Offsets::OFF_UNIT_FIELD_CHARMED_BY) == ctx.playerGuid)
        return false;

    e.flags = Unit;
    const bool dead = Read<int32_t>(fields, Offsets::OFF_UNIT_FIELD_HEALTH) <= 0;
    float range;
    if (dead) {
        e.flags |= Dead;
        range = g_bank->interactRange;
    } else {
        range = g_bank->rangeFar + CombatReach(ctx.mover.object) + CombatReach(object);
    }
    if (!WithinRange(e.pos, ctx.mover.pos, range))
        return false;

    const bool isPlayer = IsPlayerObject(object);
    if (isPlayer)
        e.flags |= Player;
    if (isPlayer && !dead) {
        if (reinterpret_cast<InGroup_t>(Offsets::FUN_IS_IN_PARTY)(&guid))
            e.flags |= Party | Raid;
        else if (reinterpret_cast<InGroup_t>(Offsets::FUN_IS_IN_PARTY_OR_RAID)(&guid))
            e.flags |= Raid;
    }
    if (!dead && !isPlayer && IsBoss(object))
        e.flags |= Boss;

    // FUN_1405e6cf0. Outside a PvP context, a PvP unit is never an enemy
    // while the player is not one. Inside one, by TargetPriorityPvp: 2 marks
    // every PvP unit; 1 and 2 lock bosses; 1 to 3 lock PvP players.
    const bool pvpUnit = PvpUnit(ctx.player, object);
    if (ctx.pvp.context) {
        if (ctx.pvp.mode == 2 && (pvpUnit || (PvpFlags(object) & Offsets::UNIT_PVP_FLAG_PVP) != 0))
            e.flags |= PvpPriority;
        if ((ctx.pvp.mode == 1 || ctx.pvp.mode == 2) && (e.flags & Boss) != 0)
            e.flags |= PvpPriority | CombatLock;
        if (ctx.pvp.mode >= 1 && ctx.pvp.mode <= 3 && isPlayer && pvpUnit)
            e.flags |= PvpPriority | CombatLock;
    }
    if (!dead) {
        if ((ctx.pvp.self || !pvpUnit) && EnemyOf(ctx.player, object)) {
            e.flags |= Enemy;
            if ((e.flags & CombatLock) == 0 && CombatLocked(ctx.player, object))
                e.flags |= CombatLock;
        }
        if (Friendly(ctx.player, object) && (unitFlags & Offsets::UNIT_FLAG_NOT_SELECTABLE) == 0 &&
            CanAssist(ctx.player, object))
            e.flags |= Friend;
    }
    if (IsCritter(object))
        e.flags |= Critter;
    ClassifyInteract(ctx.player, guid, object, e);
    return (e.flags & (Enemy | Friend | Interact)) != 0 && ReadBox(object, e);
}

// The unit rides the same vehicle as the player (FUN_1415c1820).
bool SharesVehicle(void *mover, void *unit) {
    const auto root = reinterpret_cast<RootVehicle_t>(Offsets::FUN_UNIT_FIND_ROOT_VEHICLE);
    void *mine = root(mover, nullptr);
    return mine != nullptr && root(unit, nullptr) == mine;
}

// Step 2 (FUN_1405e4b30). Returns whether the entry is a combat-locked unit
// in the cone (3.80.2's "contextual relaxation" input).
bool Geometry(const Camera &c, const Entry &mover, float facing, Entry &e) {
    if (BoxInFrustum(c, e)) {
        e.flags |= InFrustum;
        if (!NeedsLos(e.flags)) {
            e.flags |= Visible;
        } else {
            e.playerLos = PlayerLos(mover, e);
            if (e.playerLos || CameraLos(c, e))
                e.flags |= Visible;
        }
    }
    const float dx = e.pos[0] - mover.pos[0], dy = e.pos[1] - mover.pos[1], dz = e.pos[2] - mover.pos[2];
    float d = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float rad = std::max(e.radius, kMinRadius);
    if (d < rad)
        e.flags |= PointBlank;
    const float heading = std::atan2(dy, dx);
    e.aFace = std::fabs(Wrap(heading - facing));
    const float camAngle = Wrap(heading - c.yaw);
    e.aCam = std::fabs(camAngle);
    const bool unit = (e.flags & Unit) != 0;
    if (unit && (e.flags & Dead) == 0)
        d -= CombatReach(mover.object) + CombatReach(e.object);

    bool hitsMe = false;
    if ((e.flags & Enemy) != 0) {
        if (MeleeRange(mover.object, e.object))
            e.flags |= InMelee;
        const uint8_t *fields = Object::UnitFields(e.object);
        hitsMe = fields != nullptr && Read<uint64_t>(fields, Offsets::OFF_UNIT_FIELD_TARGET) == mover.guid &&
                 MeleeRange(e.object, mover.object);
    }
    const bool sameVehicle = unit && SharesVehicle(mover.object, e.object);
    if (e.aFace > g_bank->angOuter && e.aCam > g_bank->angOuter && !hitsMe &&
        ((d >= rad && d >= kCloseDistance) || sameVehicle))
        e.flags |= Excluded;

    const float span = g_bank->angOuter - g_bank->angInner;
    const float t1 = Clamp01((e.aFace - g_bank->angInner) / span);
    const float t2 = Clamp01((e.aCam - g_bank->angInner) / span);
    const float a = std::min(1 - (1 - t1) * (1 - t1), 1 - (1 - t2) * (1 - t2));
    const float w = (1 - std::pow(1 - a, g_bank->expB)) * a + std::pow(a, g_bank->expA) * (1 - a);
    if (d < (1 - w) * g_bank->rangeFar + w * g_bank->rangeNear || hitsMe)
        e.flags |= InRange;

    // The cone and the camera's line, from the model's edge nearest that line.
    e.cone = 0;
    const float side = camAngle < 0 ? -1.0f : 1.0f;
    const float edgeX = e.pos[0] - rad * c.left[0] * side - mover.pos[0];
    const float edgeY = e.pos[1] - rad * c.left[1] * side - mover.pos[1];
    const float edgeAngle = Wrap(std::atan2(edgeY, edgeX) - c.yaw);
    const bool crosses = (edgeAngle < 0) != (camAngle < 0);
    const bool cameraRay = crosses && e.aCam < kPi / 2 && std::fabs(edgeAngle) < kPi / 2;
    if (cameraRay)
        e.flags |= CameraRay;
    const float edgeOffset = crosses ? -std::fabs(edgeAngle) : std::fabs(edgeAngle);
    if (e.aCam <= g_bank->coneAng) {
        e.cone = 1;
    } else if (edgeOffset < g_bank->coneAng) {
        const float k = Clamp01((e.aCam - g_bank->coneAng) / (e.aCam - edgeOffset));
        e.cone = 1 - k;
    }
    if (e.cone > 0)
        e.flags |= InCone;

    const float cosF = std::cos(facing), sinF = std::sin(facing);
    const float along = cosF * dx + sinF * dy;
    const float px = dx - along * cosF, py = dy - along * sinF;
    if (along > 0 && px * px + py * py < rad * rad)
        e.flags |= FacingRay;

    if ((e.flags & InFrustum) != 0 && d < g_bank->rangeFar && (cameraRay || (e.flags & FacingRay) != 0 || e.cone > 0))
        e.flags = (e.flags & ~Excluded) | InRange;
    return (e.flags & (InCone | CombatLock)) == (InCone | CombatLock);
}

// The tab score's casting test (3.80.2: unit +0x794 / +0x7cc): a cast or a
// channel in progress, as UnitCastingInfo / UnitChannelInfo time it.
bool Casting(const void *unit) {
    const uint32_t now = Time::Clock::NowMs();
    const auto running = [&](uintptr_t spell, uintptr_t end) {
        return Read<uint32_t>(unit, spell) != 0 && static_cast<int32_t>(now - Read<uint32_t>(unit, end)) < 0;
    };
    return running(Offsets::OFF_UNIT_CASTING_SPELL_ID, Offsets::OFF_UNIT_CAST_END_MS) ||
           running(Offsets::OFF_UNIT_CHANNEL_SPELL_ID, Offsets::OFF_UNIT_CHANNEL_END_MS);
}

// Step 3 (FUN_1405e5800), the soft and the tab score.
void Score(const Camera &c, const Entry &mover, const float *targetPos, float combat, Entry &e) {
    const float toCam[3] = {e.pos[0] - c.pos[0], e.pos[1] - c.pos[1], e.pos[2] - c.pos[2]};
    const float camLen = std::sqrt(Dot3(toCam, toCam));
    float s = camLen > 1e-5f ? Dot3(toCam, c.forward) / camLen * g_bank->fwd : g_bank->fwd;
    if ((e.flags & Enemy) != 0) {
        if ((e.flags & Boss) != 0)
            s += g_bank->boss;
        if ((e.flags & CombatLock) != 0)
            s += combat;
    }
    if ((e.flags & Critter) != 0)
        s += g_bank->critter;
    if ((e.flags & Visible) != 0 && NeedsLos(e.flags) && !e.playerLos)
        s += g_bank->noLos;

    const float rel[3] = {e.pos[0] - mover.pos[0], e.pos[1] - mover.pos[1], e.pos[2] - mover.pos[2]};
    const float d2 = Dot3(rel, rel);
    const float d = std::sqrt(d2);
    s += ((1 - g_bank->distMix) * d + d2 * g_bank->distMix) * g_bank->distW;
    s -= Dot3(rel, c.left) * g_bank->sideW;
    if (targetPos != nullptr) {
        const float tx = targetPos[0] - e.pos[0], ty = targetPos[1] - e.pos[1], tz = targetPos[2] - e.pos[2];
        const float dt2 = tx * tx + ty * ty + tz * tz;
        if (dt2 > 1e-5f)
            s += std::sqrt(dt2) * g_bank->fromTargetW;
    }
    if ((e.flags & InMelee) != 0)
        s += g_bank->melee;
    const float span = g_bank->angOuter - g_bank->angInner;
    if (e.aFace < g_bank->angOuter) {
        const float t = Clamp01((e.aFace - g_bank->angInner) / span);
        const float k = (1 - t) * (1 - t);
        s += (1 - k) * g_bank->faceIn + k * g_bank->faceOut;
    }
    if (e.aCam < g_bank->angOuter) {
        const float t = Clamp01((e.aCam - g_bank->angInner) / span);
        const float k = (1 - t) * (1 - t);
        s += (1 - k) * g_bank->camIn + k * g_bank->camOut;
    }
    if (d < e.radius || d < kCloseDistance)
        s += g_bank->close;
    if ((e.flags & CameraRay) != 0)
        s += g_bank->camRay;
    if ((e.flags & PvpPriority) != 0)
        s += (e.flags & Player) != 0 ? g_bank->pvpPlayer : g_bank->pvpNpc;
    if ((e.flags & OwnObject) != 0)
        s += g_bank->ownObject;
    s += g_bank->cone * e.cone;
    e.score = s;
    e.tabScore = s;
    if ((e.flags & (Unit | Enemy)) == (Unit | Enemy) && Casting(e.object))
        e.tabScore += g_bank->casting;
}

int __cdecl Gather(uint64_t guid, void *arg) {
    const auto &ctx = *static_cast<const Context *>(arg);
    Entry e{};
    if (Admit(ctx, guid, e))
        g_entries.push_back(e);
    return 1;
}

void Build() {
    g_bank = Tab::HoldActive() ? &kHoldBank : &kNormalBank;
    g_entries.clear();
    g_softOrder.clear();
    g_tabOrder.clear();
    g_allFlags = 0;
    g_lockedInCone = false;
    Context ctx{};
    ctx.player = Unit::LocalPlayer();
    Camera camera;
    if (ctx.player == nullptr || !ReadCamera(camera))
        return;
    ctx.playerGuid = Unit::LocalPlayerGuid().value();
    ctx.moverGuid = Object::ReadGlobal<uint64_t>(Offsets::VAR_ACTIVE_MOVER_GUID);
    void *mover = Object::ByGuid(ctx.moverGuid, Offsets::OBJ_FLAGS_UNIT);
    ctx.mover.object = mover != nullptr ? mover : ctx.player;
    ctx.mover.guid = mover != nullptr ? ctx.moverGuid : ctx.playerGuid;
    if (!Unit::Position::Read(ctx.mover.object, ctx.mover.pos) || !ReadBox(ctx.mover.object, ctx.mover))
        return;
    const float facing =
        Object::Virtual<FloatVirtual_t>(ctx.mover.object, Offsets::OFF_CGOBJECT_VTBL_GET_FACING)(ctx.mover.object);
    ctx.pvp.context = PvpContext(ctx.player);
    ctx.pvp.self = ctx.pvp.context || PvpUnit(ctx.player, ctx.player);
    ctx.pvp.mode = CVar::Int(g_pvp);

    using Enum_t = int(__cdecl *)(int(__cdecl *)(uint64_t, void *), void *);
    reinterpret_cast<Enum_t>(Offsets::FUN_CLNT_OBJ_MGR_ENUM_VISIBLE_OBJECTS)(&Gather, &ctx);

    bool lockedInCone = false;
    for (Entry &e : g_entries)
        lockedInCone |= Geometry(camera, ctx.mover, facing, e);
    g_lockedInCone = lockedInCone;

    float targetPos[3];
    void *target = Object::ByGuid(Object::ReadGlobal<uint64_t>(Offsets::VAR_TARGET_GUID), Offsets::OBJ_FLAGS_OBJECT);
    const bool haveTarget = target != nullptr && Unit::Position::Read(target, targetPos);
    const float combat = (lockedInCone || CVar::Int(g_relaxation) == 0) ? g_bank->combat : 0;
    for (Entry &e : g_entries) {
        Score(camera, ctx.mover, haveTarget ? targetPos : nullptr, combat, e);
        g_allFlags |= e.flags;
        g_softOrder.push_back(&e);
        g_tabOrder.push_back(&e);
    }
    std::stable_sort(g_softOrder.begin(), g_softOrder.end(),
                     [](const Entry *a, const Entry *b) { return a->score > b->score; });
    std::stable_sort(g_tabOrder.begin(), g_tabOrder.end(),
                     [](const Entry *a, const Entry *b) { return a->tabScore > b->tabScore; });
}

void Rebuild(uint32_t now) {
    g_built = true;
    g_lastBuild = now;
    Build();
}

const Entry *Find(uint64_t guid) {
    for (const Entry &e : g_entries)
        if (e.guid == guid)
            return &e;
    return nullptr;
}

void Register() {
    g_combatLock = CVar::Register("TargetPriorityCombatLock",
        "1=Lock to in-combat targets when starting from an in-combat target. 2=Further restrict to in-combat with player.", "1");
    g_relaxation = CVar::Register("TargetPriorityCombatLockContextualRelaxation",
        "1=Enables relaxation of combat lock based on context (eg. no in-combat target infront)", "1");
    g_pvp = CVar::Register("TargetPriorityPvp",
        "When in pvp, give higher priority to players and important pvp targets (1 = players & npc bosses, 2 = all pvp targets, 3 = players only)", "1");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

bool Update() {
    if (!Object::InWorld() || g_pvp == nullptr) {
        Invalidate();
        return false;
    }
    const uint32_t now = Time::Clock::NowMs();
    if (g_built && now - g_lastBuild < kUpdateDelayMs)
        return false;
    Rebuild(now);
    return true;
}

void Refresh() {
    if (!Object::InWorld() || g_pvp == nullptr) {
        Invalidate();
        return;
    }
    const uint32_t now = Time::Clock::NowMs();
    if (!g_built || g_lastBuild != now)
        Rebuild(now);
}

void Invalidate() {
    g_entries.clear();
    g_softOrder.clear();
    g_tabOrder.clear();
    g_allFlags = 0;
    g_lockedInCone = false;
    g_built = false;
}

size_t TabSize() { return g_tabOrder.size(); }

uint64_t TabGuid(size_t rank) { return g_tabOrder[rank]->guid; }

uint32_t TabFlags(size_t rank) { return g_tabOrder[rank]->flags; }

int TabRank(uint64_t guid) {
    if (guid == 0)
        return -1;
    for (size_t i = 0; i < g_tabOrder.size(); ++i)
        if (g_tabOrder[i]->guid == guid)
            return static_cast<int>(i);
    return -1;
}

bool LockedInCone() { return g_lockedInCone; }

int CombatLockMode() { return CVar::Int(g_combatLock); }

bool CombatLockedWith(uint64_t guid) {
    void *player = Unit::LocalPlayer();
    void *unit = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT);
    return player != nullptr && unit != nullptr && CombatLocked(player, unit);
}

bool CombatLockRelaxation() { return CVar::Int(g_relaxation) != 0; }

bool PvpLockedWith(uint64_t guid) {
    void *player = Unit::LocalPlayer();
    void *unit = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT);
    return player != nullptr && unit != nullptr && PvpContext(player) && CVar::Int(g_pvp) == 2 &&
           (PvpUnit(player, unit) || (PvpFlags(unit) & Offsets::UNIT_PVP_FLAG_PVP) != 0);
}

bool CameraYaw(float &yaw) {
    Camera camera;
    if (!ReadCamera(camera))
        return false;
    yaw = camera.yaw;
    return true;
}

uint32_t FlagsOf(uint64_t guid) {
    const Entry *e = Find(guid);
    return e != nullptr ? e->flags : 0;
}

bool Has(uint64_t guid, uint32_t mask) {
    if (guid == 0)
        return false;
    if ((FlagsOf(guid) & mask) == mask)
        return true;
    return (mask & Friend) != 0 && guid == Unit::LocalPlayerGuid().value();
}

uint64_t First(uint32_t type, int arc) {
    if ((g_allFlags & type) != type)
        return 0;
    // An interact candidate needs no InRange: its 16 yd gather is its range.
    const uint32_t need = type | InFrustum | Visible | ((type & Interact) != 0 ? 0 : InRange);
    const uint32_t any = arc == 0   ? (PointBlank | CameraRay | FacingRay)
                         : arc == 1 ? (PointBlank | CameraRay | FacingRay | InCone)
                                    : InFrustum;
    for (const Entry *e : g_softOrder)
        if ((e->flags & Excluded) == 0 && (e->flags & need) == need && (e->flags & any) != 0)
            return e->guid;
    return 0;
}

} // namespace Target::Priority

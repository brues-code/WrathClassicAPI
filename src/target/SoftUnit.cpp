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

// The soft enemy and soft friend, and the soft driver all three soft targets
// (with Target::SoftInteract) run from: the `softenemy` / `softfriend` /
// `anyenemy` / `anyfriend` / `anytarget` tokens, PLAYER_SOFT_ENEMY_CHANGED /
// PLAYER_SOFT_FRIEND_CHANGED and the SoftTargetEnemy* / SoftTargetFriend* /
// SoftTargetMatchLocked / SoftTargetWithLocked cvars, as the 3.80.2 Classic
// client runs them (ClassicAPI's docs/notes/soft-targeting-3802.md).
//
// The per-frame soft driver (3.80.2's FUN_1405dd710 around FUN_1405e0650):
//   1. the candidate list (Target::Priority) is rebuilt when its delay has
//      passed; with a target and SoftTargetWithLocked 0 all three soft
//      targets are cleared instead;
//   2. on a rebuild, the pick (FUN_1405e1410): with SoftTargetMatchLocked 1
//      or 2 the target is the side's soft unit when it is that side's
//      candidate, even with the side off. Otherwise the first candidate of
//      the side in soft order that is in view, in range and inside the
//      side's arc;
//   3. every frame, the check that keeps them (FUN_1405e1900): still that
//      side's candidate and no critter, within SoftTarget<Side>Range of the
//      player; the soft enemy is also dropped when it is the target and the
//      player is attacking it (unless SoftTargetWithLocked 2). Between
//      rebuilds a soft unit can only be dropped, never replaced;
//   4. SoftTargetForce (Target::Reason);
//   5. the events of the sides that changed: interact, enemy, friend.
// Around them, Target::Reason drops a loose target whose object is gone
// (first) and expires a loose target that left the list (last, on a
// rebuild). A side is on with SoftTarget<Side> 2 or 3 and a range above 0.

#include "target/SoftUnit.h"

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "event/Custom.h"
#include "object/Object.h"
#include "target/Priority.h"
#include "target/Reason.h"
#include "target/SoftInteract.h"
#include "target/SoftTarget.h"
#include "target/Tab.h"
#include "tick/FrameTick.h"
#include "unit/Player.h"
#include "unit/TokenEvents.h"

namespace Target::SoftUnit {

namespace {

constexpr const char kEnemyChanged[] = "PLAYER_SOFT_ENEMY_CHANGED";
constexpr const char kFriendChanged[] = "PLAYER_SOFT_FRIEND_CHANGED";
const Event::Custom::AutoReserve _enemyChanged{kEnemyChanged};
const Event::Custom::AutoReserve _friendChanged{kFriendChanged};

struct State {
    uint32_t type; // the side's candidate flag
    const char *changed;
    CVar::Handle enable;
    CVar::Handle arc;
    CVar::Handle range;
    uint64_t soft;
};

State g_enemy{Priority::Enemy, kEnemyChanged};
State g_friend{Priority::Friend, kFriendChanged};

CVar::Handle g_matchLocked = nullptr;
CVar::Handle g_withLocked = nullptr;

State &Of(Side side) { return side == Side::Enemy ? g_enemy : g_friend; }

bool On(const State &st) { return SoftTarget::Enabled(st.enable) && CVar::Float(st.range) > 0.0f; }

// FUN_1405e1280 for enemy / friend.
uint64_t Pick(const State &st, uint32_t lockedFlags, uint64_t target) {
    if ((lockedFlags & st.type) != 0)
        return target;
    if (!On(st))
        return 0;
    return Priority::First(st.type, CVar::Int(st.arc));
}

// FUN_1405e1410's locked-target match.
uint32_t LockedFlags(uint64_t target) {
    return target != 0 && CVar::Int(g_matchLocked) != 0 && !Reason::IsLoose() ? Priority::FlagsOf(target) : 0;
}

bool PlayerAttacking() {
    void *player = Unit::LocalPlayer();
    return player != nullptr && Object::Read<uint64_t>(player, Offsets::OFF_UNIT_MELEE_VICTIM) != 0;
}

// FUN_1405e1900 for enemy / friend.
void Validate(State &st, uint64_t target) {
    if (st.soft == 0)
        return;
    bool keep = (Priority::FlagsOf(st.soft) & (st.type | Priority::Critter)) == st.type &&
                SoftTarget::WithinRange(st.soft, Offsets::OBJ_FLAGS_UNIT, st.range);
    if (keep && &st == &g_enemy && st.soft == target && !Reason::IsLoose() && CVar::Int(g_withLocked) != 2)
        keep = !PlayerAttacking();
    if (!keep)
        st.soft = 0;
}

void Changed(State &st, uint64_t old) {
    if (st.soft == old)
        return;
    // The token's unit events follow the pick, so the watch moves before the
    // event fires.
    Unit::TokenEvents::Refresh(old);
    Unit::TokenEvents::Refresh(st.soft);
    Event::Custom::Fire(Event::Custom::Lookup(st.changed), "");
}

void ClearAll() {
    g_enemy.soft = 0;
    g_friend.soft = 0;
    SoftInteract::Clear();
}

void OnFrameTick() {
    Reason::DropVanished();
    const uint64_t oldEnemy = g_enemy.soft;
    const uint64_t oldFriend = g_friend.soft;
    bool rebuilt = false;
    if (!Object::InWorld() || g_withLocked == nullptr) {
        Priority::Invalidate();
        ClearAll();
    } else {
        rebuilt = Priority::Update();
        Tab::HoldStep();
        const uint64_t target = Reason::Selection();
        const bool allowed = target == 0 || CVar::Int(g_withLocked) != 0;
        if (!allowed) {
            // Cleared instead of rebuilt: no list, so no loose-target expiry.
            ClearAll();
            Priority::Invalidate();
            rebuilt = false;
        } else if (rebuilt) {
            const uint32_t locked = LockedFlags(target);
            g_enemy.soft = Pick(g_enemy, locked, target);
            g_friend.soft = Pick(g_friend, locked, target);
            SoftInteract::Pick(locked, target);
        }
        SoftInteract::Validate();
        Validate(g_enemy, target);
        Validate(g_friend, target);
        if (allowed)
            Reason::ApplyForce();
    }
    SoftInteract::Notify();
    Changed(g_enemy, oldEnemy);
    Changed(g_friend, oldFriend);
    if (rebuilt)
        Reason::Expire();
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrameTick};

void Register() {
    g_enemy.enable = CVar::Register("SoftTargetEnemy",
        "Sets when enemy soft targeting should be enabled. 0=off, 1=gamepad, 2=KBM, 3=always", "0");
    g_enemy.arc = CVar::Register("SoftTargetEnemyArc",
        "0 = No yaw arc allowance, must be directly in front. 1 = Must be in front yaw arc. 2 = Can be anywhere in tab targeting area.", "2");
    g_enemy.range = CVar::Register("SoftTargetEnemyRange",
        "Max range to soft target enemies (limited to tab targeting range)", "45");
    g_friend.enable = CVar::Register("SoftTargetFriend",
        "Sets when friend soft targeting should be enabled. 0=off, 1=gamepad, 2=KBM, 3=always", "0");
    g_friend.arc = CVar::Register("SoftTargetFriendArc",
        "0 = No yaw arc allowance, must be directly in front. 1 = Must be in front yaw arc. 2 = Can be anywhere in targeting area.", "2");
    g_friend.range = CVar::Register("SoftTargetFriendRange",
        "Max range to soft target friends (limited to tab targeting range)", "45");
    g_matchLocked = CVar::Register("SoftTargetMatchLocked",
        "Match appropriate soft target to locked target. 1 = hard locked target only, 2 = for targets you attack", "1");
    g_withLocked = CVar::Register("SoftTargetWithLocked",
        "Allows soft target selection while player has a locked target. 2 = always do soft targeting", "1");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

uint64_t Get(Side side) { return Of(side).soft; }

int WithLocked() { return g_withLocked != nullptr ? CVar::Int(g_withLocked) : 1; }

bool Enabled(Side side) { return Of(side).enable != nullptr && On(Of(side)); }

int Arc(Side side) { return Of(side).arc != nullptr ? CVar::Int(Of(side).arc) : 0; }

// 3.80.2's ActionTarget (FUN_1405dd580).
uint64_t GetAny(Side side) {
    const State &st = Of(side);
    const uint64_t target = Reason::Selection();
    if (st.soft == 0)
        return target;
    if (target == 0 || st.soft == target || Reason::IsLoose())
        return st.soft;
    return Priority::Has(target, st.type) ? target : st.soft;
}

// 3.80.2's AnyTarget (FUN_1405dd690).
uint64_t AnyTarget() {
    const uint64_t target = Reason::Selection();
    if (target == 0 || Reason::IsLoose()) {
        if (g_enemy.soft != 0)
            return g_enemy.soft;
        if (g_friend.soft != 0)
            return g_friend.soft;
        if (target == 0)
            return SoftInteract::Get();
    }
    return target;
}

} // namespace Target::SoftUnit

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

#pragma once

#include <cstdint>

namespace Target::Reason {

// Why the target was set — the 3.80.2 client's set-target reasons, by its
// own values (ClassicAPI's docs/notes/soft-targeting-3802.md). Only the ones
// something here sets are listed.
enum Why : int {
    None = 0,
    Auto = 1,        // set by the game: TargetEnemyAttacker, InteractUnit on a name or plain token
    Locked = 2,      // stored for Attack, and for Auto with TargetAutoLock
    Attack = 3,      // the melee attack's own selects; never stored
    Force = 4,       // SoftTargetForce: hidden from `target`, no PLAYER_TARGET_CHANGED
    InteractKey = 5, // InteractUnit on a soft / any token
    AutoSpell = 6,   // TargetAutoEnemy / TargetAutoFriend: your spell landed on the soft unit
    Chosen = 8,      // every other select: TargetUnit, assist, the engine's own Tab, ...
    Click = 9,       // a mouse click on the object in the world
    Tab = 10,        // Tab on the scored list (TargetNearestUseNew)
};

// The current target, or 0.
uint64_t Selection();

// The current target's reason; None with no target.
Why Current();

// The reason is a loose one (IsTargetLoose): the target was set by the game
// or soft targeting, not chosen.
bool IsLoose();

// A Force target: the `target` token names nobody for it.
bool Hidden();

// `guid` is one of the soft targets: the soft enemy, friend or interact.
bool IsSoftTarget(uint64_t guid);

// Sets (or with 0 clears) the target for `why`, by 3.80.2's rules: a loose
// reason never replaces a chosen target (and Auto replaces only an Auto
// one), Force over a loose target keeps that target's reason, Attack (and
// Auto with TargetAutoLock) is stored as Locked, and setting the same target
// again only raises its reason.
void Set(uint64_t guid, Why why);

// Changes the current target's reason in place: no select, no event
// (3.80.2's Tab over a loose target that already fits).
void Promote(Why why);

// For its lifetime, the next select is for `why` (by Set()'s rules) instead
// of Chosen: for an engine function that selects on its own, such as the
// world right-click, called on a loose reason's behalf.
class SelectFor {
  public:
    explicit SelectFor(Why why);
    ~SelectFor();
    SelectFor(const SelectFor &) = delete;
    SelectFor &operator=(const SelectFor &) = delete;
};

// For its lifetime, the engine's selects are the melee attack's: a select of
// `settled` (the soft enemy it attacks without selecting it, or 0) is
// dropped, and any other is for Attack unless a SelectFor names a reason.
class Attacking {
  public:
    explicit Attacking(uint64_t settled);
    ~Attacking();
    Attacking(const Attacking &) = delete;
    Attacking &operator=(const Attacking &) = delete;
};

// The soft-target driver's steps, in its order each frame: a loose target
// whose object is gone is cleared; after the soft picks, SoftTargetForce;
// on a frame that rebuilt the candidate list, the loose-target expiry.
void DropVanished();
void ApplyForce();
void Expire();

} // namespace Target::Reason

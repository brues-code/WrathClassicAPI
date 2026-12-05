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

// The soft-interact target — the modern Interact Key: the
// SoftTargetInteract* cvars, the `softinteract` / `anyinteract` tokens and
// PLAYER_SOFT_INTERACT_CHANGED; the key itself is the INTERACTTARGET binding
// calling `C_PlayerInteractionManager.InteractUnit("anyinteract")`
// (unit/Interact.cpp).
//
// As the 3.80.2 Classic client runs it (ClassicAPI's
// docs/notes/soft-targeting-3802.md), from the soft driver (Target::SoftUnit):
//   - the candidates are Target::Priority's interact candidates: units, and
//     game objects within 16 yd, that the cursor over them would show an
//     interact mode for (the engine's own verdict, Cursor::Hover);
//   - the pick, on a rebuild (FUN_1405e1410 / 1280): the target, when it is
//     a chosen (not loose) interact candidate the player can use right now
//     and SoftTargetMatchLocked matches it; else, with the player's own channel
//     object (the fishing bobber) a candidate, the best of those anywhere on
//     screen; else the best interact candidate in view inside
//     SoftTargetInteractArc. The object the player is already interacting
//     with (the open gossip, vendor, loot …) is never picked unless
//     SoftTargetWithLocked is 2;
//   - the check, every frame (FUN_1405e1900): still a candidate the cursor
//     shows an interact mode over, within SoftTargetInteractRange of the
//     player — or, with SoftTargetInteractRangeIsHard 0, usable right now
//     from where the player stands;
//   - PLAYER_SOFT_INTERACT_CHANGED(old, new), first of the three soft events,
//     when the object changes or becomes usable / unusable.
// The defaults are Classic Era's: off, arc 0, range 10, not a hard range.

#include "target/SoftInteract.h"

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "cursor/Hover.h"
#include "cvar/CVar.h"
#include "event/Custom.h"
#include "object/Object.h"
#include "target/Priority.h"
#include "target/Reason.h"
#include "target/SoftTarget.h"
#include "target/SoftUnit.h"
#include "unit/TokenEvents.h"

namespace Target::SoftInteract {

namespace {

using Cursor::Hover::Reach;

constexpr const char kChanged[] = "PLAYER_SOFT_INTERACT_CHANGED";
const Event::Custom::AutoReserve _changed{kChanged};

constexpr int kObjectMask = Offsets::OBJ_FLAGS_UNIT | Offsets::OBJ_FLAGS_GAMEOBJECT;

CVar::Handle g_enable = nullptr;
CVar::Handle g_arc = nullptr;
CVar::Handle g_range = nullptr;
CVar::Handle g_rangeIsHard = nullptr;

uint64_t g_soft = 0;
bool g_now = false; // usable right now
// What the last event told.
uint64_t g_told = 0;
bool g_toldNow = false;

Reach ReachOf(uint64_t guid) {
    void *object = Object::ByGuid(guid, kObjectMask);
    return object != nullptr ? Cursor::Hover::InteractReach(object) : Reach::None;
}

bool On() {
    return SoftTarget::Enabled(g_enable) && (CVar::Float(g_range) > 0.0f || CVar::Int(g_rangeIsHard) == 0);
}

// The object the player is interacting with (CGGameUI's interact target, the
// `npc` token) is left out while SoftTargetWithLocked is below 2.
bool Busy(uint64_t guid) {
    return guid != 0 && guid == Object::ReadGlobal<uint64_t>(Offsets::VAR_INTERACT_TARGET_GUID) &&
           SoftUnit::WithLocked() != 2;
}

bool __cdecl SettingChanged(CVar::Handle, const char *, const char *, void *) {
    Priority::Invalidate();
    return true;
}

void Register() {
    g_enable = CVar::Register("SoftTargetInteract",
        "Sets when soft interact should be enabled. 0=off, 1=gamepad, 2=KBM, 3=always", "0", &SettingChanged);
    g_arc = CVar::Register("SoftTargetInteractArc",
        "0 = No yaw arc allowance, must be directly in front. 1 = Must be in front yaw arc. 2 = Can be anywhere in targeting area.", "0", &SettingChanged);
    g_range = CVar::Register("SoftTargetInteractRange",
        "Max range to soft target interacts (limited to tab targeting and individual interact ranges)", "10", &SettingChanged);
    g_rangeIsHard = CVar::Register("SoftTargetInteractRangeIsHard",
        "Sets if it should be a hard range cutoff, even for something you can interact with right now.", "0", &SettingChanged);
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

uint64_t Get() { return g_soft; }

bool Usable() { return g_soft != 0 && g_now; }

// 3.80.2's ActionTarget for interact (FUN_1405dd580 with 0x100).
uint64_t GetAny() {
    const uint64_t target = Reason::Selection();
    if (g_soft == 0)
        return target;
    if (target == 0 || g_soft == target || Reason::IsLoose() || !Priority::Has(target, Priority::Interact))
        return g_soft;
    return ReachOf(target) == Reach::Now ? target : g_soft;
}

void Pick(uint32_t lockedFlags, uint64_t target) {
    if (!On()) {
        g_soft = 0;
        return;
    }
    if ((lockedFlags & Priority::Interact) != 0 && !Reason::IsLoose() && !Busy(target) &&
        ReachOf(target) == Reach::Now) {
        g_soft = target;
        return;
    }
    g_soft = Priority::First(Priority::Interact | Priority::OwnObject, 2);
    if (g_soft == 0)
        g_soft = Priority::First(Priority::Interact, CVar::Int(g_arc));
    if (Busy(g_soft))
        g_soft = 0;
}

void Validate() {
    g_now = false;
    if (g_soft == 0)
        return;
    const Reach reach = ReachOf(g_soft);
    if (!Priority::Has(g_soft, Priority::Interact) || reach == Reach::None || Busy(g_soft)) {
        g_soft = 0;
        return;
    }
    g_now = reach == Reach::Now;
    if (!SoftTarget::WithinRange(g_soft, kObjectMask, g_range) && (CVar::Int(g_rangeIsHard) != 0 || !g_now)) {
        g_soft = 0;
        g_now = false;
    }
}

void Clear() {
    g_soft = 0;
    g_now = false;
}

void Notify() {
    if (g_soft == g_told && g_now == g_toldNow)
        return;
    const uint64_t old = g_told;
    g_told = g_soft;
    g_toldNow = g_now;
    // A unit `softinteract` gets that token's unit events, so the watch moves
    // before the event.
    if (old != g_soft) {
        Unit::TokenEvents::Refresh(old);
        Unit::TokenEvents::Refresh(g_soft);
    }
    char oldBuf[Guid::STRING_SIZE];
    char newBuf[Guid::STRING_SIZE];
    Event::Custom::Fire(Event::Custom::Lookup(kChanged), "%s%s",
                        old != 0 ? Guid::Format(Guid::Split(old), oldBuf, sizeof oldBuf) : nullptr,
                        g_soft != 0 ? Guid::Format(Guid::Split(g_soft), newBuf, sizeof newBuf) : nullptr);
}

} // namespace Target::SoftInteract

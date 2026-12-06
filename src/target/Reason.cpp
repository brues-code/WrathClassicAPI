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

// Target reasons, SoftTargetForce, TargetAutoLock and IsTargetLoose — the
// 3.80.2 Classic client's model (ClassicAPI's docs/notes/soft-targeting-3802.md,
// "set-target reasons" and "SoftTargetForce in detail").
//
// Every target carries the reason it was set for. Auto, Force, InteractKey
// and AutoSpell are loose (set by the game); the rest are locked. 3.80.2's
// set-target (FUN_1405ddef0) applies, in order:
//   - a loose reason never replaces a locked target (silently dropped); over
//     a loose target, Auto only replaces another Auto target, with another
//     unit, while the player is not attacking or auto-repeating and the old
//     one has left the view;
//   - Force over a loose target keeps that target's reason; Attack is
//     stored as Locked, and so is Auto with TargetAutoLock on (the default);
//   - the same GUID again only raises the reason, and a raise fires
//     PLAYER_TARGET_CHANGED;
//   - a Force target fires no PLAYER_TARGET_CHANGED, and the `target` token
//     names nobody for it (Unit::TokenExtensions, Unit::TokenEvents). The
//     engine target itself is set: the server selection, so a spell with no
//     unit lands on it, and a running melee attack moves to it.
//
// The reason follows the engine's two target calls. CGGameUI::Target takes
// the reason Set() or SelectFor handed it, Click inside a mouse click on an
// object in the world, Attack inside the melee attack's target check
// (Target::SoftAttack), and Chosen from anywhere else; CGGameUI::ClearTarget,
// which every clear goes through, drops it. Their PLAYER_TARGET_CHANGED is
// dropped while a Force target appears, moves or goes. Each new target, and
// each clear, is also handed to Target::Tab, which keeps its cycle state
// from them.
//
// The soft-target driver (Target::SoftUnit) runs the per-frame steps in
// 3.80.2's order (FUN_1405dd710 around its soft driver):
//   - DropVanished: a loose target whose object is gone is cleared;
//   - ApplyForce, after the soft picks: SoftTargetForce (1 enemies, 2
//     friends) sets the target to the soft unit with Force while there is
//     no target or a loose one; with no soft unit and that side's arc 0, it
//     clears the loose target instead. The friend side counts only when
//     there is no soft enemy, so with both sides on a soft enemy holds the
//     target;
//   - Expire, on a frame that rebuilt the candidate list: a Force target
//     that is no longer a soft target is cleared; any other loose target is
//     kept while it is a candidate in view and range (in combat lock: in
//     melee, or in the frustum too).
//
// A loose target is not lit: the engine lights every new target (highlight
// type 0) while the interface shows; 3.80.2 marks only a chosen target, so
// the light goes off while the target is loose.

#include "target/Reason.h"

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "event/Custom.h"
#include "object/Object.h"
#include "target/Priority.h"
#include "target/SoftInteract.h"
#include "target/SoftTarget.h"
#include "target/SoftUnit.h"
#include "target/Tab.h"
#include "tick/FrameTick.h"
#include "unit/Player.h"

#include <cstdarg>
#include <initializer_list>

namespace Target::Reason {

namespace {

using Target_t = void(__cdecl *)(uint64_t guid);
using ClearTarget_t = void(__cdecl *)(uint64_t guid, int send);
using vSignalEvent_t = void(__cdecl *)(int eventID, const char *format, va_list args);
using IsTargeting_t = bool(__cdecl *)();
using Highlight_t = void(__thiscall *)(void *object, char type);

Target_t g_targetOriginal = nullptr;
ClearTarget_t g_clearOriginal = nullptr;
void *g_signalOriginal = nullptr; // unused: the hook forwards to vSignalEvent
Game::Lua::CFunction g_scriptClearOriginal = nullptr;

uint64_t g_guid = 0;      // the target the reason belongs to
Why g_reason = None;      // its reason
Why g_pending = None;     // SelectFor's reason for the next select
Why g_clearWhy = None;    // the reason of a Target(0) in progress
bool g_attacking = false; // inside the melee attack's target check
uint64_t g_settled = 0;   // the unit it attacks without selecting, or 0
bool g_quiet = false;     // drop PLAYER_TARGET_CHANGED
bool g_reforce = false;   // a clear asks for SoftTargetForce next frame
int g_targetChanged = -1; // PLAYER_TARGET_CHANGED's event ID

CVar::Handle g_force = nullptr;
CVar::Handle g_autoLock = nullptr;

bool IsLooseWhy(Why why) { return why == Auto || why == Force || why == InteractKey || why == AutoSpell; }

void Highlight(uintptr_t fn, uint64_t guid) {
    if (void *object = guid != 0 ? Object::ByGuid(guid, Offsets::OBJ_FLAGS_OBJECT) : nullptr)
        reinterpret_cast<Highlight_t>(fn)(object, static_cast<char>(Offsets::HIGHLIGHT_TARGET));
}

void FireTargetChanged() {
    va_list none = nullptr;
    reinterpret_cast<vSignalEvent_t>(Offsets::FUN_VFIRE_EVENT)(g_targetChanged, nullptr, none);
}

// The player is busy with the target: attacking it, or an auto-repeat spell
// (Auto Shot) running.
bool Engaged() {
    void *player = Unit::LocalPlayer();
    return (player != nullptr && Object::Read<uint64_t>(player, Offsets::OFF_UNIT_MELEE_VICTIM) != 0) ||
           Object::ReadGlobal<int>(Offsets::VAR_AUTO_REPEATING_SPELL) != 0;
}

// 3.80.2's loose-reason gate: a loose reason takes an empty target, never a
// locked one. Over a loose target, Force, InteractKey and AutoSpell always
// take it; Auto only replaces another Auto target, with another unit, while
// the player is not engaged and the old target has left the view (no longer
// a candidate in the frustum and not excluded).
bool Admit(Why why, uint64_t guid, uint64_t target, Why current) {
    if (!IsLooseWhy(why) || target == 0)
        return true;
    if (!IsLooseWhy(current))
        return false;
    if (why != Auto)
        return true;
    if (why < current || guid == target || Engaged())
        return false;
    const uint32_t flags = Priority::FlagsOf(target);
    return (flags & (Priority::InFrustum | Priority::Excluded)) != Priority::InFrustum;
}

void __cdecl Target_h(uint64_t guid) {
    const Why asked = g_pending != None ? g_pending : g_attacking ? Attack : Chosen;
    g_pending = None;
    if (g_attacking && guid != 0 && guid == g_settled)
        return;
    if (guid == 0) {
        g_clearWhy = asked;
        g_targetOriginal(guid);
        g_clearWhy = None;
        return;
    }
    const uint64_t target = Selection();
    const Why current = Current();
    if (!Admit(asked, guid, target, current))
        return;
    Why why = asked;
    if (why == Force && target != 0)
        why = current;
    else if (why == Attack || (why == Auto && CVar::Int(g_autoLock) != 0))
        why = Locked;

    if (guid == target) {
        // With a spell awaiting a target the click binds the spell: no raise.
        const bool bindsSpell = reinterpret_cast<IsTargeting_t>(Offsets::FUN_SPELL_IS_TARGETING)();
        g_targetOriginal(guid);
        if (!bindsSpell && why > current) {
            g_guid = guid;
            g_reason = why;
            if (!IsLooseWhy(why) && SoftTarget::HighlightsAllowed())
                Highlight(Offsets::FUN_CGOBJECT_SHOW_HIGHLIGHT, guid);
            FireTargetChanged();
        }
        return;
    }
    const uint64_t oldGuid = g_guid;
    const Why oldReason = g_reason;
    g_guid = guid;
    g_reason = why;
    // 3.80.2 records the last target only when one is replaced or cleared;
    // the engine saves it on every select, 0 when there was none — and
    // SoftTargetForce selects from no target the frame after every clear,
    // which would make TargetLastTarget clear instead of going back.
    auto &last = *reinterpret_cast<uint64_t *>(Offsets::VAR_LAST_TARGET_GUID);
    const uint64_t lastBefore = last;
    g_quiet = why == Force;
    g_targetOriginal(guid);
    g_quiet = false;
    if (target == 0)
        last = lastBefore;
    if (Selection() != guid) {
        // Refused (tainted, charmed), or bound to an awaiting spell instead.
        g_guid = oldGuid;
        g_reason = oldReason;
        return;
    }
    if (IsLooseWhy(why))
        Highlight(Offsets::FUN_CGOBJECT_HIDE_HIGHLIGHT, guid);
    Tab::OnSet(target, guid, why);
}

const Game::HookAutoRegister _targetHook{Offsets::FUN_GAMEUI_TARGET, reinterpret_cast<void *>(&Target_h),
                                         reinterpret_cast<void **>(&g_targetOriginal)};

void __cdecl ClearTarget_h(uint64_t guid, int send) {
    // Target clears the old target unsent before it sets the new one.
    if (send == 0) {
        g_clearOriginal(guid, send);
        return;
    }
    const uint64_t target = Selection();
    g_quiet = Hidden();
    g_clearOriginal(guid, send);
    g_quiet = false;
    if (target == 0 || Selection() != 0)
        return;
    g_guid = 0;
    g_reason = None;
    Tab::OnClear();
    if (g_clearWhy != Force)
        g_reforce = true;
}

const Game::HookAutoRegister _clearHook{Offsets::FUN_GAMEUI_CLEAR_TARGET, reinterpret_cast<void *>(&ClearTarget_h),
                                        reinterpret_cast<void **>(&g_clearOriginal)};

// A mouse click on an object in the world selects it for Click. The
// Interact Key's own OnSpriteRightClick call does not come through here.
using SpriteClick_t = int(__cdecl *)(const void *event);
SpriteClick_t g_spriteClickOriginal = nullptr;

int __cdecl SpriteClick_h(const void *event) {
    const SelectFor click{Click};
    return g_spriteClickOriginal(event);
}

const Game::HookAutoRegister _spriteClickHook{Offsets::FUN_GAMEUI_HANDLE_SPRITE_CLICK,
                                              reinterpret_cast<void *>(&SpriteClick_h),
                                              reinterpret_cast<void **>(&g_spriteClickOriginal)};

// FrameScript_SignalEvent is only va_start around vFrameScript_SignalEvent,
// so the hook does the same, minus PLAYER_TARGET_CHANGED while quiet.
void __cdecl SignalEvent_h(int eventID, const char *format, ...) {
    if (g_quiet && eventID == g_targetChanged)
        return;
    va_list args;
    va_start(args, format);
    reinterpret_cast<vSignalEvent_t>(Offsets::FUN_VFIRE_EVENT)(eventID, format, args);
    va_end(args);
}

const Game::HookAutoRegister _signalHook{Offsets::FUN_FRAMESCRIPT_SIGNAL_EVENT_VARARGS,
                                         reinterpret_cast<void *>(&SignalEvent_h), &g_signalOriginal};

// 3.80.2's next soft-driver pass sets the Force target again before anything
// draws. Ours runs after the frame's OnUpdate, so a clear between two frames
// (a deselect click, Escape) would show one frame without it: the clear asks
// for SoftTargetForce at the head of the next frame instead. Never from
// inside the clear — the engine also clears the target while it tears the
// world down.
void OnFrameHead() {
    if (!g_reforce)
        return;
    g_reforce = false;
    if (Object::InWorld())
        ApplyForce();
}

const Tick::FrameTick::AutoSubscribeBefore _head{&OnFrameHead};

// The engine lights the target again on its own (the interface shown again):
// a loose target stays dark.
void OnFrameTick() {
    if (Object::InWorld() && IsLoose())
        Highlight(Offsets::FUN_CGOBJECT_HIDE_HIGHLIGHT, Selection());
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrameTick};

// ClearTarget, as 3.80.2's (FUN_140ded3b0): it clears the target as before,
// but answers 1 only for a target that is not a loose soft target (the soft
// interact, enemy or friend), or while the player attacks. So Escape
// (ToggleGameMenu's `elseif ( ClearTarget() )`) opens the game menu over a
// SoftTargetForce target, which Force sets again.
int __cdecl ScriptClearTarget_h(void *L) {
    const uint64_t target = Selection();
    const bool cleared = (target != 0 && !(IsLoose() && IsSoftTarget(target))) || Engaged();
    const int results = g_scriptClearOriginal(L);
    Game::Lua::SetTop(L, -2);
    if (cleared)
        Game::Lua::PushNumber(L, 1.0);
    else
        Game::Lua::PushNil(L);
    return results;
}

const Game::HookAutoRegister _scriptClearHook{Offsets::FUN_SCRIPT_CLEAR_TARGET,
                                              reinterpret_cast<void *>(&ScriptClearTarget_h),
                                              reinterpret_cast<void **>(&g_scriptClearOriginal)};

int __cdecl Script_IsTargetLoose(void *L) {
    Game::Lua::PushBool(L, IsLoose());
    return 1;
}

// TargetToggle, as 3.80.2's (FUN_140dee230): a loose target becomes chosen
// (locked), a chosen one is cleared. Then, with no target or a loose one,
// the soft enemy, else the soft friend, else (with no target) the soft
// interact object becomes the chosen target. The soft units are the last
// frame's, as 3.80.2's clear leaves them.
int __cdecl Script_TargetToggle(void *) {
    if (Object::ReadGlobal<const char *>(Offsets::VAR_LUA_TAINTED) != nullptr) {
        using BlockedFeedback_t = void(__cdecl *)(void *object, int type);
        reinterpret_cast<BlockedFeedback_t>(Offsets::FUN_SHOW_BLOCKED_ACTION_FEEDBACK)(nullptr, 0);
        return 0;
    }
    const uint64_t target = Selection();
    if (target != 0)
        Set(IsLoose() ? target : 0, Chosen);
    const uint64_t now = Selection();
    if (now != 0 && !IsLoose())
        return 0;
    uint64_t pick = SoftUnit::Get(SoftUnit::Side::Enemy);
    if (pick == 0)
        pick = SoftUnit::Get(SoftUnit::Side::Friend);
    if (pick == 0 && now == 0)
        pick = SoftInteract::Get();
    if (pick != 0)
        Set(pick, Chosen);
    return 0;
}

void Register() {
    g_autoLock = CVar::Register("TargetAutoLock", "Lock targets auto-set by the game", "1");
    g_force = CVar::Register("SoftTargetForce", "Auto-set target to match soft target. 1 = for enemies, 2 = for friends",
                             "1");
    g_targetChanged = Event::Custom::Lookup("PLAYER_TARGET_CHANGED");
    Game::Lua::RegisterGlobalFunction("IsTargetLoose", &Script_IsTargetLoose);
    Game::Lua::RegisterGlobalFunction("TargetToggle", &Script_TargetToggle);
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

uint64_t Selection() { return Object::ReadGlobal<uint64_t>(Offsets::VAR_TARGET_GUID); }

Why Current() {
    const uint64_t selection = Selection();
    if (selection == 0)
        return None;
    // A target set without CGGameUI::Target (no such path is known) is
    // taken as chosen.
    return selection == g_guid ? g_reason : Chosen;
}

bool IsLoose() { return IsLooseWhy(Current()); }

bool Hidden() { return Current() == Force; }

bool IsSoftTarget(uint64_t guid) {
    return guid != 0 && (guid == SoftUnit::Get(SoftUnit::Side::Enemy) || guid == SoftUnit::Get(SoftUnit::Side::Friend) ||
                         guid == SoftInteract::Get());
}

void DropVanished() {
    if (!Object::InWorld()) {
        g_guid = 0;
        g_reason = None;
        return;
    }
    if (IsLoose() && Object::ByGuid(Selection(), Offsets::OBJ_FLAGS_OBJECT) == nullptr)
        Set(0, Chosen);
}

void ApplyForce() {
    const uint64_t target = Selection();
    if (g_force == nullptr || (target != 0 && !IsLoose()))
        return;
    const int force = CVar::Int(g_force);
    // The first forced side with a soft unit holds the target; with none, a
    // forced side with arc 0 clears it.
    bool clear = false;
    for (const SoftUnit::Side side : {SoftUnit::Side::Enemy, SoftUnit::Side::Friend}) {
        if ((force & (side == SoftUnit::Side::Enemy ? 1 : 2)) == 0)
            continue;
        const uint64_t soft = SoftUnit::Get(side);
        if (soft != 0) {
            if (soft != target)
                Set(soft, Force);
            return;
        }
        clear |= SoftUnit::Arc(side) == 0;
    }
    if (clear && target != 0)
        Set(0, Force);
}

void Expire() {
    if (!IsLoose())
        return;
    const uint64_t target = Selection();
    if (Current() == Force) {
        if (!IsSoftTarget(target))
            Set(0, Chosen);
        return;
    }
    const uint32_t flags = Priority::FlagsOf(target);
    if ((flags & Priority::CombatLock) != 0 && (flags & Priority::InMelee) != 0)
        return;
    const uint32_t need = (flags & Priority::CombatLock) != 0
                              ? (Priority::InFrustum | Priority::Visible | Priority::InRange)
                              : (Priority::Visible | Priority::InRange);
    if ((flags & need) != need)
        Set(0, Chosen);
}

SelectFor::SelectFor(Why why) { g_pending = why; }

SelectFor::~SelectFor() { g_pending = None; }

Attacking::Attacking(uint64_t settled) {
    g_attacking = true;
    g_settled = settled;
}

Attacking::~Attacking() {
    g_attacking = false;
    g_settled = 0;
}

void Set(uint64_t guid, Why why) {
    const SelectFor pending{why};
    reinterpret_cast<Target_t>(Offsets::FUN_GAMEUI_TARGET)(guid);
}

void Promote(Why why) {
    const uint64_t selection = Selection();
    if (selection == 0)
        return;
    g_guid = selection;
    g_reason = why;
    if (!IsLooseWhy(why) && SoftTarget::HighlightsAllowed())
        Highlight(Offsets::FUN_CGOBJECT_SHOW_HIGHLIGHT, selection);
}

} // namespace Target::Reason

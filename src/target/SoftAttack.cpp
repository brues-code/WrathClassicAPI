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

// Action targeting for melee: an attack with no unit given goes to
// `anyenemy` — the soft enemy, or a locked target that is an enemy
// candidate — and attacking that unit leaves the target as it is (3.80.2's
// attack path, FUN_1414c6cb0: it sets the target, reason Attack, only for a
// unit other than that action target). A friendly locked target does not
// stop the attack from going to the soft enemy.
//
// 3.3.5 selects whatever it attacks, in its target check
// (CGUnit_C::VerifyAttackIconPressed): with no unit given it takes the
// target, drops a friendly one and targets the nearest enemy, else selects
// the unit and reads it back; then it selects the unit again. The swing
// start that follows (CGPlayer_C::MeleeModeEnter) selects it once more.
// 3.80.2's swing start (FUN_141462440) selects nothing. To attack the
// action enemy without selecting it, the check is handed that unit as given
// (no fallback, no read-back), and the selects of it in the check and in
// the swing start are dropped (Reason::Attacking). Everything else — the
// state errors, the mounted range, the final CanAttack test — is the
// engine's own. Every other select in either is the Attack reason: a new
// unit becomes the locked target, and the current one keeps its reason — a
// Force target stays hidden, as attacking it is not choosing it.
//
// The check runs for AttackTarget, StartAttack, a spell that starts combat
// (Heroic Strike, Sunder Armor: the cast request checks its unit here, and
// Target::SoftCast has already handed it the soft enemy) and the swing a
// spell starts. The attack follows the soft enemy through SoftTargetForce:
// Force moves the target to each new soft enemy, and the engine's target
// setter carries a running attack to the new target, as 3.80.2's does.
// With no soft enemy the check runs as stock 3.3.5 has it (and targets the
// nearest enemy).
//
// With a ranged weapon the attack is a repeating step (the auto-ranged
// handler): in melee range it starts the swing, else it casts the
// auto-ranged spell. 3.3.5's step works on the target; 3.80.2's
// (LAB_141462b50, registered by FUN_141462440) on the action enemy. So the
// step's reads of the target are pointed at a GUID the hook fills with the
// action enemy — with no soft enemy, that is the target, as before.

#include "Game.h"
#include "Offsets.h"
#include "object/Object.h"
#include "target/Reason.h"
#include "target/SoftUnit.h"
#include "unit/Player.h"

#include <windows.h>

#include <cstdint>

namespace Target::SoftAttack {

namespace {

using Verify_t = int(__fastcall *)(void *unit, void *edx, uint64_t *target, int useGiven, int checkRange, bool autoTarget,
                                   bool showErrors);

Verify_t g_original = nullptr;

bool IsLocalPlayer(void *unit) { return unit != nullptr && Object::Guid(unit) == Unit::LocalPlayerGuid().value(); }

// `victim` when it is the action enemy and not the target: the unit whose
// select is dropped. Else 0.
uint64_t Settled(uint64_t victim) {
    return victim != 0 && victim == SoftUnit::GetAny(SoftUnit::Side::Enemy) && victim != Reason::Selection() ? victim
                                                                                                            : 0;
}

int __fastcall Verify_h(void *unit, void *edx, uint64_t *target, int useGiven, int checkRange, bool autoTarget,
                        bool showErrors) {
    if (target == nullptr || !IsLocalPlayer(unit))
        return g_original(unit, edx, target, useGiven, checkRange, autoTarget, showErrors);
    const uint64_t settled =
        Settled(*target != 0 || useGiven != 0 ? *target : SoftUnit::GetAny(SoftUnit::Side::Enemy));
    const Reason::Attacking attack{settled};
    if (settled == 0)
        return g_original(unit, edx, target, useGiven, checkRange, autoTarget, showErrors);
    *target = settled;
    return g_original(unit, edx, target, 1, checkRange, autoTarget, showErrors);
}

const Game::HookAutoRegister _hook{Offsets::FUN_UNIT_VERIFY_ATTACK, reinterpret_cast<void *>(&Verify_h),
                                   reinterpret_cast<void **>(&g_original)};

using MeleeModeEnter_t = void(__fastcall *)(void *player, void *edx, const uint64_t *target);

MeleeModeEnter_t g_meleeOriginal = nullptr;

void __fastcall MeleeModeEnter_h(void *player, void *edx, const uint64_t *target) {
    if (target == nullptr || !IsLocalPlayer(player))
        return g_meleeOriginal(player, edx, target);
    const Reason::Attacking attack{Settled(*target)};
    g_meleeOriginal(player, edx, target);
}

const Game::HookAutoRegister _meleeHook{Offsets::FUN_PLAYER_MELEE_MODE_ENTER,
                                        reinterpret_cast<void *>(&MeleeModeEnter_h),
                                        reinterpret_cast<void **>(&g_meleeOriginal)};

// The auto-ranged step's unit (CGPlayer_C::AutoCombatModeEventHandler). Its
// two loads of the target are pointed here, and each step fills it with the
// action enemy first.
uint64_t g_autoRangedUnit = 0;

using AutoCombatStep_t = int(__cdecl *)(const void *data, void *param);

AutoCombatStep_t g_autoCombatOriginal = nullptr;

int __cdecl AutoCombatStep_h(const void *data, void *param) {
    g_autoRangedUnit = SoftUnit::GetAny(SoftUnit::Side::Enemy);
    return g_autoCombatOriginal(data, param);
}

const Game::HookAutoRegister _autoCombatHook{Offsets::FUN_PLAYER_AUTO_COMBAT_STEP,
                                             reinterpret_cast<void *>(&AutoCombatStep_h),
                                             reinterpret_cast<void **>(&g_autoCombatOriginal)};

// Points the 4-byte absolute operand at `operand` to `to`, when it still
// holds `from`.
void RedirectOperand(uintptr_t operand, uint32_t from, const void *to) {
    auto *site = reinterpret_cast<uint32_t *>(operand);
    DWORD protect = 0;
    if (!VirtualProtect(site, sizeof(*site), PAGE_EXECUTE_READWRITE, &protect))
        return;
    if (*site == from)
        *site = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(to));
    VirtualProtect(site, sizeof(*site), protect, &protect);
    FlushInstructionCache(GetCurrentProcess(), site, sizeof(*site));
}

void RedirectAutoRanged() {
    const auto *unit = reinterpret_cast<const uint8_t *>(&g_autoRangedUnit);
    RedirectOperand(Offsets::OPERAND_AUTO_COMBAT_TARGET_LO, Offsets::VAR_TARGET_GUID, unit);
    RedirectOperand(Offsets::OPERAND_AUTO_COMBAT_TARGET_HI, Offsets::VAR_TARGET_GUID + 4, unit + 4);
}

const Game::ModuleAutoRegister _autoreg{&RedirectAutoRanged};

} // namespace

} // namespace Target::SoftAttack

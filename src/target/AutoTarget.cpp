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

// TargetEnemyAttacker — "Auto-Target Enemy when they attack you", as the
// 3.80.2 Classic client does it (ClassicAPI's docs/notes/soft-targeting-3802.md):
// with the cvar on, the target becomes, with the Auto reason, a unit whose
// melee swing lands on the player, or one that starts a spell on the player
// and cannot assist them.
//
// 3.3.5 makes those two picks itself, through TargetAttacker
// (SMSG_ATTACKERSTATEUPDATE and the spell-start handler), which selects the
// attacker while there is no target. The hook replaces that body: the cvar
// gates it, and Target::Reason decides whether the Auto select takes — it
// fills an empty target, never replaces a chosen one, replaces another Auto
// target only once that one has left the view, and is stored locked with
// TargetAutoLock on. Defaults to 1, as stock 3.3.5 behaves.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "target/Reason.h"

#include <cstdint>

namespace Target::AutoTarget {

namespace {

using TargetAttacker_t = void(__cdecl *)(const uint64_t *attacker);

TargetAttacker_t g_original = nullptr; // unused: the hook replaces the body
CVar::Handle g_enemyAttacker = nullptr;

void __cdecl TargetAttacker_h(const uint64_t *attacker) {
    if (attacker != nullptr && *attacker != 0 && g_enemyAttacker != nullptr && CVar::Int(g_enemyAttacker) != 0)
        Reason::Set(*attacker, Reason::Auto);
}

const Game::HookAutoRegister _hook{Offsets::FUN_TARGET_ATTACKER, reinterpret_cast<void *>(&TargetAttacker_h),
                                   reinterpret_cast<void **>(&g_original)};

void Register() {
    g_enemyAttacker = CVar::Register("TargetEnemyAttacker", "Auto-Target Enemy when they attack you", "1");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Target::AutoTarget

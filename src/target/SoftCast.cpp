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

// Action targeting for spells: a spell cast with no unit given goes to
// `anyenemy` when harmful and `anyfriend` when helpful — the soft unit, or a
// locked target that is a candidate of that side (3.80.2's default spell
// target, FUN_1413d1ac0, in ClassicAPI's docs/notes/soft-targeting-3802.md).
// A friendly locked target does not stop a harmful spell from going to the
// soft enemy.
//
// 3.80.2's CastSpell takes the default for a unit that is empty or is the
// target, so `/cast X`, `/cast [@target] X`, an action button, the spellbook
// and item use all go the same way. 3.3.5's cast request
// (Spell_C_CastSpell) gets the target for a Lua call with no unit, and 0
// from the engine's own requests; for the player's fresh request, either is
// replaced by the default before anything reads it:
//   - a ground-targeted spell keeps it (the engine falls back to the target);
//   - a harmful spell takes the unit when it is an enemy candidate, else
//     `anyenemy`; a helpful one the unit when it is a friend candidate
//     (the player too), else `anyfriend` — before autoSelfCast, so a soft
//     friend gets a buff that would have gone to the player. A dead unit is
//     never a friend candidate, so for a helpful spell that may be cast at
//     the dead (Raise Ally) a dead unit is kept too, where 3.80.2's helpful
//     branch keeps only a candidate. The resurrection spells are of neither
//     side and keep it anyway;
//   - with no unit for the side, or a spell of neither side, the unit given,
//     or with none AnyTarget.
// The engine checks the range and binds the unit as for any unit given: a
// soft unit out of range gets its "Out of range", and a unit the spell
// cannot take changes nothing (a self spell still lands on the player, a
// helpful spell at an enemy falls back to autoSelfCast). A pet's cast, and
// a request the engine re-enters with the GUID it settled, keep theirs.
//
// IsActionInRange checks the same unit, as 3.80.2's does (FUN_14175d860:
// the given unit, else the macro's, else the default spell target): inside
// CGActionBar::HasValidTarget, the player's range check with no unit (0 or
// the target) is made against the default. So a heal button turns red for
// an out-of-range soft friend while a hostile Force target is selected, and
// shows a range with no target at all.
//
// The target that follows is 3.80.2's spell-go rule (FUN_1413d7a80): when the
// player's own spell lands and its first hit unit is the soft enemy (a
// harmful spell, TargetAutoEnemy on) or the soft friend (a helpful one,
// TargetAutoFriend on), that unit becomes the target for AutoSpell — loose,
// and never over a locked target (Target::Reason). On a Force target that is
// the same unit, so the raise makes it visible. TargetAutoEnemy defaults to
// 1 (retail's default), TargetAutoFriend to 0 (3.80.2's and Classic Era's).

#include "target/SoftCast.h"

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "net/DataStore.h"
#include "object/Object.h"
#include "spell/Classify.h"
#include "spell/Lookup.h"
#include "target/Priority.h"
#include "target/Reason.h"
#include "target/SoftUnit.h"
#include "unit/Player.h"

#include <cstdint>

namespace Target::SoftCast {

namespace {

using CastSpell_t = bool(__cdecl *)(void *caster, int spellId, void *item, uint64_t target, void *cast,
                                    int confirmed);

CastSpell_t g_original = nullptr;

CVar::Handle g_autoEnemy = nullptr;
CVar::Handle g_autoFriend = nullptr;

// A dead unit, for a spell that may be cast at the dead.
bool TakesDead(const uint8_t *record, uint64_t unit) {
    if ((Object::Read<uint32_t>(record, Offsets::OFF_SPELL_ATTRIBUTES_EX2) &
         Offsets::SPELL_ATTR_EX2_ALLOW_DEAD_TARGET) == 0)
        return false;
    void *object = Object::ByGuid(unit, Offsets::OBJ_FLAGS_UNIT);
    const uint8_t *fields = object != nullptr ? Object::UnitFields(object) : nullptr;
    return fields != nullptr && Object::Read<int32_t>(fields, Offsets::OFF_UNIT_FIELD_HEALTH) <= 0;
}

// 3.80.2's default spell target for `unit`, which is 0 or the target.
uint64_t Default(int spellId, uint64_t unit) {
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellId), record) ||
        (Object::Read<uint32_t>(record, Offsets::OFF_SPELL_TARGETS) & Offsets::SPELL_TARGET_FLAG_DEST_LOCATION) != 0)
        return unit;
    uint64_t side = 0;
    switch (Spell::Classify::IntentOf(record)) {
    case Spell::Classify::Harmful:
        side = unit != 0 && Priority::Has(unit, Priority::Enemy) ? unit : SoftUnit::GetAny(SoftUnit::Side::Enemy);
        break;
    case Spell::Classify::Helpful:
        side = unit != 0 && (Priority::Has(unit, Priority::Friend) || TakesDead(record, unit))
                   ? unit
                   : SoftUnit::GetAny(SoftUnit::Side::Friend);
        break;
    default:
        break;
    }
    if (side != 0)
        return side;
    return unit != 0 ? unit : SoftUnit::AnyTarget();
}

bool __cdecl CastSpell_h(void *caster, int spellId, void *item, uint64_t target, void *cast, int confirmed) {
    if (cast == nullptr && caster != nullptr && Object::Guid(caster) == Unit::LocalPlayerGuid().value() &&
        (target == 0 || target == Reason::Selection()))
        target = Default(spellId, target);
    return g_original(caster, spellId, item, target, cast, confirmed);
}

const Game::HookAutoRegister _hook{Offsets::FUN_SPELL_C_CAST_SPELL, reinterpret_cast<void *>(&CastSpell_h),
                                   reinterpret_cast<void **>(&g_original)};

using HasValidTarget_t = int(__cdecl *)(uint32_t slot, uint64_t target, int *inRange);
using RangeCheck_t = bool(__cdecl *)(void *caster, const uint8_t *spell, uint64_t target, uint8_t *inRange,
                                     bool report, void *cast);

HasValidTarget_t g_hasValidTargetOriginal = nullptr;
RangeCheck_t g_rangeCheckOriginal = nullptr;
bool g_actionRange = false; // inside CGActionBar::HasValidTarget

int __cdecl HasValidTarget_h(uint32_t slot, uint64_t target, int *inRange) {
    g_actionRange = true;
    const int result = g_hasValidTargetOriginal(slot, target, inRange);
    g_actionRange = false;
    return result;
}

const Game::HookAutoRegister _actionRangeHook{Offsets::FUN_ACTIONBAR_HAS_VALID_TARGET,
                                              reinterpret_cast<void *>(&HasValidTarget_h),
                                              reinterpret_cast<void **>(&g_hasValidTargetOriginal)};

bool __cdecl RangeCheck_h(void *caster, const uint8_t *spell, uint64_t target, uint8_t *inRange, bool report,
                          void *cast) {
    if (g_actionRange && spell != nullptr && caster != nullptr &&
        Object::Guid(caster) == Unit::LocalPlayerGuid().value() && (target == 0 || target == Reason::Selection()))
        target = Default(Object::Read<int>(spell, 0), target);
    return g_rangeCheckOriginal(caster, spell, target, inRange, report, cast);
}

const Game::HookAutoRegister _rangeCheckHook{Offsets::FUN_SPELL_RANGE_CHECK_SELECTED,
                                             reinterpret_cast<void *>(&RangeCheck_h),
                                             reinterpret_cast<void **>(&g_rangeCheckOriginal)};

bool On(CVar::Handle cvar) { return cvar != nullptr && CVar::Int(cvar) != 0; }

void Register() {
    g_autoEnemy = CVar::Register("TargetAutoEnemy", "Auto-Target from your single target harmful spells", "1");
    g_autoFriend = CVar::Register("TargetAutoFriend", "Auto-Target from your single target helpful spells", "0");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

// SMSG_SPELL_GO: packed castItem, packed caster, castCount, spellID,
// castFlags, server time, hit count, then each hit unit's full GUID.
void OnSpellCastPacket(uint32_t msgId, void *msg) {
    if (msgId != Offsets::SMSG_SPELL_GO || (!On(g_autoEnemy) && !On(g_autoFriend)))
        return;
    using namespace Net::DataStore;
    ReadPackedGuid(msg); // castItem
    const uint64_t caster = ReadPackedGuid(msg);
    ReadU8(msg); // castCount
    const uint32_t spellId = ReadU32(msg);
    ReadU32(msg); // castFlags
    ReadU32(msg); // server time
    if (ReadU8(msg) == 0)
        return;
    const uint32_t hitLo = ReadU32(msg);
    const uint64_t hit = (static_cast<uint64_t>(ReadU32(msg)) << 32) | hitLo;
    if (Overrun(msg) || caster == 0 || caster != Unit::LocalPlayerGuid().value() || hit == 0)
        return;
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(spellId, record))
        return;
    const Spell::Classify::Intent intent = Spell::Classify::IntentOf(record);
    if ((intent == Spell::Classify::Harmful && On(g_autoEnemy) && hit == SoftUnit::Get(SoftUnit::Side::Enemy)) ||
        (intent == Spell::Classify::Helpful && On(g_autoFriend) && hit == SoftUnit::Get(SoftUnit::Side::Friend)))
        Reason::Set(hit, Reason::AutoSpell);
}

} // namespace Target::SoftCast

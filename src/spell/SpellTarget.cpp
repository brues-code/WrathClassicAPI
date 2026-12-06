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

// The spell-target calls: `UnitSpellTargetName(unit)` and
// `UnitSpellTargetClass(unit)` give the name and class filename of the unit
// that `unit` is casting or channeling at, or nil;
// `UnitShouldDisplaySpellTargetName(unit)` whether there is such a target, and
// `PlayerIsSpellTarget(unit)` whether it is the player.
//
// The target is the one a cast bar shows. 3.80.2's reader (FUN_141bb20a0,
// shared by its four spell-target functions) gives the cast's target only when
// the target (a unit it holds) or the caster is player-controlled
// (UNIT_FLAG_PLAYER_CONTROLLED), so an NPC casting at another NPC shows none.
// Its third case, a creature whose cache record has TypeFlags2 bit 20, has no
// 3.3.5 source: the creature record has one type-flag word.
//
// The target is read while UnitCastingInfo / UnitChannelInfo report the spell,
// with the same test the engine's Script_UnitCastingInfo (0x00611DF0) and
// Script_UnitChannelInfo (0x00612090) apply: the spell's record exists and its
// end has not passed. A cast is aimed at CGUnit_C::m_castingObject, a channel
// at UNIT_FIELD_CHANNEL_OBJECT. Only a unit target counts; a cast at a game
// object (opening a chest) or a ground channel has none.

#include "Game.h"
#include "Guid.h"
#include "cache/Cache.h"
#include "Offsets.h"
#include "dbc/Store.h"
#include "spell/Lookup.h"
#include "time/Clock.h"
#include "unit/Name.h"
#include "unit/Player.h"
#include "unit/Resolve.h"

#include <cstdint>

namespace Spell::SpellTarget {

namespace {

namespace Lua = Game::Lua;

template <typename T> T Read(const void *base, unsigned off) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(base) + off);
}

// Whether the spell in the unit's `spellOff` slot is in progress, as the
// engine's UnitCastingInfo / UnitChannelInfo decide it.
bool InProgress(const void *unit, unsigned spellOff, unsigned endOff) {
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    return Spell::Lookup::CopyRecord(Read<uint32_t>(unit, spellOff), record) &&
           static_cast<int32_t>(Time::Clock::NowMs() - Read<uint32_t>(unit, endOff)) < 0;
}

// The GUID `caster` is casting or channeling at, or an invalid pair.
Guid::Pair TargetOf(const void *caster) {
    if (InProgress(caster, Offsets::OFF_UNIT_CASTING_SPELL_ID, Offsets::OFF_UNIT_CAST_END_MS))
        return {Read<uint32_t>(caster, Offsets::OFF_UNIT_CASTING_OBJECT),
                Read<uint32_t>(caster, Offsets::OFF_UNIT_CASTING_OBJECT + 4)};
    const uint8_t *desc = Unit::Descriptor(caster);
    if (desc != nullptr &&
        InProgress(caster, Offsets::OFF_UNIT_CHANNEL_SPELL_ID, Offsets::OFF_UNIT_CHANNEL_END_MS))
        return {Read<uint32_t>(desc, Offsets::OFF_UNIT_FIELD_CHANNEL_OBJECT),
                Read<uint32_t>(desc, Offsets::OFF_UNIT_FIELD_CHANNEL_OBJECT + 4)};
    return {};
}

bool PlayerControlled(const void *unit) {
    const uint8_t *desc = Unit::Descriptor(unit);
    return desc != nullptr && (Read<uint32_t>(desc, Offsets::OFF_UNIT_FIELD_FLAGS) &
                               Offsets::UNIT_FLAG_PLAYER_CONTROLLED) != 0;
}

// The shown target of the unit named by arg 1, or an invalid pair; raises
// `usage` for a missing or non-string argument.
Guid::Pair ShownTargetForArg(void *L, const char *usage) {
    if (!Lua::IsString(L, 1)) {
        Lua::Error(L, usage);
        return {};
    }
    const void *caster = Unit::ResolveToken(Lua::ToString(L, 1));
    if (caster == nullptr)
        return {};
    const Guid::Pair target = TargetOf(caster);
    if (!target.valid() || !target.IsUnit())
        return {};
    if (PlayerControlled(Guid::ResolveObject(target, Offsets::OBJ_FLAGS_UNIT)) ||
        PlayerControlled(caster))
        return target;
    return {};
}

// The class ID of `guid`: from the unit when the client holds it, NPCs
// included, else from the player name cache. 0 when unknown.
int ClassOf(Guid::Pair guid) {
    if (const uint8_t *desc =
            Unit::Descriptor(Guid::ResolveObject(guid, Offsets::OBJ_FLAGS_UNIT)))
        return Read<uint8_t>(desc, Offsets::OFF_UNIT_DESCRIPTOR_CLASS_BYTE);
    if (const uint8_t *rec = Cache::Record(Cache::KIND_PLAYER, guid.value()))
        return Read<int32_t>(rec, Offsets::OFF_PLAYER_NAME_REC_CLASS);
    return 0;
}

int __cdecl Script_UnitShouldDisplaySpellTargetName(void *L) {
    const Guid::Pair target =
        ShownTargetForArg(L, "Usage: local result = UnitShouldDisplaySpellTargetName(unit)");
    Lua::PushBool(L, target.valid());
    return 1;
}

int __cdecl Script_PlayerIsSpellTarget(void *L) {
    const Guid::Pair target = ShownTargetForArg(L, "Usage: local result = PlayerIsSpellTarget(unit)");
    Lua::PushBool(L, target.valid() && target.value() == Unit::LocalPlayerGuid().value());
    return 1;
}

int __cdecl Script_UnitSpellTargetName(void *L) {
    const Guid::Pair target =
        ShownTargetForArg(L, "Usage: local targetName = UnitSpellTargetName(unit)");
    const char *name = nullptr;
    const char *realm = nullptr;
    if (!target.valid() || !Unit::Name::FromGuid(target, &name, &realm) || name[0] == '\0') {
        Lua::PushNil(L);
        return 1;
    }
    Lua::PushString(L, name);
    return 1;
}

int __cdecl Script_UnitSpellTargetClass(void *L) {
    const Guid::Pair target =
        ShownTargetForArg(L, "Usage: local classFilename = UnitSpellTargetClass(unit)");
    const uint8_t *classRec =
        target.valid() ? DBC::Record(Offsets::VAR_CHRCLASSES_DBC_MIN_INDEX,
                                     Offsets::VAR_CHRCLASSES_DBC_MAX_INDEX,
                                     Offsets::VAR_CHRCLASSES_DBC_INDEX_TABLE, ClassOf(target))
                       : nullptr;
    const char *classFile =
        classRec != nullptr ? Read<const char *>(classRec, Offsets::OFF_CHRCLASSES_FILENAME)
                            : nullptr;
    if (classFile == nullptr || classFile[0] == '\0') {
        Lua::PushNil(L);
        return 1;
    }
    Lua::PushString(L, classFile);
    return 1;
}

void RegisterLuaFunctions() {
    Lua::RegisterGlobalFunction("UnitSpellTargetName", &Script_UnitSpellTargetName);
    Lua::RegisterGlobalFunction("UnitSpellTargetClass", &Script_UnitSpellTargetClass);
    Lua::RegisterGlobalFunction("UnitShouldDisplaySpellTargetName",
                                &Script_UnitShouldDisplaySpellTargetName);
    Lua::RegisterGlobalFunction("PlayerIsSpellTarget", &Script_PlayerIsSpellTarget);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Spell::SpellTarget

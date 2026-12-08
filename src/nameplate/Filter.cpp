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

// Which units get a nameplate, by kind — the per-kind cvars as 3.80.2's
// unit test applies them (FUN_1415d54e0):
//   - a friendly unit needs nameplateShowFriendlyPlayers when it is a player
//     or a player's unit, else nameplateShowFriendlyNpcs. With its switch
//     off, the soft friend still gets its plate while
//     SoftTargetNameplateFriend is on, and the soft interact unit while
//     SoftTargetNameplateInteract is (both off by default);
//   - a unit a player owns is a totem, a pet or a guardian, and needs that
//     kind's cvar for its side: nameplateShowEnemyTotems / Pets / Guardians
//     or nameplateShowFriendlyPlayerTotems / Pets / Guardians;
//   - nameplateShowEnemyMinions and nameplateShowFriendlyPlayerMinions set
//     their side's three kinds when they change (FUN_1419b4260).
//
// 3.3.5's ShouldShowNamePlate already applies the kinds, from the cvars
// behind six globals (VAR_CVAR_NAMEPLATE_SHOW_*); the enemy three carry
// 3.80.2's names, and the friendly three are pointed at cvars of 3.80.2's
// names after each UI load registers 3.3.5's. Its friendly switch,
// nameplateShowFriends, stays: the interface's friendly-nameplate binding
// and option set it. ShouldShowNamePlate is hooked for the rest: a friendly
// unit that the players / npcs switch turns away gets no plate, and a soft
// unit its cvar keeps reads nameplateShowFriends as on for the call. The
// side is the engine's own test.
//
// Defaults are 1, so every plate the game shows stays until a cvar is
// turned off. Not included: nameplateShowAll (plates only in combat) and
// nameplateShowEnemyMinus (a classification this client lacks).

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "object/Object.h"
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"
#include "unit/Player.h"
#include "unit/Resolve.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace NamePlate::Filter {

namespace {

CVar::Handle g_friendlyPlayers = nullptr;
CVar::Handle g_friendlyNpcs = nullptr;
CVar::Handle g_friendlyPlayerPets = nullptr;
CVar::Handle g_friendlyPlayerGuardians = nullptr;
CVar::Handle g_friendlyPlayerTotems = nullptr;
CVar::Handle g_softFriend = nullptr;
CVar::Handle g_softInteract = nullptr;

bool On(CVar::Handle cvar) { return cvar != nullptr && CVar::Int(cvar) != 0; }

CVar::Handle &EngineCVar(uintptr_t global) { return *reinterpret_cast<CVar::Handle *>(global); }

using UnitPair_t = bool(__thiscall *)(void *unit, void *other);

// ShouldShowNamePlate's side: a player is friendly when the active player
// can cooperate with it, any other unit when the active player cannot
// attack it.
bool IsFriendly(void *player, void *unit) {
    if (Object::TypeId(unit) == Offsets::OBJECT_TYPE_PLAYER)
        return reinterpret_cast<UnitPair_t>(Offsets::FUN_UNIT_CAN_COOPERATE)(player, unit);
    return !reinterpret_cast<UnitPair_t>(Offsets::FUN_UNIT_CAN_ATTACK)(player, unit);
}

// A player, or a unit whose charmer, else creator, is a player.
bool IsPlayerSide(const void *unit) {
    if (Object::TypeId(unit) == Offsets::OBJECT_TYPE_PLAYER)
        return true;
    const uint8_t *fields = Unit::Descriptor(unit);
    if (fields == nullptr)
        return false;
    uint64_t owner = Object::Read<uint64_t>(fields, Offsets::OFF_UNIT_FIELD_CHARMED_BY);
    if (owner == 0)
        owner = Object::Read<uint64_t>(fields, Offsets::OFF_UNIT_FIELD_CREATED_BY);
    return Object::ByGuid(owner, Offsets::OBJ_FLAGS_PLAYER) != nullptr;
}

// The soft friend and the soft interact unit keep their plate past the
// friendly switches while their cvar is on.
bool SoftKept(uint64_t guid) {
    return guid != 0 && ((On(g_softFriend) && guid == Target::SoftUnit::Get(Target::SoftUnit::Side::Friend)) ||
                         (On(g_softInteract) && guid == Target::SoftInteract::Get()));
}

using ShouldShow_t = int(__thiscall *)(void *unit, void *worldFrame, float *position);
ShouldShow_t g_original = nullptr;

int __fastcall ShouldShow_h(void *unit, void * /*edx*/, void *worldFrame, float *position) {
    CVar::Handle showFriends = EngineCVar(Offsets::VAR_CVAR_NAMEPLATE_SHOW_FRIENDS);
    const bool splitOn = On(g_friendlyPlayers) && On(g_friendlyNpcs);
    const bool softMatters = On(g_softFriend) || On(g_softInteract);
    void *player = Unit::LocalPlayer();
    if ((splitOn && (!softMatters || On(showFriends))) || player == nullptr || player == unit ||
        !IsFriendly(player, unit))
        return g_original(unit, worldFrame, position);

    const bool kept = SoftKept(Object::Guid(unit));
    if (!kept && !On(IsPlayerSide(unit) ? g_friendlyPlayers : g_friendlyNpcs))
        return 0;
    if (!kept || showFriends == nullptr || On(showFriends))
        return g_original(unit, worldFrame, position);
    auto &value = *reinterpret_cast<int32_t *>(showFriends + Offsets::OFF_CVAR_INT_VALUE);
    value = 1;
    const int shown = g_original(unit, worldFrame, position);
    value = 0;
    return shown;
}

const Game::HookAutoRegister _hook{Offsets::FUN_UNIT_SHOULD_SHOW_NAMEPLATE, reinterpret_cast<void *>(&ShouldShow_h),
                                   reinterpret_cast<void **>(&g_original)};

// nameplateShow*Minions: a change sets the side's three kinds. Registration
// passes a new cvar's default with no previous value, and an existing one's
// value as both; neither is a change.
bool IsChange(const char *prev, const char *value) {
    return prev != nullptr && *prev != '\0' && value != nullptr && std::strcmp(prev, value) != 0;
}

bool __cdecl OnEnemyMinions(CVar::Handle, const char *prev, const char *value, void *) {
    if (IsChange(prev, value))
        for (uintptr_t global : {Offsets::VAR_CVAR_NAMEPLATE_SHOW_ENEMY_PETS,
                                 Offsets::VAR_CVAR_NAMEPLATE_SHOW_ENEMY_GUARDIANS,
                                 Offsets::VAR_CVAR_NAMEPLATE_SHOW_ENEMY_TOTEMS})
            if (CVar::Handle kind = EngineCVar(global))
                CVar::Set(kind, value, true);
    return true;
}

bool __cdecl OnFriendlyPlayerMinions(CVar::Handle, const char *prev, const char *value, void *) {
    if (IsChange(prev, value))
        for (CVar::Handle kind : {g_friendlyPlayerPets, g_friendlyPlayerGuardians, g_friendlyPlayerTotems})
            if (kind != nullptr)
                CVar::Set(kind, value, true);
    return true;
}

void Register() {
    g_friendlyPlayers = CVar::Register("nameplateShowFriendlyPlayers",
                                       "Whether nameplates are shown for friendly players.", "1");
    g_friendlyNpcs =
        CVar::Register("nameplateShowFriendlyNpcs", "Whether nameplates are shown for friendly npcs.", "1");
    g_friendlyPlayerPets = CVar::Register("nameplateShowFriendlyPlayerPets",
                                          "Whether friendly player pet nameplates are shown.", "1");
    g_friendlyPlayerGuardians = CVar::Register("nameplateShowFriendlyPlayerGuardians",
                                               "Whether friendly player guardian nameplates are shown.", "1");
    g_friendlyPlayerTotems = CVar::Register("nameplateShowFriendlyPlayerTotems",
                                            "Whether friendly player totem nameplates are shown.", "1");
    EngineCVar(Offsets::VAR_CVAR_NAMEPLATE_SHOW_FRIENDLY_PETS) = g_friendlyPlayerPets;
    EngineCVar(Offsets::VAR_CVAR_NAMEPLATE_SHOW_FRIENDLY_GUARDIANS) = g_friendlyPlayerGuardians;
    EngineCVar(Offsets::VAR_CVAR_NAMEPLATE_SHOW_FRIENDLY_TOTEMS) = g_friendlyPlayerTotems;

    CVar::Register("nameplateShowEnemyMinions", "Whether enemy minion nameplates are shown.", "1", &OnEnemyMinions);
    CVar::Register("nameplateShowFriendlyPlayerMinions", "Whether friendly player minion nameplates are shown.", "1",
                   &OnFriendlyPlayerMinions);

    g_softFriend = CVar::Register("SoftTargetNameplateFriend", "Always show nameplates for soft friend target", "0");
    g_softInteract =
        CVar::Register("SoftTargetNameplateInteract", "Always show nameplates for soft interact target", "0");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace NamePlate::Filter

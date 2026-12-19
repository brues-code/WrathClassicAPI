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

// The macro conditionals 3.80.2 adds to 3.3.5's (its names at 0x143BB1AE0,
// its evaluators at 0x143BB1C40, the same order), for macros,
// SecureCmdOptionParse and every secure state driver:
//   [known:spell/...]  you know a spell, by ID or by name (FUN_141AB3280:
//                      any of the '/' alternatives; none given is false);
//   [resting]          you are resting (FUN_141AB2FC0: the player flag);
//   [canexitvehicle]   you can leave the vehicle you are in (FUN_141AB2D90:
//                      the seat's can-exit flag, or a taxi, which 3.3.5
//                      cannot leave early, so not here);
//   [petbattle]        you are in a pet battle (FUN_141AB3020): never, here.
//   [possessbar], [shapeshift], [overridebar], [extrabar]
//                      the action bar shows a temporary page: 3.80.2 keeps
//                      them as bits 0..3 of one word (DAT_1468CFC48), set
//                      with HasVehicleActionBar, HasTempShapeshiftActionBar
//                      and HasOverrideActionBar, the extra bar being an
//                      override set flagged 0x8. 3.3.5 keeps the first three
//                      on the same terms in CGActionBar's temporary-page
//                      flags (see Offsets.h); no 3.3.5 OverrideSpellData
//                      record carries 0x8, so [extrabar] is never true.
// Not ported: [talent:row/column] (talent rows, which Wrath's trees lack)
// and [pvpcombat].
//
// 3.3.5's parser and evaluator are table driven (see Offsets.h): the
// engine's 33 names and evaluators are copied into longer tables with these
// appended, and the two code sites that read the tables, and the two that
// hold their count, are pointed at them. The engine then parses "no", the
// ':' arguments and the '/' alternatives, and evaluates, as it does its own.

#include "Game.h"
#include "Offsets.h"
#include "patch/Patch.h"
#include "spell/Arg.h"
#include "spell/IsPlayerSpell.h"
#include "unit/Player.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace Macro::Conditions {

namespace {

struct Substring {
    const char *start;
    const char *end;
};

struct Args {
    uint32_t alloc;
    uint32_t count;
    const Substring *data;
};

using Evaluate_t = int(__cdecl *)(const uint64_t *unit, const Args *args);

// 3.80.2 reads a leading run of digits as a spell ID.
bool IsDigit(char c) { return c >= '0' && c <= '9'; }

bool KnowsSpell(const Substring &arg) {
    if (arg.start >= arg.end)
        return false;
    if (IsDigit(*arg.start)) {
        int spellID = 0;
        for (const char *c = arg.start; c < arg.end && IsDigit(*c); ++c)
            spellID = spellID * 10 + (*c - '0');
        return Spell::IsPlayerSpell::PlayerKnowsSpell(spellID);
    }
    char name[1024];
    const size_t length = (std::min)(static_cast<size_t>(arg.end - arg.start), sizeof(name) - 1);
    std::memcpy(name, arg.start, length);
    name[length] = '\0';
    return Spell::Arg::NameToSpellID(name) != 0;
}

int __cdecl EvaluateKnown(const uint64_t *, const Args *args) {
    for (uint32_t i = 0; i < args->count; ++i)
        if (KnowsSpell(args->data[i]))
            return 1;
    return 0;
}

int __cdecl EvaluateResting(const uint64_t *, const Args *) {
    const auto *player = static_cast<const uint8_t *>(Unit::LocalPlayer());
    if (player == nullptr)
        return 0;
    const auto *data = *reinterpret_cast<const uint8_t *const *>(player + Offsets::OFF_CGPLAYER_INFO);
    if (data == nullptr)
        return 0;
    const uint32_t flags = *reinterpret_cast<const uint32_t *>(data + Offsets::OFF_PLAYER_DATA_FLAGS);
    return (flags & Offsets::PLAYER_FLAG_RESTING) != 0;
}

int __cdecl EvaluateCanExitVehicle(const uint64_t *, const Args *) {
    void *input = *reinterpret_cast<void **>(static_cast<uintptr_t>(Offsets::VAR_INPUT_CONTROL));
    if (input == nullptr)
        return 0;
    using IsSeatFlagSet_t = int(__thiscall *)(void *input, uint32_t flag);
    return reinterpret_cast<IsSeatFlagSet_t>(Offsets::FUN_INPUT_IS_VEHICLE_SEAT_FLAG_SET)(
               input, Offsets::VEHICLE_SEAT_FLAG_CAN_EXIT) != 0;
}

int __cdecl EvaluatePetBattle(const uint64_t *, const Args *) { return 0; }

bool TempPageShown(uint32_t page) {
    return (*reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(Offsets::VAR_ACTIONBAR_TEMP_PAGES)) & page) != 0;
}

int __cdecl EvaluatePossessBar(const uint64_t *, const Args *) {
    return TempPageShown(Offsets::ACTIONBAR_TEMP_PAGE_PET);
}

int __cdecl EvaluateShapeshift(const uint64_t *, const Args *) {
    return TempPageShown(Offsets::ACTIONBAR_TEMP_PAGE_SHAPESHIFT);
}

int __cdecl EvaluateOverrideBar(const uint64_t *, const Args *) {
    return TempPageShown(Offsets::ACTIONBAR_TEMP_PAGE_OVERRIDE_SPELLS);
}

int __cdecl EvaluateExtraBar(const uint64_t *, const Args *) { return 0; }

struct Condition {
    const char *name;
    Evaluate_t evaluate;
};

constexpr Condition kAdded[] = {
    {"known", &EvaluateKnown},
    {"resting", &EvaluateResting},
    {"canexitvehicle", &EvaluateCanExitVehicle},
    {"petbattle", &EvaluatePetBattle},
    {"possessbar", &EvaluatePossessBar},
    {"overridebar", &EvaluateOverrideBar},
    {"extrabar", &EvaluateExtraBar},
    {"shapeshift", &EvaluateShapeshift},
};

constexpr size_t kEngineCount = Offsets::MACRO_CONDITION_COUNT;
constexpr size_t kCount = kEngineCount + sizeof(kAdded) / sizeof(kAdded[0]);
static_assert(kCount < 0x80, "the count is a signed imm8");

const char *g_names[kCount];
Evaluate_t g_evaluators[kCount];

void Register() {
    const auto *names = reinterpret_cast<const char *const *>(static_cast<uintptr_t>(Offsets::VAR_MACRO_CONDITION_NAMES));
    const auto *evaluators = reinterpret_cast<const Evaluate_t *>(static_cast<uintptr_t>(Offsets::VAR_MACRO_CONDITION_FUNCS));
    for (size_t i = 0; i < kEngineCount; ++i) {
        g_names[i] = names[i];
        g_evaluators[i] = evaluators[i];
    }
    for (size_t i = kEngineCount; i < kCount; ++i) {
        g_names[i] = kAdded[i - kEngineCount].name;
        g_evaluators[i] = kAdded[i - kEngineCount].evaluate;
    }

    Patch::RedirectOperand(Offsets::OPERAND_MACRO_CONDITION_NAMES, Offsets::VAR_MACRO_CONDITION_NAMES, g_names);
    Patch::RedirectOperand(Offsets::OPERAND_MACRO_CONDITION_FUNCS, Offsets::VAR_MACRO_CONDITION_FUNCS, g_evaluators);
    Patch::ReplaceByte(Offsets::SITE_MACRO_CONDITION_COUNT_LOOP, kEngineCount, kCount);
    Patch::ReplaceByte(Offsets::SITE_MACRO_CONDITION_COUNT_UNKNOWN, kEngineCount, kCount);
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Macro::Conditions

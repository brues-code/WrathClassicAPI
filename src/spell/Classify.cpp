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

// `C_Spell.IsSpellHarmful(spellIdentifier)` / `IsSpellHelpful(spellIdentifier)`
// — true when the spell is cast at enemies / at allies respectively.
// Classification is the engine's own intent classifier
// (FUN_SPELL_CLASSIFY_INTENT — the primitive behind the native spellbook-slot
// IsHarmfulSpell / IsHelpfulSpell), given a spellID front door via the shared
// identifier resolver, so any spell classifies — not just spellbook entries.
// The two aren't strict inverses: utility / geometry-targeted spells return
// false for both.
//
// `C_Spell.IsSelfBuff(spellID)` — 3.80's rule: true when the spell has at
// least one APPLY_AURA effect, and every APPLY_AURA effect has no radius and
// targets the caster (implicit target A or B is TARGET_UNIT_CASTER). Other
// effects don't count.
//
// All three return false for an identifier that doesn't resolve, and raise
// their usage error for an argument of the wrong type.

#include "Game.h"
#include "Offsets.h"
#include "spell/Arg.h"
#include "spell/Lookup.h"

#include <cstdint>

namespace Spell::Classify {

namespace {

// `int __cdecl(record)` — see FUN_SPELL_CLASSIFY_INTENT in Offsets.h.
using ClassifyIntent_t = int(__cdecl *)(const uint8_t *record);

constexpr int INTENT_HELPFUL = 1;
constexpr int INTENT_HARMFUL = 2;

// Classifier verdict for the spellIdentifier at Lua stack index 1; 0 for an
// unresolvable identifier (also the classifier's own "neither" verdict).
int Intent(void *L, const char *usage) {
    const int spellID = Spell::Arg::ResolveSpellID(L, 1, usage);
    if (spellID <= 0)
        return 0;
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), record))
        return 0;
    return reinterpret_cast<ClassifyIntent_t>(
        static_cast<uintptr_t>(Offsets::FUN_SPELL_CLASSIFY_INTENT))(record);
}

int __cdecl Script_IsSpellHarmful(void *L) {
    Game::Lua::PushBool(L, Intent(L, "Usage: local isHarmful = C_Spell.IsSpellHarmful(spellIdentifier)") ==
                               INTENT_HARMFUL);
    return 1;
}

int __cdecl Script_IsSpellHelpful(void *L) {
    Game::Lua::PushBool(L, Intent(L, "Usage: local isHelpful = C_Spell.IsSpellHelpful(spellIdentifier)") ==
                               INTENT_HELPFUL);
    return 1;
}

int EffectField(const uint8_t *record, int offset, int effect) {
    return *reinterpret_cast<const int *>(record + offset + effect * 4);
}

bool HasSelfEffectsOnly(const uint8_t *record) {
    bool sawAura = false;
    for (int i = 0; i < 3; ++i) {
        if (EffectField(record, Offsets::OFF_SPELL_EFFECT, i) != Offsets::SPELL_EFFECT_APPLY_AURA)
            continue;
        if (EffectField(record, Offsets::OFF_SPELL_EFFECT_RADIUS_INDEX, i) != 0)
            return false;
        if (EffectField(record, Offsets::OFF_SPELL_EFFECT_IMPLICIT_TARGET_A, i) != Offsets::SPELL_TARGET_UNIT_CASTER &&
            EffectField(record, Offsets::OFF_SPELL_EFFECT_IMPLICIT_TARGET_B, i) != Offsets::SPELL_TARGET_UNIT_CASTER)
            return false;
        sawAura = true;
    }
    return sawAura;
}

int __cdecl Script_IsSelfBuff(void *L) {
    if (!Game::Lua::IsNumber(L, 1))
        return Game::Lua::ArgError(L, 1, "Usage: local hasSelfEffectsOnly = C_Spell.IsSelfBuff(spellID)");
    const double spellID = Game::Lua::ToNumber(L, 1);
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    Game::Lua::PushBool(L, spellID > 0 &&
                               Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), record) &&
                               HasSelfEffectsOnly(record));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Spell", "IsSpellHarmful", &Script_IsSpellHarmful);
    Game::Lua::RegisterTableFunction("C_Spell", "IsSpellHelpful", &Script_IsSpellHelpful);
    Game::Lua::RegisterTableFunction("C_Spell", "IsSelfBuff", &Script_IsSelfBuff);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Spell::Classify

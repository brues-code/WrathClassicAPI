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

// Glyph IDs (GlyphProperties.dbc rows), as 3.80.2 has them (Classic\Source\Ui\
// GlyphInfo.cpp in WowClassicGM-China.exe):
//
//   - C_GlyphInfo.GetGlyphInfoByID(glyphID) (FUN_140C87CE0 → FUN_141736AD0):
//     name, glyphType, isKnown, icon, spellID, link — nothing for a glyphID
//     with no GlyphProperties row, or that no spell applies. `name` is the
//     applying spell's (3.80.2 looks it up among item spells; here the first
//     Spell.dbc spell with an APPLY_GLYPH effect for it, found by one scan),
//     glyphType the row's type + 1 (1 major, 2 minor, as GetGlyphSocketInfo),
//     spellID the row's spell and `icon` that spell's icon (a path here, not a
//     file ID). isKnown reads 3.80.2's learned-glyph list, which this client
//     does not have: false. `link` is the glyph link for the first GlyphSlot of
//     the glyph's type.
//   - C_GlyphInfo.GetGlyphLink(glyphIndex, glyphID) (FUN_140C87E80): the link
//     for glyphID in your socket glyphIndex (luaIndex and uint32 readers), ""
//     when the socket or glyph is unknown, nothing for an index past 9. This
//     client has 6 sockets, so 7 to 9 give "".
//   - GetPendingGlyphInfo() (FUN_1417358A0): the name of the glyph spell
//     waiting for a socket (the targeting spell with an APPLY_GLYPH effect, as
//     GlyphMatchesSocket finds it), nothing when there is none, nil with no
//     player.
//   - GetGlyphSocketInfo appends the socket's glyphID (nil when empty) after
//     its 4 values. 3.80.2 returns it 6th, after a glyphTooltipIndex inserted
//     3rd; this client's own glyph frame reads the 4-value order, so it keeps
//     it and only gains the ID.

#include "Game.h"
#include "Offsets.h"
#include "dbc/Store.h"
#include "lua/Arg.h"
#include "spell/Lookup.h"
#include "unit/Player.h"

#include <cstdint>
#include <unordered_map>

namespace Glyph::Info {

namespace {

namespace Arg = Game::Lua::Arg;

template <typename T> T Read(const void *base, uintptr_t offset) {
    return *reinterpret_cast<const T *>(reinterpret_cast<uintptr_t>(base) + offset);
}

const uint8_t *Properties(int glyphID) {
    return DBC::Record(Offsets::VAR_GLYPHPROPERTIES_DBC_MIN_INDEX, Offsets::VAR_GLYPHPROPERTIES_DBC_MAX_INDEX,
                       Offsets::VAR_GLYPHPROPERTIES_DBC_INDEX_TABLE, glyphID);
}

// The first GlyphSlot of a glyph type, 0 when none.
int FirstSlotOfType(int type) {
    const int minID = *reinterpret_cast<const int32_t *>(static_cast<uintptr_t>(Offsets::VAR_GLYPHSLOT_DBC_MIN_INDEX));
    const int maxID = *reinterpret_cast<const int32_t *>(static_cast<uintptr_t>(Offsets::VAR_GLYPHSLOT_DBC_MAX_INDEX));
    for (int id = minID; id <= maxID; ++id) {
        const uint8_t *slot = DBC::Record(Offsets::VAR_GLYPHSLOT_DBC_MIN_INDEX, Offsets::VAR_GLYPHSLOT_DBC_MAX_INDEX,
                                          Offsets::VAR_GLYPHSLOT_DBC_INDEX_TABLE, id);
        if (slot != nullptr && Read<int32_t>(slot, Offsets::OFF_GLYPHSLOT_TYPE) == type)
            return id;
    }
    return 0;
}

// glyphID → the first spell that applies it, from one Spell.dbc scan.
const std::unordered_map<int32_t, int32_t> &ApplyingSpells() {
    static std::unordered_map<int32_t, int32_t> spells;
    static bool scanned = false;
    if (!scanned) {
        scanned = true;
        const auto maxID = *reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(Offsets::VAR_MAX_SPELL_ID));
        uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
        for (uint32_t spellID = 1; spellID <= maxID; ++spellID) {
            if (!Spell::Lookup::CopyRecord(spellID, record))
                continue;
            for (int i = 0; i < 3; ++i) {
                if (Read<int32_t>(record, Offsets::OFF_SPELL_EFFECT + i * 4) == Offsets::SPELL_EFFECT_APPLY_GLYPH)
                    spells.emplace(Read<int32_t>(record, Offsets::OFF_SPELL_EFFECT_MISC_VALUE + i * 4),
                                   static_cast<int32_t>(spellID));
            }
        }
    }
    return spells;
}

const char *GlyphLink(int slotID, int glyphID) {
    using GetGlyphLink_t = const char *(__cdecl *)(int slotID, int glyphID);
    return reinterpret_cast<GetGlyphLink_t>(Offsets::FUN_TOOLTIP_GET_GLYPH_LINK)(slotID, glyphID);
}

// A spell's own icon path (SpellIcon.dbc), nullptr when it has none.
const char *SpellIcon(uint32_t spellID) {
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(spellID, record))
        return nullptr;
    return Spell::Lookup::IconPath(Read<uint32_t>(record, Offsets::OFF_SPELL_ICON_DBC_ID));
}

void PushStringOrNil(void *L, const char *text) {
    if (text != nullptr)
        Game::Lua::PushString(L, text);
    else
        Game::Lua::PushNil(L);
}

int __cdecl Script_GetGlyphInfoByID(void *L) {
    int32_t glyphID = 0;
    Arg::Int32(L, 1, "Usage: local name, glyphType, isKnown, icon, spellID, link = C_GlyphInfo.GetGlyphInfoByID(glyphID)",
               glyphID);
    const uint8_t *properties = Properties(glyphID);
    if (properties == nullptr)
        return 0;
    const auto &spells = ApplyingSpells();
    const auto applying = spells.find(glyphID);
    if (applying == spells.end())
        return 0;
    const int type = Read<int32_t>(properties, Offsets::OFF_GLYPHPROPERTIES_TYPE);
    const int32_t spellID = Read<int32_t>(properties, Offsets::OFF_GLYPHPROPERTIES_SPELL);
    const char *name = Spell::Lookup::NameForSpell(static_cast<uint32_t>(applying->second));
    Game::Lua::PushString(L, name != nullptr ? name : "");
    Game::Lua::PushNumber(L, static_cast<double>(type + 1));
    Game::Lua::PushBool(L, false);
    PushStringOrNil(L, SpellIcon(static_cast<uint32_t>(spellID)));
    Game::Lua::PushNumber(L, static_cast<double>(spellID));
    Game::Lua::PushString(L, GlyphLink(FirstSlotOfType(type), glyphID));
    return 6;
}

int __cdecl Script_GetGlyphLink(void *L) {
    constexpr const char *kUsage = "Usage: local link = C_GlyphInfo.GetGlyphLink(glyphIndex, glyphID)";
    uint32_t index = 0;
    uint32_t glyphID = 0;
    Arg::Index(L, 1, kUsage, index);
    Arg::UInt32(L, 2, kUsage, glyphID);
    const auto *player = static_cast<const uint8_t *>(Unit::LocalPlayer());
    if (index >= 9 || player == nullptr)
        return 0;
    int slotID = 0;
    if (index < Offsets::NUM_GLYPH_SOCKETS) {
        const auto *info = Read<const uint8_t *>(player, Offsets::OFF_CGPLAYER_INFO);
        slotID = Read<int32_t>(info, Offsets::OFF_PLAYER_INFO_GLYPH_SLOTS + index * 4);
    }
    Game::Lua::PushString(L, GlyphLink(slotID, static_cast<int>(glyphID)));
    return 1;
}

int __cdecl Script_GetPendingGlyphInfo(void *L) {
    if (Unit::LocalPlayer() == nullptr) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const void *cast = *reinterpret_cast<void *const *>(static_cast<uintptr_t>(Offsets::VAR_SPELL_TARGETING_CAST));
    if (cast == nullptr)
        return 0;
    const auto spellID = Read<uint32_t>(cast, Offsets::OFF_PENDING_CAST_SPELL_ID);
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    if (!Spell::Lookup::CopyRecord(spellID, record))
        return 0;
    for (int i = 0; i < 3; ++i) {
        if (Read<int32_t>(record, Offsets::OFF_SPELL_EFFECT + i * 4) == Offsets::SPELL_EFFECT_APPLY_GLYPH) {
            PushStringOrNil(L, Read<const char *>(record, Offsets::OFF_SPELL_NAME));
            return 1;
        }
    }
    return 0;
}

// GetGlyphSocketInfo: the engine's 4 values, then the socket's glyphID.
Game::Lua::CFunction g_socketInfo = nullptr;

int __cdecl Script_GetGlyphSocketInfo_h(void *L) {
    const int count = g_socketInfo(L);
    if (count != 4)
        return count;
    // The socket as the engine reads it: the number truncated, then 0-based.
    const int socket = static_cast<int>(Arg::ToInteger64(Game::Lua::ToNumber(L, 1))) - 1;
    using GroupIndex_t = int(__cdecl *)(void *L, int arg);
    using GetGroup_t = void *(__cdecl *)(int group, int, int);
    using GetGlyph_t = int(__thiscall *)(void *group, int socket);
    void *group = reinterpret_cast<GetGroup_t>(Offsets::FUN_TALENT_GET_GROUP)(
        reinterpret_cast<GroupIndex_t>(Offsets::FUN_TALENT_SCRIPT_GROUP_INDEX)(L, 2), 0, 0);
    const int glyphID =
        group != nullptr ? reinterpret_cast<GetGlyph_t>(Offsets::FUN_TALENT_GROUP_GET_GLYPH)(group, socket) : 0;
    if (Properties(glyphID) != nullptr)
        Game::Lua::PushNumber(L, static_cast<double>(glyphID));
    else
        Game::Lua::PushNil(L);
    return 5;
}

const Game::HookAutoRegister _socketInfoHook{Offsets::FUN_SCRIPT_GET_GLYPH_SOCKET_INFO,
                                             reinterpret_cast<void *>(&Script_GetGlyphSocketInfo_h),
                                             reinterpret_cast<void **>(&g_socketInfo)};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_GlyphInfo", "GetGlyphInfoByID", &Script_GetGlyphInfoByID);
    Game::Lua::RegisterTableFunction("C_GlyphInfo", "GetGlyphLink", &Script_GetGlyphLink);
    Game::Lua::RegisterGlobalFunction("GetPendingGlyphInfo", &Script_GetPendingGlyphInfo);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Glyph::Info

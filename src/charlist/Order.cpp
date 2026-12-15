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

// Character list order — `SaveCharacterOrder(translationTable)`, the glue
// global newer clients use to keep the character-select order (ported from
// ClassicAPI's src/charlist/Order.cpp).
//
// How the newer engines do it, which this mirrors:
//   - 4.3.4 (`Script_SaveCharacterOrder`) takes a table whose i-th entry is
//     the 1-based roster index of the character shown at position i,
//     requires one valid index per roster entry, and sends the order to the
//     server. It never reorders the roster it has: the NEXT character list
//     arrives sorted.
//   - Modern clients keep the order locally in
//     `WTF\Account\<account>\character-list-order.txt`, keyed by character
//     GUID, and register `lastCharacterGuid` beside `lastCharacterIndex`,
//     so the last character survives a reorder.
//
// The 3.3.5 server has no reorder message, so the "arrives sorted" half
// happens here: a pre-original hook on CCharacterSelection::
// UpdateCharacterList sorts the connection's CHARACTER_INFO array in place,
// before the engine copies it into the roster. Every index-keyed path
// (`GetCharacterInfo`, `SelectCharacter`, `DeleteCharacter`, EnterWorld)
// then sees the saved order. Characters with no saved slot (new ones) keep
// wire order after the saved ones, so a new character lands last.
//
// The last character: EnterWorld stores the roster INDEX in
// `lastCharacterIndex`, which goes stale when the order changes. So a hook on
// ClientServices::SetCharacterInfo (EnterWorld's next call) stores the GUID in
// `lastCharacterGuid`, and the UpdateCharacterList hook points
// `lastCharacterIndex` at that GUID's sorted position before the engine reads
// it. A GUID that is not in the list (deleted, other realm) leaves the index
// alone, which the engine clamps.
//
// The file follows Blizzard's layout, `Version:` header then one
// `<realm> <guid> <slot>` line per character. Blizzard's realm column is a
// numeric realm ID that 3.3.5's realm list does not carry, so ours is the
// realm NAME; it may contain spaces, so a line parses from the right.

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "os/File.h"
#include "settings/Paths.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <limits>
#include <numeric>
#include <string>
#include <unordered_map>
#include <vector>

namespace Charlist::Order {

namespace {

constexpr const char *kFileName = "character-list-order.txt";
constexpr const char *kVersionLine = "Version: 1";

struct Line {
    std::string realm;
    uint64_t guid;
    int slot; // 1-based position in the list
};

uint64_t ReadGuid(const uint8_t *record) {
    uint64_t guid;
    std::memcpy(&guid, record + Offsets::OFF_CHARACTER_INFO_GUID, sizeof guid);
    return guid;
}

// ---- File -------------------------------------------------------------------

// Every well-formed line of the file; a missing file reads as none.
std::vector<Line> ReadFile(const std::string &path) {
    std::vector<Line> lines;
    std::string contents;
    Os::File::Read(path, contents);
    std::istringstream file(contents);
    std::string text;
    while (std::getline(file, text)) {
        while (!text.empty() && (text.back() == '\r' || text.back() == ' '))
            text.pop_back();
        if (text.rfind("Version:", 0) == 0)
            continue;
        const auto slotAt = text.rfind(' ');
        if (slotAt == std::string::npos || slotAt == 0)
            continue;
        const auto guidAt = text.rfind(' ', slotAt - 1);
        if (guidAt == std::string::npos || guidAt == 0)
            continue;
        const std::string guidText = text.substr(guidAt + 1, slotAt - guidAt - 1);
        if (!Guid::IsGuidString(guidText.c_str()))
            continue;
        const Guid::Pair pair = Guid::Parse(guidText.c_str());
        const uint64_t guid = (static_cast<uint64_t>(pair.hi) << 32) | pair.lo;
        if (guid == 0)
            continue;
        char *end = nullptr;
        const long slot = std::strtol(text.c_str() + slotAt + 1, &end, 10);
        if (*end != '\0' || slot < 1)
            continue;
        lines.push_back(Line{text.substr(0, guidAt), guid, static_cast<int>(slot)});
    }
    return lines;
}

void WriteFile(const std::string &path, const std::vector<Line> &lines) {
    std::ostringstream file;
    file << kVersionLine << '\n';
    char guid[Guid::STRING_SIZE];
    for (const Line &l : lines)
        file << l.realm << ' ' << Guid::Format(Guid::Split(l.guid), guid, sizeof guid) << ' '
             << l.slot << '\n';
    Os::File::Write(path, file.str());
}

// ---- Last character ---------------------------------------------------------

constexpr const char *kLastGuidCVar = "lastCharacterGuid";
constexpr const char *kLastIndexCVar = "lastCharacterIndex";

using SetCharacterInfo_t = void(__cdecl *)(const uint8_t *info);
SetCharacterInfo_t g_origSetCharacterInfo = nullptr;

// EnterWorld has just stored the roster index in `lastCharacterIndex`; store
// the GUID beside it.
void __cdecl SetCharacterInfo_h(const uint8_t *info) {
    g_origSetCharacterInfo(info);
    CVar::Handle cvar = CVar::Find(kLastGuidCVar);
    if (cvar == nullptr)
        return;
    char text[Guid::STRING_SIZE];
    CVar::Set(cvar, Guid::Format(Guid::Split(ReadGuid(info)), text, sizeof text), true);
}

const Game::HookAutoRegister _setCharacterInfoHook{
    Offsets::FUN_CLIENT_SERVICES_SET_CHARACTER_INFO,
    reinterpret_cast<void *>(&SetCharacterInfo_h),
    reinterpret_cast<void **>(&g_origSetCharacterInfo)};

// ---- Applying the order -----------------------------------------------------

constexpr std::size_t kInfoSize = Offsets::CHARACTER_INFO_SIZE;

// Sorts the connection's character array by the realm's saved slots.
// Idempotent: the sort key is the GUID's slot, never the array's current order.
void SortCharacters(uint8_t *records, int count) {
    const std::string path = Settings::Paths::AccountFile(kFileName);
    const std::string realm = Settings::Paths::RealmName();
    if (path.empty() || realm.empty() || count < 2)
        return;

    std::unordered_map<uint64_t, int> slots;
    for (const Line &l : ReadFile(path))
        if (l.realm == realm)
            slots[l.guid] = l.slot;
    if (slots.empty())
        return;

    std::vector<int> keys(count);
    for (int i = 0; i < count; ++i) {
        const auto it = slots.find(ReadGuid(records + i * kInfoSize));
        keys[i] = it != slots.end() ? it->second : std::numeric_limits<int>::max();
    }
    std::vector<int> order(count);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return keys[a] < keys[b]; });
    if (std::is_sorted(order.begin(), order.end()))
        return;

    std::vector<uint8_t> sorted(count * kInfoSize);
    for (int p = 0; p < count; ++p)
        std::memcpy(sorted.data() + p * kInfoSize, records + order[p] * kInfoSize, kInfoSize);
    std::memcpy(records, sorted.data(), sorted.size());
}

// Points `lastCharacterIndex` at the `lastCharacterGuid` character's position
// in the (sorted) array, which is the position the roster copies it to.
void RestoreLastCharacter(const uint8_t *records, int count) {
    CVar::Handle guidVar = CVar::Find(kLastGuidCVar);
    CVar::Handle indexVar = CVar::Find(kLastIndexCVar);
    if (guidVar == nullptr || indexVar == nullptr || !Guid::IsGuidString(CVar::Value(guidVar)))
        return;
    const Guid::Pair pair = Guid::Parse(CVar::Value(guidVar));
    const uint64_t last = (static_cast<uint64_t>(pair.hi) << 32) | pair.lo;
    if (last == 0)
        return;
    for (int i = 0; i < count; ++i) {
        if (ReadGuid(records + i * kInfoSize) == last) {
            if (CVar::Int(indexVar) != i) {
                char text[16];
                std::snprintf(text, sizeof text, "%d", i);
                CVar::Set(indexVar, text, true);
            }
            return;
        }
    }
}

using UpdateCharacterList_t = void(__cdecl *)();
UpdateCharacterList_t g_origUpdateCharacterList = nullptr;

void __cdecl UpdateCharacterList_h() {
    using Connection_t = uint8_t *(__cdecl *)();
    uint8_t *conn = reinterpret_cast<Connection_t>(
        static_cast<uintptr_t>(Offsets::FUN_CLIENT_SERVICES_CONNECTION))();
    if (conn != nullptr) {
        const int count =
            *reinterpret_cast<const int *>(conn + Offsets::OFF_CLIENT_CONNECTION_CHAR_COUNT);
        auto *records = *reinterpret_cast<uint8_t **>(conn + Offsets::OFF_CLIENT_CONNECTION_CHARS);
        if (records != nullptr && count > 0) {
            SortCharacters(records, count);
            RestoreLastCharacter(records, count);
        }
    }
    g_origUpdateCharacterList();
}

const Game::HookAutoRegister _updateCharacterListHook{
    Offsets::FUN_CHARACTER_SELECTION_UPDATE_LIST,
    reinterpret_cast<void *>(&UpdateCharacterList_h),
    reinterpret_cast<void **>(&g_origUpdateCharacterList)};

// ---- Saving the order -------------------------------------------------------

int RosterCount() {
    return *reinterpret_cast<const int *>(static_cast<uintptr_t>(Offsets::VAR_CHAR_SELECT_LIST_COUNT));
}

const uint8_t *RosterRecord(int index) {
    const auto *data = *reinterpret_cast<const uint8_t *const *>(
        static_cast<uintptr_t>(Offsets::VAR_CHAR_SELECT_LIST_DATA));
    return data + index * Offsets::CHAR_SELECT_DISPLAY_SIZE;
}

// Saves `order` — one 0-based roster index per roster entry, in display
// order — as this realm's lines.
void Save(const std::vector<int> &order) {
    const std::string path = Settings::Paths::AccountFile(kFileName);
    const std::string realm = Settings::Paths::RealmName();
    if (path.empty() || realm.empty())
        return;

    std::vector<Line> lines = ReadFile(path);
    lines.erase(std::remove_if(lines.begin(), lines.end(),
                               [&](const Line &l) { return l.realm == realm; }),
                lines.end());
    for (int p = 0; p < static_cast<int>(order.size()); ++p)
        lines.push_back(Line{realm, ReadGuid(RosterRecord(order[p])), p + 1});
    WriteFile(path, lines);
}

// ---- Lua surface ------------------------------------------------------------

// `SaveCharacterOrder(translationTable)`: entry i is the 1-based roster index
// of the character shown at position i. Like 4.3.4, it saves nothing unless
// every roster entry has a valid index. An empty roster is not saved either:
// it is the transient state between leaving the world and the next character
// list, and saving it would erase the realm's order.
int __cdecl Script_SaveCharacterOrder(void *L) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE) {
        Game::Lua::Error(L, "Usage: SaveCharacterOrder(table)");
        return 0;
    }
    const int count = RosterCount();
    if (count <= 0)
        return 0;
    std::vector<int> order;
    order.reserve(count);
    for (int i = 1; i <= count; ++i) {
        Game::Lua::RawGetI(L, 1, i);
        const bool isNumber = Game::Lua::IsNumber(L, -1) != 0;
        const int index = isNumber ? static_cast<int>(Game::Lua::ToNumber(L, -1)) - 1 : -1;
        Game::Lua::SetTop(L, -2);
        if (index < 0 || index >= count)
            break;
        order.push_back(index);
    }
    if (static_cast<int>(order.size()) == count)
        Save(order);
    return 0;
}

void RegisterGlue() {
    // Registered on the glue pass: its writer (EnterWorld) and its reader
    // (the list load) both run on the glue screens. A Config.wtf line has
    // already created it by then on every launch but the first.
    CVar::Register(kLastGuidCVar, "Last character selected's guid", "");
    Game::Lua::RegisterGlobalFunction("SaveCharacterOrder", &Script_SaveCharacterOrder);
}

const Game::GlueModuleAutoRegister _autoreg{&RegisterGlue};

} // namespace

} // namespace Charlist::Order

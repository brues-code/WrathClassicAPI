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

// UNIT_AURA_DELTA(unitTarget, updateInfo): 3.80's UNIT_AURA payload under its
// own name, so the engine's UNIT_AURA stays exactly as it is. After
// ClassicAPI's aura/Delta, with 3.80's `updateInfo`:
//   isFullUpdate            true when every aura must be read again; the lists
//                           are then nil
//   addedAuras              AuraData of each aura added (nil for none)
//   updatedAuraInstanceIDs  the auras changed in place (nil for none)
//   removedAuraInstanceIDs  the auras removed (nil for none)
//
// Once per frame, after the OnUpdate scripts, each unit whose auras changed
// fires once for each token naming it (the tokens the engine names a unit by
// when it fires UNIT_AURA), all with the same `updateInfo` table. A unit no
// token names fires nothing. The change sets are Aura::Instance's; with
// nothing registered for the event none are kept.

#include "Data.h"
#include "Game.h"
#include "Guid.h"
#include "Instance.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "tick/FrameTick.h"
#include "unit/Resolve.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace Aura::Delta {

namespace {

const Event::Custom::AutoReserve _event{"UNIT_AURA_DELTA"};

int EventID() { return Event::Custom::Lookup("UNIT_AURA_DELTA"); }

// The engine's token list is a shared buffer any engine call may refill.
constexpr int kMaxTokens = 16;
constexpr int kTokenSize = 32;

struct Tokens {
    char text[kMaxTokens][kTokenSize];
    int count = 0;
};

Tokens CopyTokens(uint64_t guid) {
    Tokens out;
    const Guid::Pair pair = Guid::Split(guid);
    const uint32_t raw[2] = {pair.lo, pair.hi};
    int count = 0;
    const char *const *tokens = Unit::GuidToTokens(raw, &count);
    if (tokens == nullptr)
        return out;
    for (int i = 0; i < count && out.count < kMaxTokens; ++i)
        strncpy_s(out.text[out.count++], tokens[i], _TRUNCATE);
    return out;
}

// Sets `key` on the table at the top to a list of `ids`; none leaves it nil.
void SetIDs(void *L, const char *key, const std::vector<uint32_t> &ids) {
    if (ids.empty())
        return;
    Game::Lua::CreateTable(L, static_cast<int>(ids.size()), 0);
    for (size_t i = 0; i < ids.size(); ++i) {
        Game::Lua::PushNumber(L, static_cast<double>(i + 1));
        Game::Lua::PushNumber(L, static_cast<double>(ids[i]));
        Game::Lua::RawSet(L, -3);
    }
    Game::Lua::SetField(L, -2, key);
}

// Pushes `updateInfo`.
void PushInfo(void *L, const Instance::Delta &d) {
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldBool(L, "isFullUpdate", d.fullUpdate);
    if (d.fullUpdate)
        return;
    if (!d.added.empty()) {
        const auto *unit = static_cast<const uint8_t *>(Guid::ResolveObject(Guid::Split(d.guid), Offsets::OBJ_FLAGS_UNIT));
        Game::Lua::CreateTable(L, static_cast<int>(d.added.size()), 0);
        int n = 0;
        for (uint32_t id : d.added) {
            const int slot = Instance::SlotForID(unit, id);
            if (slot < 0)
                continue;
            Game::Lua::PushNumber(L, static_cast<double>(++n));
            Data::Push(L, unit, slot);
            Game::Lua::RawSet(L, -3);
        }
        Game::Lua::SetField(L, -2, "addedAuras");
    }
    SetIDs(L, "updatedAuraInstanceIDs", d.updated);
    SetIDs(L, "removedAuraInstanceIDs", d.removed);
}

void Fire(const Instance::Delta &d) {
    const Tokens tokens = CopyTokens(d.guid);
    void *L = Game::Lua::State();
    if (tokens.count == 0 || L == nullptr)
        return;
    const int event = EventID();
    const int top = Game::Lua::GetTop(L);
    PushInfo(L, d);
    for (int i = 0; i < tokens.count; ++i) {
        Game::Lua::PushString(L, tokens.text[i]);
        Game::Lua::PushValue(L, top + 1);
        Event::Custom::FireStack(event, L, 2);
    }
    Game::Lua::SetTop(L, top);
}

void OnFrame() {
    const bool listening = Event::Custom::HasListeners(EventID());
    Instance::SetRecording(listening);
    if (listening)
        Instance::Drain(&Fire);
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

} // namespace

} // namespace Aura::Delta

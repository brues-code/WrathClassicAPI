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

// Aura instance IDs. Contract in `Instance.h`.
//
// Units are kept by GUID, with the object they were read from: an object
// rebuilt for the GUID starts the unit over. A unit whose object is gone (out
// of range, logged out) is dropped once a second.

#include "Instance.h"

#include "Data.h"
#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "tick/FrameTick.h"

#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <utility>

namespace Aura::Instance {

namespace {

struct Slot {
    uint32_t id = 0; // 0: no live aura
    uint8_t entry[Offsets::AURA_ENTRY_STRIDE] = {};
};

struct Record {
    const uint8_t *object = nullptr;
    std::vector<Slot> slots;
    Delta delta;
    bool Pending() const {
        return delta.fullUpdate || !delta.added.empty() || !delta.updated.empty() || !delta.removed.empty();
    }
};

std::unordered_map<uint64_t, Record> g_units;
uint32_t g_lastID = 0;
bool g_recording = false;

uint32_t SpellID(const uint8_t *entry) { return *reinterpret_cast<const uint32_t *>(entry + Offsets::OFF_AURA_SPELL_ID); }

// The object's own GUID (CGObject::m_obj), not the unit fields' first GUID.
uint64_t GuidOf(const uint8_t *unit) {
    const uint8_t *data = *reinterpret_cast<const uint8_t *const *>(unit + Offsets::OFF_OBJECT_DATA);
    return data != nullptr ? *reinterpret_cast<const uint64_t *>(data + Offsets::OFF_OBJECT_DATA_GUID) : 0;
}

bool Erase(std::vector<uint32_t> &list, uint32_t id) {
    const auto it = std::find(list.begin(), list.end(), id);
    if (it == list.end())
        return false;
    list.erase(it);
    return true;
}

bool Recording(const Record &r) { return g_recording && !r.delta.fullUpdate; }

void NoteAdded(Record &r, uint32_t id) {
    if (Recording(r))
        r.delta.added.push_back(id);
}

void NoteUpdated(Record &r, uint32_t id) {
    if (!Recording(r))
        return;
    const auto &added = r.delta.added;
    const auto &updated = r.delta.updated;
    if (std::find(added.begin(), added.end(), id) == added.end() &&
        std::find(updated.begin(), updated.end(), id) == updated.end())
        r.delta.updated.push_back(id);
}

// An aura added and removed between two drains was never seen: neither.
void NoteRemoved(Record &r, uint32_t id) {
    if (!Recording(r) || Erase(r.delta.added, id))
        return;
    Erase(r.delta.updated, id);
    r.delta.removed.push_back(id);
}

// Compares every slot of `unit` with what `r` recorded for it.
void Reconcile(Record &r, const uint8_t *unit) {
    const int count = Data::SlotCount(unit);
    if (static_cast<int>(r.slots.size()) < count)
        r.slots.resize(static_cast<size_t>(count));
    for (int i = 0; i < static_cast<int>(r.slots.size()); ++i) {
        Slot &s = r.slots[static_cast<size_t>(i)];
        const uint8_t *entry = Data::IsSlotPopulated(unit, i) ? Data::EntryAt(unit, i) : nullptr;
        if (s.id != 0 && (entry == nullptr || SpellID(entry) != SpellID(s.entry))) {
            NoteRemoved(r, s.id);
            s.id = 0;
        }
        if (entry == nullptr)
            continue;
        if (s.id == 0) {
            s.id = ++g_lastID;
            std::memcpy(s.entry, entry, sizeof s.entry);
            NoteAdded(r, s.id);
        } else if (std::memcmp(s.entry, entry, sizeof s.entry) != 0) {
            std::memcpy(s.entry, entry, sizeof s.entry);
            NoteUpdated(r, s.id);
        }
    }
    while (!r.slots.empty() && r.slots.back().id == 0)
        r.slots.pop_back();
}

// The unit's record, compared with its slots: started over for a unit first
// seen or an object rebuilt. The getters run it too, since the engine's own
// UNIT_AURA fires inside OnAuraUpdate, before the hook's comparison.
Record *Track(const uint8_t *unit) {
    const uint64_t guid = GuidOf(unit);
    if (guid == 0)
        return nullptr;
    auto [it, inserted] = g_units.try_emplace(guid);
    Record &r = it->second;
    if (inserted || r.object != unit) {
        r = Record{};
        r.object = unit;
        r.delta.guid = guid;
        r.delta.fullUpdate = g_recording;
    }
    Reconcile(r, unit);
    return &r;
}

using OnAuraUpdate_t = void(__fastcall *)(uint8_t *unit, void *edx, void *msg, int updateAll);
OnAuraUpdate_t g_orig = nullptr;

void __fastcall OnAuraUpdate_h(uint8_t *unit, void *edx, void *msg, int updateAll) {
    g_orig(unit, edx, msg, updateAll);
    Track(unit);
}

const Game::HookAutoRegister _hook{Offsets::FUN_CGUNIT_ON_AURA_UPDATE, reinterpret_cast<void *>(&OnAuraUpdate_h),
                                   reinterpret_cast<void **>(&g_orig)};

// Drops the units whose object is gone, once a second.
void Sweep() {
    static int frames = 0;
    if (++frames < 60)
        return;
    frames = 0;
    for (auto it = g_units.begin(); it != g_units.end();) {
        const void *object = Guid::ResolveObject(Guid::Split(it->first), Offsets::OBJ_FLAGS_UNIT);
        if (object != it->second.object)
            it = g_units.erase(it);
        else
            ++it;
    }
}

const Tick::FrameTick::AutoSubscribe _sweep{&Sweep};

} // namespace

uint32_t IDForSlot(const uint8_t *unit, int slot) {
    const Record *r = unit != nullptr ? Track(unit) : nullptr;
    if (r == nullptr || slot < 0 || slot >= static_cast<int>(r->slots.size()))
        return 0;
    return r->slots[static_cast<size_t>(slot)].id;
}

int SlotForID(const uint8_t *unit, uint32_t id) {
    const Record *r = unit != nullptr && id != 0 ? Track(unit) : nullptr;
    if (r == nullptr)
        return -1;
    for (size_t i = 0; i < r->slots.size(); ++i)
        if (r->slots[i].id == id)
            return static_cast<int>(i);
    return -1;
}

void SetRecording(bool on) {
    if (on == g_recording)
        return;
    g_recording = on;
    if (on)
        return;
    for (auto &[guid, r] : g_units)
        r.delta = Delta{guid};
}

void Drain(void (*fn)(const Delta &delta)) {
    std::vector<Delta> out;
    for (auto &[guid, r] : g_units) {
        if (!r.Pending())
            continue;
        out.push_back(std::move(r.delta));
        r.delta = Delta{guid};
    }
    for (const Delta &d : out)
        fn(d);
}

} // namespace Aura::Instance

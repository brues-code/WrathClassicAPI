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

// NAME_PLATE_CREATED(namePlateFrame), NAME_PLATE_UNIT_ADDED(unitToken) and
// NAME_PLATE_UNIT_REMOVED(unitToken), and the `nameplateN` tokens, as 3.80.2
// has them.
//
// Tokens follow 3.80.2's slot table (DAT_1468d3030, 150 entries): acquiring a
// plate for a unit (FUN_1419b51b0) takes the lowest empty slot, stores it on
// the frame (+0x280) and announces "nameplate<slot + 1>"; releasing it
// (FUN_1419b59c0) announces the removal while the slot still names the unit,
// then empties the slot. So a unit keeps its number while it has its plate,
// other plates are never renumbered, and a freed number goes to the next unit
// that gets a plate, on whichever frame.
//
// Each frame, after the OnUpdate handlers, the engine's shown-plate list is
// compared with the slots:
//   - A slot whose (frame, unit) pair is no longer shown, or which the engine
//     released this frame (DestroyNamePlate, hooked to record it, so a plate
//     released and shown again within one frame still counts as gone), fires
//     NAME_PLATE_UNIT_REMOVED, then is emptied.
//   - A frame never shown before fires NAME_PLATE_CREATED with the frame.
//     3.80.2 fires it when it creates a frame, not when it reuses one; the
//     engine here never frees a plate frame either, so each fires once.
//   - A shown pair no slot holds takes the lowest empty slot and fires
//     NAME_PLATE_UNIT_ADDED.
// Removals go first, so a unit moved to another frame is removed under its
// old token before it is added under its new one. Out of the world nothing is
// shown, so leaving it removes every plate.
//
// While a token names a unit, the unit fires unit events for it too
// (Unit::TokenEvents).
//
// Other client mods (awesome_wotlk and the clients built on it) register
// these events too and fire them with nameplateN numbers of their own, which
// the tokens here do not share; only ours reach frames. They also fire
// NAME_PLATE_OWNER_CHANGED (not in 3.80.2) with their numbers, so it reaches
// none.

#include "nameplate/Plates.h"

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "tick/FrameTick.h"
#include "ui/FrameObject.h"
#include "unit/TokenEvents.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace NamePlate {

namespace {

constexpr const char kCreated[] = "NAME_PLATE_CREATED";
constexpr const char kAdded[] = "NAME_PLATE_UNIT_ADDED";
constexpr const char kRemoved[] = "NAME_PLATE_UNIT_REMOVED";
const Event::Custom::AutoReserve _created{kCreated};
const Event::Custom::AutoReserve _added{kAdded};
const Event::Custom::AutoReserve _removed{kRemoved};
const Event::Custom::AutoSilence _createdOnly{kCreated};
const Event::Custom::AutoSilence _addedOnly{kAdded};
const Event::Custom::AutoSilence _removedOnly{kRemoved};
const Event::Custom::AutoSilence _ownerChanged{"NAME_PLATE_OWNER_CHANGED"};

struct Binding {
    const void *plate;
    uint64_t guid;
};

// Token N is g_slots[N - 1]; an empty slot has guid 0. Trailing empty slots
// are trimmed.
std::vector<Binding> g_slots;

// The frames NAME_PLATE_CREATED has announced.
std::vector<const void *> g_created;

// This frame's shown pairs, and the pairs DestroyNamePlate let go of since
// the last compare. Kept between frames for their capacity.
std::vector<Binding> g_shown;
std::vector<Binding> g_released;
std::vector<Binding> g_releasedNow;

bool Contains(const std::vector<Binding> &list, const Binding &b) {
    for (const Binding &x : list)
        if (x.plate == b.plate && x.guid == b.guid)
            return true;
    return false;
}

using DestroyNamePlate_t = void(__fastcall *)(void *unit, void *edx);
DestroyNamePlate_t g_destroyOriginal = nullptr;

void __fastcall DestroyNamePlate_h(void *unit, void *edx) {
    const auto *plate = *reinterpret_cast<const uint8_t *const *>(static_cast<uint8_t *>(unit) +
                                                                  Offsets::OFF_UNIT_NAMEPLATE);
    if (plate != nullptr)
        g_released.push_back({plate, *reinterpret_cast<const uint64_t *>(plate + Offsets::OFF_NAMEPLATE_GUID)});
    g_destroyOriginal(unit, edx);
}

const Game::HookAutoRegister _destroyHook{Offsets::FUN_UNIT_DESTROY_NAMEPLATE,
                                          reinterpret_cast<void *>(&DestroyNamePlate_h),
                                          reinterpret_cast<void **>(&g_destroyOriginal)};

void FireToken(int eventID, size_t slot) {
    char token[24];
    std::snprintf(token, sizeof(token), "nameplate%u", static_cast<unsigned>(slot + 1));
    Event::Custom::Fire(eventID, "%s", token);
}

void FireCreated(int eventID, const void *plate) {
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    UI::FrameObject::Push(L, const_cast<void *>(plate));
    Event::Custom::FireStack(eventID, L, 1);
}

size_t TakeLowestEmptySlot(const Binding &binding) {
    for (size_t i = 0; i < g_slots.size(); ++i) {
        if (g_slots[i].guid == 0) {
            g_slots[i] = binding;
            return i;
        }
    }
    g_slots.push_back(binding);
    return g_slots.size() - 1;
}

void OnFrame() {
    const int created = Event::Custom::Lookup(kCreated);
    const int added = Event::Custom::Lookup(kAdded);
    const int removed = Event::Custom::Lookup(kRemoved);
    if (created < 0 || added < 0 || removed < 0)
        return;

    g_shown.clear();
    ForEachShown([](const uint8_t *plate, uint64_t guid) { g_shown.push_back({plate, guid}); });
    // Releases made by the event handlers below count at the next compare.
    g_releasedNow.swap(g_released);
    g_released.clear();

    for (size_t i = 0; i < g_slots.size(); ++i) {
        const Binding slot = g_slots[i];
        if (slot.guid == 0 || (Contains(g_shown, slot) && !Contains(g_releasedNow, slot)))
            continue;
        FireToken(removed, i);
        g_slots[i] = {nullptr, 0};
        Unit::TokenEvents::Refresh(slot.guid);
    }
    while (!g_slots.empty() && g_slots.back().guid == 0)
        g_slots.pop_back();

    for (const Binding &shown : g_shown) {
        if (std::find(g_created.begin(), g_created.end(), shown.plate) == g_created.end()) {
            g_created.push_back(shown.plate);
            FireCreated(created, shown.plate);
        }
        if (Contains(g_slots, shown))
            continue;
        const size_t slot = TakeLowestEmptySlot(shown);
        Unit::TokenEvents::Refresh(shown.guid);
        FireToken(added, slot);
    }
    g_releasedNow.clear();
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

// The Lua state the events went to is going away. The frames stay, but the
// new state has never been told about them: forget them all, so the first
// frame after the reload creates and adds every shown plate again.
void PrepareForReload() {
    std::vector<Binding> slots;
    slots.swap(g_slots);
    g_created.clear();
    g_released.clear();
    for (const Binding &slot : slots)
        Unit::TokenEvents::Refresh(slot.guid);
}

const Game::ReloadAutoRegister _reload{&PrepareForReload};

} // namespace

uint64_t TokenGuid(int index) {
    return index >= 1 && static_cast<size_t>(index) <= g_slots.size() ? g_slots[index - 1].guid : 0;
}

int TokenIndex(uint64_t guid) {
    if (guid == 0)
        return 0;
    for (size_t i = 0; i < g_slots.size(); ++i)
        if (g_slots[i].guid == guid)
            return static_cast<int>(i + 1);
    return 0;
}

void *TokenPlate(int index) {
    return TokenGuid(index) != 0 ? const_cast<void *>(g_slots[index - 1].plate) : nullptr;
}

int TokenCount() { return static_cast<int>(g_slots.size()); }

} // namespace NamePlate

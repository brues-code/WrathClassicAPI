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

#include "Custom.h"

#include "Game.h"
#include "Offsets.h"
#include "lua/Taint.h"
#include "storm/List.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace Event::Custom {

namespace {

// Reservations registered by `AutoReserve` at static-init time, before
// any engine code runs. `RegisterReservedEvents` (called from the
// GameUI post-hook) walks this list to build the extended name array.
constexpr int MAX_RESERVED = 128;
struct ReservedName {
    const char *name;
    int slot;  // -1 until RegisterReservedEvents has run
};
ReservedName g_reserved[MAX_RESERVED];
int g_reservedCount = 0;

// Names registered by `AutoSilence`, and the table entries they hold besides
// our reservations (rebuilt by RegisterReservedEvents, cleared at reload).
constexpr int MAX_SILENCED = 16;
const char *g_silenced[MAX_SILENCED];
int g_silencedCount = 0;
std::vector<int> g_dropped;

using FillEvents_t = void(__cdecl *)(const char **list, int count);

// Read the current name from event-list entry `i`. Entry layout (from
// `FrameScript_FillEvents` source): hash at +0x00, name pointer at
// +0x14. Returns nullptr for empty slots.
//
// VAR_EVENT_LIST_PTR is the *address of a global variable* that *holds*
// the Event** base pointer. Two dereferences needed: read the
// variable's value to get the array base, then index into the array.
const char *ReadName(int i) {
    auto **arrayBase = *reinterpret_cast<uint8_t ***>(Offsets::VAR_EVENT_LIST_PTR);
    if (arrayBase == nullptr)
        return nullptr;
    auto *entry = arrayBase[i];
    if (entry == nullptr)
        return nullptr;
    return *reinterpret_cast<const char *const *>(
        entry + Offsets::OFF_EVENT_ENTRY_NAME_IN_ENTRY);
}

int CurrentCount() {
    return *reinterpret_cast<int *>(Offsets::VAR_EVENT_LIST_COUNT);
}

int ReservedSlot(const char *name) {
    for (int i = 0; i < g_reservedCount; ++i)
        if (std::strcmp(g_reserved[i].name, name) == 0)
            return g_reserved[i].slot;
    return -1;
}

bool IsSilenced(const char *name) {
    for (int i = 0; i < g_silencedCount; ++i)
        if (std::strcmp(g_silenced[i], name) == 0)
            return true;
    return false;
}

// Every entry a silenced name holds that is not our reservation for it.
void CollectDropped() {
    g_dropped.clear();
    const int count = CurrentCount();
    for (int i = 0; i < count; ++i) {
        const char *name = ReadName(i);
        if (name != nullptr && IsSilenced(name) && ReservedSlot(name) != i)
            g_dropped.push_back(i);
    }
}

// FrameScript_SignalEvent is where every dispatch ends: vFireEvent, the unit
// events, and other client mods calling it directly. The caller pops the
// values, so a dropped event only skips the listeners.
using SignalEvent_t = void(__cdecl *)(uint32_t index, void *L, int argCount);
SignalEvent_t g_signalOriginal = nullptr;

void __cdecl SignalEvent_h(uint32_t index, void *L, int argCount) {
    for (const int dropped : g_dropped)
        if (static_cast<uint32_t>(dropped) == index)
            return;
    g_signalOriginal(index, L, argCount);
}

const Game::HookAutoRegister _signalHook{Offsets::FUN_FRAMESCRIPT_SIGNAL_EVENT,
                                         reinterpret_cast<void *>(&SignalEvent_h),
                                         reinterpret_cast<void **>(&g_signalOriginal)};

} // namespace

AutoSilence::AutoSilence(const char *name) {
    if (name == nullptr || g_silencedCount >= MAX_SILENCED || IsSilenced(name))
        return;
    g_silenced[g_silencedCount++] = name;
}

AutoReserve::AutoReserve(const char *name) {
    if (name == nullptr || g_reservedCount >= MAX_RESERVED)
        return;
    for (int i = 0; i < g_reservedCount; ++i) {
        if (std::strcmp(g_reserved[i].name, name) == 0)
            return;
    }
    g_reserved[g_reservedCount].name = name;
    g_reserved[g_reservedCount].slot = -1;
    ++g_reservedCount;
}

int Lookup(const char *name) {
    if (name == nullptr)
        return -1;
    for (int i = 0; i < g_reservedCount; ++i) {
        if (std::strcmp(g_reserved[i].name, name) == 0)
            return g_reserved[i].slot;
    }
    const int count = CurrentCount();
    for (int i = 0; i < count; ++i) {
        const char *current = ReadName(i);
        if (current != nullptr && std::strcmp(current, name) == 0)
            return i;
    }
    return -1;
}

void Fire(int eventID, const char *format, ...) {
    if (eventID < 0)
        return;
    using vFireEvent_t = void(__cdecl *)(int, const char *, va_list);
    auto fn = reinterpret_cast<vFireEvent_t>(Offsets::FUN_VFIRE_EVENT);
    va_list ap;
    va_start(ap, format);
    fn(eventID, format, ap);
    va_end(ap);
}

namespace {

// The FrameScript_EventObject for `eventID`, or null.
uint8_t *EventObject(int eventID) {
    if (eventID < 0 || eventID >= CurrentCount())
        return nullptr;
    auto **arrayBase = *reinterpret_cast<uint8_t ***>(Offsets::VAR_EVENT_LIST_PTR);
    return arrayBase != nullptr ? arrayBase[eventID] : nullptr;
}

} // namespace

bool HasListeners(int eventID) {
    const uint8_t *event = EventObject(eventID);
    if (event == nullptr)
        return false;
    const uintptr_t head = *reinterpret_cast<const uintptr_t *>(event + Offsets::OFF_EVENT_LISTENERS_HEAD);
    return Storm::IsNode(head);
}

void FireStack(int eventID, void *L, int nargs) {
    if (!HasListeners(eventID)) {
        Game::Lua::SetTop(L, -nargs - 1);
        return;
    }
    const uint8_t *event = EventObject(eventID);
    // vFireEvent's taint steps around the dispatch.
    const char *const savedTaint = Game::Lua::Taint::Enter(true);
    Game::Lua::PushString(L, *reinterpret_cast<const char *const *>(event + Offsets::OFF_EVENT_ENTRY_NAME_IN_ENTRY));
    Game::Lua::Insert(L, -nargs - 1);
    using SignalEvent_t = void(__cdecl *)(uint32_t index, void *L, int argCount);
    reinterpret_cast<SignalEvent_t>(Offsets::FUN_FRAMESCRIPT_SIGNAL_EVENT)(static_cast<uint32_t>(eventID), L,
                                                                         nargs + 1);
    Game::Lua::SetTop(L, -nargs - 2);
    Game::Lua::Taint::Leave(savedTaint);
}

void RegisterReservedEvents() {
    const int existing = CurrentCount();
    if (existing <= 0)
        return;  // engine hasn't populated yet — wrong call timing

    // Build a combined name array: every currently-registered name
    // followed by our reservations. The engine's `FillEvents` is
    // idempotent for already-registered names (it finds them in the
    // hash table and reuses the existing Event* entry), so passing
    // the existing names back is non-destructive and preserves IDs.
    const char *combined[1024];
    const int maxCombined = static_cast<int>(sizeof(combined) / sizeof(combined[0]));
    if (existing + g_reservedCount > maxCombined)
        return;  // belt-and-suspenders bounds check

    for (int i = 0; i < existing; ++i)
        combined[i] = ReadName(i);
    for (int i = 0; i < g_reservedCount; ++i)
        combined[existing + i] = g_reserved[i].name;

    auto fillEvents = reinterpret_cast<FillEvents_t>(
        Offsets::FUN_FRAMESCRIPT_FILL_EVENTS);
    fillEvents(combined, existing + g_reservedCount);

    // Each reservation now lives at its position in the extended
    // list. Cache the integer ID for fast `Fire()` lookups.
    for (int i = 0; i < g_reservedCount; ++i)
        g_reserved[i].slot = existing + i;

    // Other mods' entries are in place now: theirs from the engine's own fill,
    // and any a FillEvents hook appended to this one.
    CollectDropped();
}

namespace {

void RegisterLuaFunctions() {
    // No Lua functions to register here — the module's job is to
    // append reservations to the engine's event table. This runs
    // from `Game::RunModuleRegistrations` in the GameUI post-hook,
    // which is the correct timing (after `FrameScript_FillEvents`).
    RegisterReservedEvents();
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

// `/reload` and `/logout` tear down the in-game table; leaving the world
// builds the 41-event glue table in its place, so every slot past it is gone
// until the next in-game load appends the reservations again. Until then
// Lookup gives -1 and Fire does nothing.
void PrepareForReload() {
    for (int i = 0; i < g_reservedCount; ++i)
        g_reserved[i].slot = -1;
    g_dropped.clear();
}

const Game::ReloadAutoRegister _reload{&PrepareForReload};

} // namespace

} // namespace Event::Custom

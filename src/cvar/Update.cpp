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

// `CVAR_UPDATE(cvarName, value)` whenever a cvar that Lua can see changes, as
// 3.80 fires it. CVarCallbackRegistry and 3.80's own frames listen for it by
// the cvar's name. ClassicAPI's src/cvar/Update.cpp has the same contract.
//
// 3.80 sets one hook on its cvar setter (FUN_141727da0, installed through
// FUN_142a323f0): after a store whose old value was not null and differs from
// the new one, a cvar that isn't hidden fires CVAR_UPDATE(name, value). 3.3.5
// fires CVAR_UPDATE only from Script_SetCVar, with the token a caller passes
// as its third argument; that path, and C_CVar's scriptCVar argument, stay.
// The stock 3.3.5 listeners key on those tokens, and the one that keys on a
// cvar name (FloatingChatFrame, on chatStyle) is the reaction 3.80 has.
//
// 3.3.5 has no one function every store passes through: CVar::Set, Reset,
// Default and Update store the value, and so do the console's `<cvar>
// <value>` and `set` handlers and the bit-array writer, each with the store
// inlined. Every store does go through RCString::Copy, which interns the text
// in an append-only pool, so a cvar's value pointer changes exactly when its
// text does and an old pointer is never reused (Offsets.h). So the head of
// each UI frame walks the cvar list and compares each value pointer with the
// one it saw last; one that moved is a change.
//
// That fires a change at the head of the next frame, never inside the code
// that made it, which is also the safe place: the engine sets cvars mid-way
// through its own work (a graphics restart, the account-data load), where a
// listener would run in the middle of engine code that doesn't expect a
// script. A cvar fires once per frame with its value then, so a listener that
// writes the value it's given back (the Settings window does) can't swap the
// cvar between two values set in one frame. One changed and changed back
// within a frame fires nothing.
//
// The record starts when the in-game interface loads, before any addon, and
// ends when it unloads: the login screens have no CVAR_UPDATE, and the client
// deletes and re-creates the account and character cvars on logout. A cvar's
// first value is not a change: a cvar registered since the last walk is
// recorded by the hook on CVar::Register, so a set right after it fires.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "event/Custom.h"
#include "tick/FrameTick.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace CVar::Update {

namespace {

// Each cvar's value pointer as last recorded, while the in-game interface is
// up.
std::unordered_map<CVar::Handle, const char *> g_seen;
bool g_recording = false;

// CVar::Register, with every argument passed through as its stack slot.
using Register_t = CVar::Handle(__cdecl *)(const char *name, const char *help, uint32_t flags,
                                           const char *value, void *callback, uint32_t category,
                                           uint32_t setCommand, void *arg, uint32_t unk);
Register_t g_register = nullptr;

CVar::Handle __cdecl Register_h(const char *name, const char *help, uint32_t flags,
                                const char *value, void *callback, uint32_t category,
                                uint32_t setCommand, void *arg, uint32_t unk) {
    CVar::Handle cvar =
        g_register(name, help, flags, value, callback, category, setCommand, arg, unk);
    if (g_recording && cvar != nullptr)
        g_seen.emplace(cvar, *CVar::ValueSlot(cvar));
    return cvar;
}

// By name on each use: the event table is rebuilt on every reload.
int ListeningSlot() {
    const int slot = Event::Custom::Lookup("CVAR_UPDATE");
    return Event::Custom::HasListeners(slot) ? slot : -1;
}

void Start() {
    g_seen.clear();
    for (CVar::Handle cvar = CVar::First(); cvar != nullptr; cvar = CVar::Next(cvar))
        g_seen.emplace(cvar, *CVar::ValueSlot(cvar));
    g_recording = true;
}

void Poll() {
    if (!g_recording)
        return;
    std::vector<CVar::Handle> changed;
    for (CVar::Handle cvar = CVar::First(); cvar != nullptr; cvar = CVar::Next(cvar)) {
        const char *value = *CVar::ValueSlot(cvar);
        const auto [it, added] = g_seen.try_emplace(cvar, value);
        if (!added && it->second != value) {
            it->second = value;
            changed.push_back(cvar);
        }
    }
    if (changed.empty())
        return;
    const int slot = ListeningSlot();
    if (slot < 0)
        return;
    // Fired after the walk: a listener may register a cvar.
    for (CVar::Handle cvar : changed) {
        const char *name = CVar::Name(cvar);
        if (CVar::Find(name) == cvar)
            Event::Custom::Fire(slot, "%s%s", name, CVar::Value(cvar));
    }
}

void Stop() {
    g_recording = false;
    g_seen.clear();
}

const Game::HookAutoRegister _registerHook{Offsets::FUN_CVAR_REGISTER,
                                           reinterpret_cast<void *>(&Register_h),
                                           reinterpret_cast<void **>(&g_register)};
const Game::ModuleAutoRegister _autoreg{&Start};
const Tick::FrameTick::AutoSubscribeBefore _tick{&Poll};
const Game::ReloadAutoRegister _reload{&Stop};

} // namespace

} // namespace CVar::Update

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

// The frame stack's settings, as 3.80 registers them (FUN_1401AD730 and its
// neighbours): fstack_enabled, fstack_showhidden, fstack_showregions,
// fstack_showanchors and fstack_showhighlight, with 3.80's defaults and help.
// A change to any of them fires FRAMESTACK_VISIBILITY_UPDATED, which the frame
// stack tooltip listens for to open or close itself with the new settings:
// 3.80's change callback (FUN_141BBEF00) signals it when the old and the new
// text both exist and differ.
//
// This client runs a change callback before it stores the value, so the
// callback only marks the change; the event fires at the head of the next
// frame, when GetCVarBool reads the new value. Changes in one frame fire it
// once.
//
// 3.80's other two frame stack cvars, fstack_preferParentKeys and
// fstack_showRaisedFrameLevels, are left out.

#include "Game.h"
#include "cvar/CVar.h"
#include "event/Custom.h"
#include "tick/FrameTick.h"

#include <cstring>

namespace Tooltip::FrameStackSettings {

namespace {

constexpr const char *kEvent = "FRAMESTACK_VISIBILITY_UPDATED";

bool g_changed = false;

bool __cdecl OnChange(CVar::Handle, const char *prev, const char *value, void *) {
    if (prev != nullptr && value != nullptr && std::strcmp(prev, value) != 0)
        g_changed = true;
    return true;
}

void Poll() {
    if (!g_changed)
        return;
    g_changed = false;
    Event::Custom::Fire(Event::Custom::Lookup(kEvent), "");
}

void Register() {
    CVar::Register("fstack_enabled", "0: Hide Framestack Tooltip (Default), 1: Show Framestack Tooltip.", "0",
                   &OnChange);
    CVar::Register("fstack_showhidden", "0: Hide Hidden (Default), 1: Show Hidden.", "0", &OnChange);
    CVar::Register("fstack_showregions", "0: Hide Regions, 1: Show Regions (Default).", "1", &OnChange);
    CVar::Register("fstack_showanchors", "0: Hide Anchors, 1: Show Anchors (Default).", "1", &OnChange);
    CVar::Register("fstack_showhighlight", "0: Hide Highlight, 1: Show Highlight (Default).", "1", &OnChange);
}

const Event::Custom::AutoReserve _event{kEvent};
const Game::ModuleAutoRegister _autoreg{&Register};
const Tick::FrameTick::AutoSubscribeBefore _tick{&Poll};

} // namespace

} // namespace Tooltip::FrameStackSettings

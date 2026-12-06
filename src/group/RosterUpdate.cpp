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

// `GROUP_ROSTER_UPDATE` — the group's roster changed, once per frame. Ported
// from ClassicAPI's src/group/RosterUpdate.cpp: the 3.80.2 party update and
// group destroy queue it as a one-entry deferred event (0x140EC0890), and the
// deferred-event flush near the end of the world update fires it once, with no
// payload (0x140E9E460). A join or a leave fires GROUP_JOINED or GROUP_LEFT
// immediately and this one later in the frame.
//
// 3.3.5 signals a roster change with PARTY_MEMBERS_CHANGED and
// RAID_ROSTER_UPDATE — every SMSG_GROUP_LIST ends in the first, so leader,
// loot-method and subgroup changes count too. Each arms the event here, and
// the frame tick fires it.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"
#include "tick/FrameTick.h"

namespace Group::RosterUpdate {

namespace {

constexpr const char *kEventName = "GROUP_ROSTER_UPDATE";

const Event::Custom::AutoReserve _reserve{kEventName};

bool g_pending = false;

void Arm() { g_pending = true; }

// Cleared before the fire, so a roster change in a handler fires next frame.
void OnFrame() {
    if (!g_pending)
        return;
    g_pending = false;
    Event::Custom::Fire(Event::Custom::Lookup(kEventName), "");
}

const Event::SignalHook::AutoObserve _party{Offsets::EVENT_PARTY_MEMBERS_CHANGED, &Arm};
const Event::SignalHook::AutoObserve _raid{Offsets::EVENT_RAID_ROSTER_UPDATE, &Arm};
const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

} // namespace

} // namespace Group::RosterUpdate

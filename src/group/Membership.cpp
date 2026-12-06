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

// GROUP_JOINED / GROUP_FORMED / GROUP_LEFT(category, partyGUID): the player
// entering and leaving a group. Ported from ClassicAPI's
// src/group/Membership.cpp, which follows the 3.80.2 party update
// (0x1417FFE10): GROUP_JOINED when it creates a group object, GROUP_LEFT when
// it destroys one, GROUP_FORMED once per group object when it holds two
// players. Logout frees the objects and fires nothing, so the first party
// update after a login fires GROUP_JOINED; /reload and a loading screen keep
// them and fire nothing.
//
// 3.3.5 signals every roster change with PARTY_MEMBERS_CHANGED and
// RAID_ROSTER_UPDATE, after the roster is rebuilt. The events ride on those
// signals: when a membership differs from the last one seen, JOINED or LEFT
// fires, before the engine's own roster event.
//
// Where 3.3.5 differs from 1.12: the client keeps the home group and the
// battleground or arena group apart (Group::Info), as 3.80.2 does, so each
// category is tracked and reported on its own — entering a battleground while
// in a party fires GROUP_JOINED(LE_PARTY_CATEGORY_INSTANCE) alone.
//
// - partyGUID: nil. SMSG_GROUP_LIST carries a group GUID, but the client keeps
//   it only in the packet's resend check (0x00C9EAE8 / 0x00C9EAF8), which no
//   leave clears.
// - A 3.3.5 group always holds the player and at least one other, so
//   GROUP_FORMED follows every GROUP_JOINED.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"
#include "group/Info.h"

namespace Group::Membership {

namespace {

const Event::Custom::AutoReserve _joined{"GROUP_JOINED"};
const Event::Custom::AutoReserve _formed{"GROUP_FORMED"};
const Event::Custom::AutoReserve _left{"GROUP_LEFT"};

struct Category {
    int id;
    bool (*test)();
    bool in;
};

// The DLL outlives /reload, so the memberships survive it and a reload fires
// nothing; a glue entry (logout) clears them without an event.
Category g_categories[] = {
    {Info::LE_PARTY_CATEGORY_HOME, &Info::InHomeGroup, false},
    {Info::LE_PARTY_CATEGORY_INSTANCE, &Info::InInstanceGroup, false},
};

void Fire(const char *name, int category) {
    Event::Custom::Fire(Event::Custom::Lookup(name), "%d", category);
}

void OnRoster() {
    for (Category &c : g_categories) {
        const bool in = c.test();
        if (in == c.in)
            continue;
        c.in = in;
        if (!in) {
            Fire("GROUP_LEFT", c.id);
            continue;
        }
        Fire("GROUP_JOINED", c.id);
        Fire("GROUP_FORMED", c.id);
    }
}

const Event::SignalHook::AutoObserve _party{Offsets::EVENT_PARTY_MEMBERS_CHANGED, &OnRoster};
const Event::SignalHook::AutoObserve _raid{Offsets::EVENT_RAID_ROSTER_UPDATE, &OnRoster};

void OnGlueEntry() {
    for (Category &c : g_categories)
        c.in = false;
}

const Game::GlueEntryAutoRegister _glue{&OnGlueEntry};

} // namespace

} // namespace Group::Membership

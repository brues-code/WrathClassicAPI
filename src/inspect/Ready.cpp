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

// `INSPECT_READY(inspecteeGUID)` — as the 3.80.2 client fires it.
//
// 3.80.2's inspect-result handler (0x141454640) drops a result whose GUID is
// not the inspect target (the one NotifyInspect asked for). For the target it
// stores the whole result (items, talents, guild, honor), then fires
// INSPECT_READY with that GUID. Its other fires are cache callbacks of
// GetInventoryItemQuality and C_PaperDollInfo.GetInspectGuildInfo, which
// 3.3.5's versions do not have.
//
// 3.3.5's answer to NotifyInspect is SMSG_INSPECT_TALENT
// (FUN_PACKET_SMSG_INSPECT_TALENT): talents and items. For the target only,
// it fires INSPECT_TALENT_READY between the two. So a before-observer on that
// event takes the GUID, and a post-hook on the handler fires INSPECT_READY
// once the items are stored too.

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "event/SignalHook.h"

#include <cstdint>

namespace Inspect::Ready {

namespace {

constexpr const char *kName = "INSPECT_READY";
const Event::Custom::AutoReserve _reserve{kName};

// The inspect target the current packet is for; 0 outside the handler and for
// a packet about any other player.
uint64_t g_ready = 0;

void OnTalentReady() {
    g_ready = *reinterpret_cast<const uint64_t *>(Offsets::VAR_INSPECT_TARGET_GUID);
}

const Event::SignalHook::AutoObserve _talentReady{Offsets::EVENT_INSPECT_TALENT_READY, &OnTalentReady};

using Packet_t = int(__cdecl *)(void *param, int msgID, uint32_t time, void *msg);
Packet_t g_original = nullptr;

int __cdecl InspectTalent_h(void *param, int msgID, uint32_t time, void *msg) {
    g_ready = 0;
    const int result = g_original(param, msgID, time, msg);
    const uint64_t guid = g_ready;
    g_ready = 0;
    if (guid != 0) {
        char text[Guid::STRING_SIZE];
        Event::Custom::Fire(Event::Custom::Lookup(kName), "%s",
                            Guid::Format(Guid::Split(guid), text, sizeof(text)));
    }
    return result;
}

const Game::HookAutoRegister _hook{Offsets::FUN_PACKET_SMSG_INSPECT_TALENT,
                                   reinterpret_cast<void *>(&InspectTalent_h),
                                   reinterpret_cast<void **>(&g_original)};

} // namespace

} // namespace Inspect::Ready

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

// Sole owner of the hook on the player's shared packet handler
// (`Offsets::FUN_PACKET_PLAYER_GROUP_9`). A hook target may carry only one
// detour, so the features that read its packets are called from here in a
// fixed order. A feature that reads the packet runs before the engine's
// handler, reads it from its start with Net::DataStore, and has the read
// cursor put back after it, so the handler sees the packet untouched. A
// feature that only reacts to the packet runs after the handler.

#include "Game.h"
#include "Offsets.h"
#include "item/NewItems.h"
#include "net/DataStore.h"
#include "player/HearthstoneBound.h"

#include <cstdint>

namespace Net::PlayerPacket {

namespace {

// The engine's packet-handler signature, `int __cdecl(void *param, uint32
// msgId, uint32 time, CDataStore *msg)`.
using Handler_t = int(__cdecl *)(void *param, uint32_t msgId, uint32_t time, void *msg);
Handler_t g_original = nullptr;

int __cdecl Handler_h(void *param, uint32_t msgId, uint32_t time, void *msg) {
    if (msgId == Offsets::OPCODE_SMSG_ITEM_PUSH_RESULT && msg != nullptr) {
        uint32_t &cursor = DataStore::Cursor(msg);
        const uint32_t start = cursor;
        // The bag items that are new (C_NewItems).
        Item::NewItems::OnItemPushPacket(msg);
        cursor = start;
    }
    const int result = g_original(param, msgId, time, msg);
    // The hearthstone's new bind point (HEARTHSTONE_BOUND).
    if (msgId == Offsets::OPCODE_SMSG_PLAYERBOUND)
        Player::HearthstoneBound::OnPlayerBoundPacket();
    return result;
}

const Game::HookAutoRegister _hook{Offsets::FUN_PACKET_PLAYER_GROUP_9, reinterpret_cast<void *>(&Handler_h),
                                   reinterpret_cast<void **>(&g_original)};

} // namespace

} // namespace Net::PlayerPacket

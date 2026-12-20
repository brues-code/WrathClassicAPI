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

// C_QuestLog.IsQuestFlaggedCompleted(questID) and
// C_QuestLog.GetAllCompletedQuestIDs(), answered at once from the client.
//
// 3.80.2 (FUN_140D8DFC0) tests the quest's bit in a completed-quests bit array
// the server keeps on the active player. This server sends no such field: the
// client learns completed quests only from the reply to
// CMSG_QUERY_QUESTS_COMPLETED, which fills the engine's s_completedQuests list
// (what GetQuestsCompleted reads). So:
//   - The query goes out once per login, after SMSG_LOGIN_VERIFY_WORLD, the
//     first point the server takes it. The server sends the player object in
//     the same burst, so PLAYER_LOGIN fires before the reply can come back
//     (about a second later in testing). Until then nothing reads as
//     completed.
//   - A turn-in (Quest::TurnedIn) appends the quest to that same list, as the
//     server adds every rewarded quest to the set it replies with, so
//     GetQuestsCompleted agrees with these between replies.
//   - A sorted copy of the list's IDs answers lookups; it is rebuilt after
//     each reply (before its QUEST_QUERY_COMPLETE runs any handler) and
//     counts as empty while the engine's list is empty (the engine empties
//     it on entering and leaving the world).
//
// IsQuestFlaggedCompleted reads its ID as 3.80.2 does (FUN_140A91460, the
// int32 reader) and is false for any quest not listed. GetAllCompletedQuestIDs
// is not in 3.80.2: modern clients return the completed questIDs as an array;
// here it is in ascending order.

#include "quest/Completed.h"

#include "Game.h"
#include "Offsets.h"
#include "lua/Arg.h"
#include "net/Packet.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace Quest::Completed {

namespace {

// Storm's TSLink: `next` is the next node, or the list's terminator tagged
// with bit 0 at the end.
struct Link {
    Link *prevLink;
    uintptr_t next;
};

struct Node {
    Link link;
    int32_t questID;
};
static_assert(sizeof(Node) == 0xC, "s_completedQuests node");

Link &Terminator() { return *reinterpret_cast<Link *>(Offsets::VAR_COMPLETED_QUESTS + 4); }

const Node *NodeAt(uintptr_t next) {
    return (next & 1) != 0 || next == 0 ? nullptr : reinterpret_cast<const Node *>(next);
}

const Node *Head() { return NodeAt(Terminator().next); }

// The list's IDs, sorted; stale (rebuilt on the next read) while g_dirty.
std::vector<int32_t> g_ids;
bool g_dirty = true;

const std::vector<int32_t> &Ids() {
    if (Head() == nullptr) {
        g_ids.clear();
        g_dirty = false;
    } else if (g_dirty) {
        g_ids.clear();
        for (const Node *node = Head(); node != nullptr; node = NodeAt(node->link.next))
            g_ids.push_back(node->questID);
        std::sort(g_ids.begin(), g_ids.end());
        g_ids.erase(std::unique(g_ids.begin(), g_ids.end()), g_ids.end());
        g_dirty = false;
    }
    return g_ids;
}

bool Contains(int32_t questID) {
    const std::vector<int32_t> &ids = Ids();
    return std::binary_search(ids.begin(), ids.end(), questID);
}

// Appends a node as the reply handler does, so the engine's own clear frees it.
void Append(int32_t questID) {
    using SMemAlloc_t = void *(__stdcall *)(uint32_t size, const char *file, int line, int flags);
    auto *node = static_cast<Node *>(
        reinterpret_cast<SMemAlloc_t>(Offsets::FUN_STORM_SMEM_ALLOC)(sizeof(Node), __FILE__, __LINE__, 8));
    if (node == nullptr)
        return;
    node->questID = questID;
    Link &terminator = Terminator();
    Link *last = terminator.prevLink;
    node->link.prevLink = last;
    node->link.next = last->next;
    last->next = reinterpret_cast<uintptr_t>(node);
    terminator.prevLink = &node->link;
}

using PacketHandler_t = int(__cdecl *)(void *param, int msgId, uint32_t time, void *msg);
PacketHandler_t Reply_o = nullptr;
PacketHandler_t VerifyWorld_o = nullptr;

int __cdecl Reply_h(void *param, int msgId, uint32_t time, void *msg) {
    g_dirty = true;
    return Reply_o(param, msgId, time, msg);
}

int __cdecl VerifyWorld_h(void *param, int msgId, uint32_t time, void *msg) {
    const int result = VerifyWorld_o(param, msgId, time, msg);
    Net::Packet::Writer(Offsets::OPCODE_CMSG_QUERY_QUESTS_COMPLETED).Send();
    return result;
}

const Game::HookAutoRegister _replyHook{Offsets::FUN_QUERY_QUESTS_COMPLETED_RESPONSE,
                                        reinterpret_cast<void *>(&Reply_h), reinterpret_cast<void **>(&Reply_o)};
const Game::HookAutoRegister _verifyWorldHook{Offsets::FUN_LOGIN_VERIFY_WORLD,
                                              reinterpret_cast<void *>(&VerifyWorld_h),
                                              reinterpret_cast<void **>(&VerifyWorld_o)};

int __cdecl Script_IsQuestFlaggedCompleted(void *L) {
    int32_t questID = 0;
    Game::Lua::Arg::Int32(L, 1, "Usage: local isCompleted = C_QuestLog.IsQuestFlaggedCompleted(questID)", questID);
    Game::Lua::PushBool(L, Contains(questID));
    return 1;
}

int __cdecl Script_GetAllCompletedQuestIDs(void *L) {
    const std::vector<int32_t> &ids = Ids();
    Game::Lua::CreateTable(L, static_cast<int>(ids.size()), 0);
    for (size_t i = 0; i < ids.size(); ++i) {
        Game::Lua::PushNumber(L, static_cast<double>(ids[i]));
        Game::Lua::RawSetI(L, -2, static_cast<int>(i + 1));
    }
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_QuestLog", "IsQuestFlaggedCompleted", &Script_IsQuestFlaggedCompleted);
    Game::Lua::RegisterTableFunction("C_QuestLog", "GetAllCompletedQuestIDs", &Script_GetAllCompletedQuestIDs);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

void Add(uint32_t questID) {
    const auto id = static_cast<int32_t>(questID);
    if (Contains(id))
        return;
    Append(id);
    std::vector<int32_t> &ids = g_ids;
    ids.insert(std::upper_bound(ids.begin(), ids.end(), id), id);
}

} // namespace Quest::Completed

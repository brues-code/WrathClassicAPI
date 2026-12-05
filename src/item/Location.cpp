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

#include "item/Location.h"

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"
#include "unit/Resolve.h"

#include <cstdint>

namespace Item::Location {

namespace {

// ResolveUnitToken is plain cdecl — the engine's own callers push
// the token string and CALL (see disassembly at FUN_005EA3E0 +0x2F).
// GetItemBySlot and CGItem::GetContainer are __thiscall, exposed as
// `__fastcall` with a dummy EDX: same register layout (ECX = this,
// EDX unused, remaining args on the stack). Same pattern we use for
// other engine class methods.
using GetItemBySlot_t = void *(__fastcall *)(void *invMgr, void *edx, int slot0Based);
// `CGItem::GetContainer` — vtable slot 10 (byte offset 0x28). Returns
// the item's CGContainer if it's a bag, else NULL. Called by the
// engine in `PackBagSlot` at FUN_005D7380 as
// `(**(code **)(*bagItem + 0x28))()`.
using GetContainer_t = void *(__fastcall *)(void *bagItem, void *edx);
constexpr int kGetContainerVtableSlot = 10;

void *ResolvePlayerInvMgr() {
    auto *player = static_cast<uint8_t *>(Unit::ResolveToken("player"));
    if (player == nullptr)
        return nullptr;
    return player + Offsets::OFF_PLAYER_INVENTORY_MANAGER;
}

const uint8_t *CallGetItemBySlot(void *invMgr, int slot0Based) {
    auto fn = reinterpret_cast<GetItemBySlot_t>(Offsets::FUN_ITEMMGR_GET_ITEM_BY_SLOT);
    return static_cast<const uint8_t *>(fn(invMgr, nullptr, slot0Based));
}

// Read `loc.fieldName` and return it as an int. Leaves the Lua stack
// as it found it. Returns false if the field is missing or non-numeric.
bool TryReadIntField(void *L, int locIdx, const char *fieldName, int *out) {
    Game::Lua::GetField(L, locIdx, fieldName); // pushes value
    const bool ok = Game::Lua::IsNumber(L, -1);
    if (ok)
        *out = static_cast<int>(Game::Lua::ToNumber(L, -1));
    Game::Lua::SetTop(L, -2); // pop value (or nil)
    return ok;
}

} // namespace

const uint8_t *ResolveEquipmentSlot(int slot1Based) {
    if (slot1Based < Offsets::EQUIPMENT_SLOT_FIRST ||
        slot1Based > Offsets::EQUIPMENT_SLOT_LAST)
        return nullptr;
    void *invMgr = ResolvePlayerInvMgr();
    if (invMgr == nullptr)
        return nullptr;
    // Engine's Lua wrappers all decrement the 1-based slot before
    // calling GetItemBySlot — the linearized slot index is 0-based.
    return CallGetItemBySlot(invMgr, slot1Based - 1);
}

namespace {

// One of the player's own linear-slot ranges — the containers that live
// directly in the inventory manager rather than in a CGContainer of their
// own. `first == 0` means `bagID` names no such range.
struct PlayerRange {
    int first = 0;
    int last = 0;

    int size() const { return last - first + 1; }
    bool valid() const { return first != 0; }
};

PlayerRange PlayerRangeFor(int bagID) {
    if (bagID == 0)
        return {Offsets::INVMGR_BACKPACK_FIRST_SLOT, Offsets::INVMGR_BACKPACK_LAST_SLOT};
    if (bagID == -1)
        return {Offsets::INVMGR_BANK_MAIN_FIRST_SLOT, Offsets::INVMGR_BANK_MAIN_LAST_SLOT};
    if (bagID == -2)
        return {Offsets::INVMGR_KEYRING_FIRST_SLOT, Offsets::INVMGR_KEYRING_LAST_SLOT};
    return {};
}

// Returns the CGContainer for a bag bagID (`1..11`), or nullptr if the bag
// slot is empty or the item isn't actually a container. The player's own
// ranges (backpack, bank, keyring) are NOT CGContainers — they're ranges of
// the invMgr, handled separately.
void *ResolveEquippedBagContainer(int bagID) {
    const uint8_t *bagItem = ResolveEquippedBag(bagID);
    if (bagItem == nullptr)
        return nullptr;

    // CGItem::GetContainer via vtable slot 10 (byte offset 0x28).
    // Returns the bag's CGContainer if it's a container, else NULL.
    auto vtable = *reinterpret_cast<void *const *const *>(bagItem);
    auto getContainer =
        reinterpret_cast<GetContainer_t>(vtable[kGetContainerVtableSlot]);
    return getContainer(const_cast<uint8_t *>(bagItem), nullptr);
}

} // namespace

const uint8_t *ResolveEquippedBag(int bagID) {
    int linearSlot = 0;
    if (bagID >= 1 && bagID <= 4) {
        linearSlot = Offsets::INVMGR_BAG_FIRST_SLOT + bagID - 1;
    } else if (bagID >= Offsets::FIRST_BANK_BAG_ID &&
               bagID <= Offsets::LAST_BANK_BAG_ID) {
        linearSlot = Offsets::INVMGR_BANK_BAG_FIRST_SLOT + bagID -
                     Offsets::FIRST_BANK_BAG_ID;
    } else {
        return nullptr;
    }

    void *invMgr = ResolvePlayerInvMgr();
    if (invMgr == nullptr)
        return nullptr;
    return CallGetItemBySlot(invMgr, linearSlot);
}

const uint8_t *ResolveBagSlot(int bagID, int slotIndex) {
    if (slotIndex < 1)
        return nullptr;

    // Backpack / bank / keyring: a range of the player's own invMgr, indexed
    // by the linear slot the range's base puts this 1-based slot at.
    const PlayerRange range = PlayerRangeFor(bagID);
    if (range.valid()) {
        const int linearSlot = range.first + slotIndex - 1;
        if (linearSlot > range.last)
            return nullptr; // would alias into the next range
        void *invMgr = ResolvePlayerInvMgr();
        if (invMgr == nullptr)
            return nullptr;
        return CallGetItemBySlot(invMgr, linearSlot);
    }

    void *container = ResolveEquippedBagContainer(bagID);
    if (container == nullptr)
        return nullptr;

    // Slot within the bag is 1-based in Lua, 0-based for the
    // engine. Engine bounds-checks slot < container->numSlots
    // internally; CallGetItemBySlot returns nullptr for OOR.
    return CallGetItemBySlot(container, slotIndex - 1);
}

int GetBagNumSlots(int bagID) {
    const PlayerRange range = PlayerRangeFor(bagID);
    if (range.valid())
        return range.size();

    void *container = ResolveEquippedBagContainer(bagID);
    if (container == nullptr)
        return 0;
    return *reinterpret_cast<const int *>(
        static_cast<const uint8_t *>(container) +
        Offsets::OFF_CONTAINER_NUM_SLOTS);
}

void *PlayerInventoryManager() { return ResolvePlayerInvMgr(); }

bool IsWellFormed(void *L, int idx) {
    const int t = Game::Lua::Type(L, idx);
    if (t == Game::Lua::TYPE_STRING)
        return true;
    if (t != Game::Lua::TYPE_TABLE)
        return false;
    int value = 0;
    if (TryReadIntField(L, idx, "equipmentSlotIndex", &value))
        return true;
    return TryReadIntField(L, idx, "bagID", &value) &&
           TryReadIntField(L, idx, "slotIndex", &value);
}

const uint8_t *RequireItem(void *L, int idx, const char *usage) {
    const uint8_t *item = IsWellFormed(L, idx) ? Resolve(L, idx) : nullptr;
    if (item == nullptr)
        Game::Lua::ArgError(L, idx, usage);
    return item;
}

const uint8_t *ResolveGuidString(const char *guidStr) {
    const Guid::Pair g = Guid::Parse(guidStr);
    if (!g.valid())
        return nullptr;
    // ObjectMgr::Get gated on the ITEM type mask, so non-item GUIDs (units,
    // players, …) return nullptr.
    return static_cast<const uint8_t *>(Guid::ResolveObject(g, Offsets::OBJ_FLAGS_ITEM));
}

const uint8_t *Resolve(void *L, int locIdx) {
    const int t = Game::Lua::Type(L, locIdx);

    if (t == Game::Lua::TYPE_STRING) {
        // GUID-string form: `"0xHHHHHHHHLLLLLLLL"` (or bare hex).
        // ObjectMgr::Get returns the CGItem* directly, gated on the
        // ITEM type mask so non-item GUIDs (units, players, etc.)
        // return nullptr without further checks here.
        return ResolveGuidString(Game::Lua::ToString(L, locIdx));
    }

    if (t != Game::Lua::TYPE_TABLE)
        return nullptr;

    int eqSlot = 0;
    if (TryReadIntField(L, locIdx, "equipmentSlotIndex", &eqSlot))
        return ResolveEquipmentSlot(eqSlot);

    int bagID = 0, slotIndex = 0;
    if (TryReadIntField(L, locIdx, "bagID", &bagID) &&
        TryReadIntField(L, locIdx, "slotIndex", &slotIndex))
        return ResolveBagSlot(bagID, slotIndex);

    return nullptr;
}

} // namespace Item::Location

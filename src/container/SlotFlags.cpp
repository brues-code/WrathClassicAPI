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

// Bag slot flags: C_Container.GetBagSlotFlag, SetBagSlotFlag and
// IsBagSlotFlagEnabledOnOtherBankBags, Enum.BagSlotFlags, the
// LE_BAG_FILTER_FLAG_* constants and BAG_SLOT_FLAGS_UPDATED /
// BANK_BAG_SLOT_FLAGS_UPDATED, as 3.80.2 has them (WowClassicGM-China.exe
// 3.80.2.69496), working.
//
// 3.80.2 keeps a flags word per bag slot in its ActivePlayer fields (+0x16468,
// four bags; +0x16478, seven bank bags), and SetBagSlotFlag only asks the
// server to change it (PlayerCliChangeBagSlotFlag); the field update fires
// the event. A build constant switches both off there: Get is always false
// and Set sends nothing. The argument readers and usage errors below are that
// client's; the switch is not copied.
//
// A 3.3.5 server has no such field, so each word is a hidden cvar saved with
// the character: a flag belongs to the slot, not to the bag in it. A Set that
// changes a word fires the event the field update would have, with the
// payload the UIs read: the bag's ID for BAG_SLOT_FLAGS_UPDATED, and the bank
// bag's number (1-7, its ID less NUM_BAG_SLOTS) for BANK_BAG_SLOT_FLAGS_UPDATED.
//
// What the flags do is the sort's (container/Sort.cpp): DisableAutoSort and
// the six item-class assignments. ExcludeJunkSell and the two expansion flags
// are kept and returned but change nothing here.

#include "container/SlotFlags.h"

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "cvar/CVar.h"
#include "event/Custom.h"
#include "lua/Arg.h"

#include <cstdio>
#include <iterator>

namespace Container::SlotFlags {

namespace {

constexpr int kBagFirst = 1;
constexpr int kBagCount = 4;
constexpr int kBankBagFirst = Offsets::FIRST_BANK_BAG_ID;
constexpr int kBankBagCount = Offsets::LAST_BANK_BAG_ID - Offsets::FIRST_BANK_BAG_ID + 1;

// Every Enum.BagSlotFlags bit (0x1 .. 0x200).
constexpr uint32_t kAllFlags = 0x3FF;

const char *const kBagCVars[kBagCount] = {"bagSlotFlags1", "bagSlotFlags2", "bagSlotFlags3", "bagSlotFlags4"};
const char *const kBankBagCVars[kBankBagCount] = {"bankBagSlotFlags1", "bankBagSlotFlags2", "bankBagSlotFlags3",
                                                  "bankBagSlotFlags4", "bankBagSlotFlags5", "bankBagSlotFlags6",
                                                  "bankBagSlotFlags7"};

CVar::Handle g_bags[kBagCount] = {};
CVar::Handle g_bankBags[kBankBagCount] = {};

const Event::Custom::AutoReserve _bagEvent{"BAG_SLOT_FLAGS_UPDATED"};
const Event::Custom::AutoReserve _bankBagEvent{"BANK_BAG_SLOT_FLAGS_UPDATED"};

bool IsBag(int bagID) { return bagID >= kBagFirst && bagID < kBagFirst + kBagCount; }

bool IsBankBag(int bagID) { return bagID >= kBankBagFirst && bagID < kBankBagFirst + kBankBagCount; }

// The cvar holding `bagID`'s word, null for an ID without a slot.
CVar::Handle WordOf(int bagID) {
    if (IsBag(bagID))
        return g_bags[bagID - kBagFirst];
    if (IsBankBag(bagID))
        return g_bankBags[bagID - kBankBagFirst];
    return nullptr;
}

uint32_t Read(CVar::Handle word) {
    return word != nullptr ? static_cast<uint32_t>(CVar::Int(word)) & kAllFlags : 0;
}

// flag (FUN_140BEC9A0): a number whose truncated value has no bit outside the
// ten flags, so one flag, several, or none. Anything else, a negative number
// included, is the bare usage error.
void FlagArg(void *L, int arg, const char *usage, uint32_t &out) {
    if (!Game::Lua::IsNumber(L, arg)) {
        Game::Lua::Arg::Usage(L, arg, usage);
        return;
    }
    const int64_t value = Game::Lua::Arg::ToInteger64(Game::Lua::ToNumber(L, arg));
    if ((static_cast<uint64_t>(value) | kAllFlags) != kAllFlags) {
        Game::Lua::Arg::Usage(L, arg, usage);
        return;
    }
    out = static_cast<uint32_t>(value);
}

// C_Container.GetBagSlotFlag(bagIndex, flag) -> isSet: whether any bit of
// `flag` is set on the slot. False for an ID without a slot.
int __cdecl Script_GetBagSlotFlag(void *L) {
    constexpr char kUsage[] = "Usage: local isSet = C_Container.GetBagSlotFlag(bagIndex, flag)";
    const int bagID = Bag::BagArg(L, 1, kUsage);
    uint32_t flag = 0;
    FlagArg(L, 2, kUsage, flag);
    Game::Lua::PushBool(L, (Of(bagID) & flag) != 0);
    return 1;
}

// C_Container.SetBagSlotFlag(bagIndex, flag, isSet): sets or clears every bit
// of `flag` on the slot. An ID without a slot changes nothing.
int __cdecl Script_SetBagSlotFlag(void *L) {
    constexpr char kUsage[] = "Usage: C_Container.SetBagSlotFlag(bagIndex, flag, isSet)";
    const int bagID = Bag::BagArg(L, 1, kUsage);
    uint32_t flag = 0;
    FlagArg(L, 2, kUsage, flag);
    bool isSet = false;
    Game::Lua::Arg::Bool(L, 3, kUsage, isSet);

    CVar::Handle word = WordOf(bagID);
    if (word == nullptr)
        return 0;
    const uint32_t before = Read(word);
    const uint32_t after = isSet ? (before | flag) : (before & ~flag);
    if (after == before)
        return 0;
    char value[16];
    std::snprintf(value, sizeof value, "%u", after);
    CVar::Set(word, value, true);
    if (IsBag(bagID))
        Event::Custom::Fire(Event::Custom::Lookup("BAG_SLOT_FLAGS_UPDATED"), "%d", bagID);
    else
        Event::Custom::Fire(Event::Custom::Lookup("BANK_BAG_SLOT_FLAGS_UPDATED"), "%d", bagID - kBankBagFirst + 1);
    return 0;
}

// C_Container.IsBagSlotFlagEnabledOnOtherBankBags(bagIndex, flagIndex) ->
// isSet: whether a bank bag slot has the flag numbered `flagIndex`, counting
// the bits from 1. As 3.80.2 has it (0x140BE9E70), the slot it skips is the
// one whose position among the bank bags (0-based) is bagIndex - 1, so a bank
// container ID skips a later bank bag, or none, rather than itself.
int __cdecl Script_IsBagSlotFlagEnabledOnOtherBankBags(void *L) {
    constexpr char kUsage[] =
        "Usage: local isSet = C_Container.IsBagSlotFlagEnabledOnOtherBankBags(bagIndex, flagIndex)";
    const int bagID = Bag::BagArg(L, 1, kUsage);
    uint32_t flagIndex = 0;
    Game::Lua::Arg::Index(L, 2, kUsage, flagIndex);
    const uint32_t mask = 1u << (flagIndex & 31u);
    bool found = false;
    for (int i = 0; i < kBankBagCount && !found; ++i)
        found = i != bagID - 1 && (Read(g_bankBags[i]) & mask) == mask;
    Game::Lua::PushBool(L, found);
    return 1;
}

const Game::Lua::EnumIntegerEntry kFlags[] = {
    {"DisableAutoSort", 0x1},       {"ClassEquipment", 0x2}, {"ClassConsumables", 0x4},
    {"ClassProfessionGoods", 0x8},  {"ClassJunk", 0x10},     {"ClassQuestItems", 0x20},
    {"ExcludeJunkSell", 0x40},      {"ClassReagents", 0x80}, {"ExpansionCurrent", 0x100},
    {"ExpansionLegacy", 0x200},
};

// 3.80.2's older bag-filter numbering (FUN_141686D80): 1 to 5, not bits.
struct Constant {
    const char *name;
    int value;
};
constexpr Constant kFilterConstants[] = {
    {"LE_BAG_FILTER_FLAG_IGNORE_CLEANUP", 1}, {"LE_BAG_FILTER_FLAG_EQUIPMENT", 2},
    {"LE_BAG_FILTER_FLAG_CONSUMABLES", 3},    {"LE_BAG_FILTER_FLAG_TRADE_GOODS", 4},
    {"LE_BAG_FILTER_FLAG_JUNK", 5},           {"NUM_LE_BAG_FILTER_FLAGS", 5},
};

CVar::Handle RegisterWord(const char *name) {
    return CVar::Register(name, nullptr, "0", nullptr, Offsets::CVAR_FLAG_CHARACTER | Offsets::CVAR_FLAG_HIDDEN);
}

void RegisterLuaFunctions() {
    for (int i = 0; i < kBagCount; ++i)
        g_bags[i] = RegisterWord(kBagCVars[i]);
    for (int i = 0; i < kBankBagCount; ++i)
        g_bankBags[i] = RegisterWord(kBankBagCVars[i]);

    Game::Lua::RegisterIntegerEnum("Enum", "BagSlotFlags", kFlags, static_cast<int>(std::size(kFlags)));
    if (void *L = Game::Lua::State())
        for (const Constant &c : kFilterConstants)
            Game::Lua::SetGlobalNumber(L, c.name, c.value);

    Game::Lua::RegisterTableFunction("C_Container", "GetBagSlotFlag", &Script_GetBagSlotFlag);
    Game::Lua::RegisterTableFunction("C_Container", "SetBagSlotFlag", &Script_SetBagSlotFlag);
    Game::Lua::RegisterTableFunction("C_Container", "IsBagSlotFlagEnabledOnOtherBankBags",
                                     &Script_IsBagSlotFlagEnabledOnOtherBankBags);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

uint32_t Of(int bagID) { return Read(WordOf(bagID)); }

} // namespace Container::SlotFlags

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

// C_LossOfControl — the loss-of-control effects on the player, as 3.80.2
// keeps and serves them. Ported from ClassicAPI's lossofcontrol/Info.cpp.
//
// 3.80.2 gets every effect from the server: CLIENT_LOSS_OF_CONTROL_AURA_UPDATE
// (one entry per aura effect: slot, effect, type, mechanic) and
// CLIENT_ADD_LOSS_OF_CONTROL (a timed entry with no aura: type, mechanic,
// spell, timer, lockout school). It keeps one list per unit (FUN_14197ebc0
// inserts, FUN_14197e4e0 expires the timed ones). 3.3.5 sends neither, so the
// entries are found here:
//   1. SCHOOL_INTERRUPT — an interrupt's school lockout. The server sends it
//      as one SMSG_SPELL_COOLDOWN for the player that carries every spell of
//      the locked schools with one duration (Player::ProhibitSpellSchool),
//      a shape no other cooldown packet has. The locked schools are those of
//      the spells with one school. The interrupting spell isn't in the
//      packet, so spellID is 0. These are 3.80.2's timed entries, removed when
//      the timer ends.
//   2. Aura effects — one entry per effect of a harmful aura on the player
//      whose aura type takes control (possess, confuse, charm, fear, stun,
//      pacify, root, silence, pacify-silence, the three disarms), keyed like
//      3.80.2's by (slot, effect). The mechanic is the effect's, else the
//      spell's. As in 3.80.2, an aura entry stays until the aura goes, with
//      timeRemaining 0 once its timer has run out.
// A per-frame check keeps the list as 3.80.2's insert does and fires
// LOSS_OF_CONTROL_ADDED / _UPDATE as 3.80.2 does at each insert; the getters
// read that list.

#include "lossofcontrol/Lockout.h"

#include "Game.h"
#include "Offsets.h"
#include "aura/Data.h"
#include "aura/Instance.h"
#include "duration/Object.h"
#include "event/Custom.h"
#include "net/DataStore.h"
#include "spell/Lookup.h"
#include "tick/FrameTick.h"
#include "time/Clock.h"
#include "unit/Player.h"
#include "unit/Resolve.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace LossOfControl {

namespace {

using Time::Clock::NowMs;

// Whether wrapping tick `a` is at or past `b`.
bool Reached(uint32_t a, uint32_t b) { return static_cast<int32_t>(a - b) >= 0; }

uint32_t Remaining(uint32_t now, uint32_t end) { return Reached(now, end) ? 0 : end - now; }

// ---- 3.80.2's per-type tables (0x1444e2e50 / 0x1444e2ed0 / 0x1444e2f10) ----

enum Type {
    TYPE_NONE = 0,
    TYPE_POSSESS = 1,
    TYPE_CONFUSE = 2,
    TYPE_CHARM = 3,
    TYPE_FEAR = 4,
    TYPE_STUN = 5,
    TYPE_PACIFY = 6,
    TYPE_ROOT = 7,
    TYPE_SILENCE = 8,
    TYPE_PACIFYSILENCE = 9,
    TYPE_DISARM = 10,
    TYPE_SCHOOL_INTERRUPT = 11,
    TYPE_COUNT = 14, // 12 STUN_MECHANIC, 13 FEAR_MECHANIC: the server's choice only
};

struct TypeInfo {
    const char *locType;
    int priority;
    int displayType; // 0 none, 1 alert, 2 full screen
};

constexpr TypeInfo kTypes[TYPE_COUNT] = {
    {"NONE", 0, 0},          {"POSSESS", 5, 2}, {"CONFUSE", 5, 2},          {"CHARM", 5, 2},
    {"FEAR", 5, 2},          {"STUN", 5, 2},    {"PACIFY", 3, 1},           {"ROOT", 1, 0},
    {"SILENCE", 3, 1},       {"PACIFYSILENCE", 4, 1}, {"DISARM", 3, 1},     {"SCHOOL_INTERRUPT", 2, 1},
    {"STUN_MECHANIC", 5, 2}, {"FEAR_MECHANIC", 5, 2},
};

int TypeForAura(int aura) {
    switch (aura) {
    case Offsets::SPELL_AURA_MOD_POSSESS: return TYPE_POSSESS;
    case Offsets::SPELL_AURA_MOD_CONFUSE: return TYPE_CONFUSE;
    case Offsets::SPELL_AURA_MOD_CHARM: return TYPE_CHARM;
    case Offsets::SPELL_AURA_MOD_FEAR: return TYPE_FEAR;
    case Offsets::SPELL_AURA_MOD_STUN: return TYPE_STUN;
    case Offsets::SPELL_AURA_MOD_PACIFY: return TYPE_PACIFY;
    case Offsets::SPELL_AURA_MOD_ROOT: return TYPE_ROOT;
    case Offsets::SPELL_AURA_MOD_SILENCE: return TYPE_SILENCE;
    case Offsets::SPELL_AURA_MOD_PACIFY_SILENCE: return TYPE_PACIFYSILENCE;
    case Offsets::SPELL_AURA_MOD_DISARM:
    case Offsets::SPELL_AURA_MOD_DISARM_OFFHAND:
    case Offsets::SPELL_AURA_MOD_DISARM_RANGED: return TYPE_DISARM;
    default: return TYPE_NONE;
    }
}

// 3.80.2's mechanic names (0x143cffc90), the keys of the display strings. The
// control-taking mechanics have the same IDs in 3.3.5.
const char *const kMechanicNames[] = {
    "",                    "Charm",           "Disorient",            "Disarm",      "Distract",
    "Fear",                "Death Grip/Knockback", "Root",            "Pacify",      "Silence",
    "Sleep",               "Snare",           "Stun",                 "Freeze",      "Incapacitate",
    "Bleed",               "Provoke",         "Polymorph",            "Banish",      "HW: Shield",
    "Shackle Undead",      "Mounted",         "Encounter 0",          "Turn Undead", "Horror",
    "Invulnerability",     "Interrupt",       "Daze",                 "Discovery (alchemy)",
    "Magical Immunity",    "Sap",             "Enrage",               "Wound",       "Encounter 1",
    "Encounter 2",         "Encounter 3",     "Taunt",
};
constexpr int kMechanicCount = static_cast<int>(sizeof(kMechanicNames) / sizeof(kMechanicNames[0]));

// 3.80.2's display text: the global string LOSS_OF_CONTROL_DISPLAY_<name>, the
// mechanic's name (1..36) upper-cased with every non-letter made `_`, else the
// locType; the key itself when that global is missing or empty.
void PushDisplayText(void *L, int type, int mechanic) {
    char key[96];
    const char *name = mechanic > 0 && mechanic < kMechanicCount ? kMechanicNames[mechanic] : kTypes[type].locType;
    int n = std::snprintf(key, sizeof(key), "LOSS_OF_CONTROL_DISPLAY_");
    for (const char *p = name; *p != '\0' && n < static_cast<int>(sizeof(key)) - 1; ++p)
        key[n++] = std::isalpha(static_cast<unsigned char>(*p))
                       ? static_cast<char>(std::toupper(static_cast<unsigned char>(*p)))
                       : '_';
    key[n] = '\0';
    using GetText_t = const char *(__cdecl *)(const char *name, int count, int gender);
    const char *text = reinterpret_cast<GetText_t>(Offsets::FUN_FRAMESCRIPT_GET_TEXT)(key, -1, 0);
    Game::Lua::PushString(L, text != nullptr && *text != '\0' ? text : key);
}

// ---- School lockouts (from SMSG_SPELL_COOLDOWN) -----------------------------

struct SchoolLock {
    int serial = 0;
    int schoolMask = 0;
    uint32_t startMs = 0;
    uint32_t endMs = 0;
};

std::vector<SchoolLock> g_locks;
int g_nextSerial = 1;

bool SingleSchool(int mask) { return mask != 0 && (mask & (mask - 1)) == 0; }

using PacketHandler_t = int(__cdecl *)(void *param, int msgId, uint32_t time, void *msg);
PacketHandler_t g_cooldownOriginal = nullptr;

void ReadCooldown(void *msg) {
    const uint64_t lo = Net::DataStore::ReadU32(msg);
    const uint64_t guid = lo | static_cast<uint64_t>(Net::DataStore::ReadU32(msg)) << 32;
    Net::DataStore::ReadU8(msg); // flags
    if (guid == 0 || guid != Unit::LocalPlayerGuid().value())
        return;
    int count = 0;
    uint32_t duration = 0;
    int single = 0, any = 0;
    for (; count < 512; ++count) {
        const uint32_t spellID = Net::DataStore::ReadU32(msg);
        const uint32_t ms = Net::DataStore::ReadU32(msg);
        if (Net::DataStore::Overrun(msg))
            break;
        if (count == 0)
            duration = ms;
        else if (ms != duration)
            return; // ordinary cooldowns
        uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
        if (!Spell::Lookup::CopyRecord(spellID, record))
            continue;
        const int mask = *reinterpret_cast<const int *>(record + Offsets::OFF_SPELL_SCHOOL_MASK);
        any |= mask;
        if (SingleSchool(mask))
            single |= mask;
    }
    const int schools = single != 0 ? single : any;
    if (count < 2 || duration == 0 || schools == 0)
        return;
    const uint32_t now = NowMs();
    g_locks.push_back({g_nextSerial++, schools, now, now + duration});
}

int __cdecl Cooldown_h(void *param, int msgId, uint32_t time, void *msg) {
    uint32_t &cursor = Net::DataStore::Cursor(msg);
    const uint32_t saved = cursor;
    ReadCooldown(msg);
    cursor = saved;
    return g_cooldownOriginal(param, msgId, time, msg);
}

const Game::HookAutoRegister _cooldown{Offsets::FUN_PACKET_SPELL_COOLDOWN, reinterpret_cast<void *>(&Cooldown_h),
                                       reinterpret_cast<void **>(&g_cooldownOriginal)};

// ---- The list (3.80.2's LossOfControlEvent) ---------------------------------

struct Entry {
    int type;
    int spellID;        // 0 for a school lockout
    int slot;           // the aura's slot; -1 for a school lockout
    int effect;         // the aura effect 0..2; for a school lockout, its serial
    int mechanic;
    int lockoutSchool;  // the locked school mask; 0 for an aura effect
    uint32_t endMs;     // 0 = no timer
    uint32_t durationMs;
    uint32_t auraInstanceID; // 0 = none
};

std::vector<Entry> g_list;

bool SameEntry(const Entry &a, const Entry &b) {
    return a.slot == b.slot && a.effect == b.effect && a.spellID == b.spellID &&
           a.lockoutSchool == b.lockoutSchool;
}

// 3.80.2's insert (FUN_14197ebc0): a full-screen entry goes before the first
// entry with a lower priority, one that is not full screen, or one with the
// same priority and a timer that ends before the new one's; every other entry
// goes at the back. Returns the 0-based position.
int Insert(const Entry &e) {
    const TypeInfo &t = kTypes[e.type];
    if (t.displayType == 2) {
        for (size_t i = 0; i < g_list.size(); ++i) {
            const Entry &n = g_list[i];
            const TypeInfo &nt = kTypes[n.type];
            if (nt.priority < t.priority || nt.displayType != 2 ||
                (nt.priority == t.priority && n.endMs != 0 && !Reached(n.endMs, e.endMs))) {
                g_list.insert(g_list.begin() + static_cast<std::ptrdiff_t>(i), e);
                return static_cast<int>(i);
            }
        }
    }
    g_list.push_back(e);
    return static_cast<int>(g_list.size()) - 1;
}

// The entries that hold now: live school lockouts, then every control-taking
// effect of the player's harmful auras in aura order.
void Collect(std::vector<Entry> &out) {
    const uint32_t now = NowMs();
    for (size_t i = 0; i < g_locks.size();) {
        if (Reached(now, g_locks[i].endMs)) {
            g_locks.erase(g_locks.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        const SchoolLock &lock = g_locks[i];
        out.push_back(Entry{TYPE_SCHOOL_INTERRUPT, 0, -1, lock.serial, 0, lock.schoolMask, lock.endMs,
                            lock.endMs - lock.startMs, 0});
        ++i;
    }

    const auto *player = static_cast<const uint8_t *>(Unit::LocalPlayer());
    if (player == nullptr)
        return;
    const int count = Aura::Data::SlotCount(player);
    for (int slot = 0; slot < count; ++slot) {
        if (!Aura::Data::IsSlotPopulated(player, slot))
            continue;
        const uint8_t *aura = Aura::Data::EntryAt(player, slot);
        if ((aura[Offsets::OFF_AURA_FLAGS] & Offsets::AURA_FLAG_HARMFUL) == 0)
            continue;
        const auto spellID = *reinterpret_cast<const uint32_t *>(aura + Offsets::OFF_AURA_SPELL_ID);
        uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
        if (spellID == 0 || !Spell::Lookup::CopyRecord(spellID, record))
            continue;
        const auto durationMs = *reinterpret_cast<const uint32_t *>(aura + Offsets::OFF_AURA_DURATION_MS);
        const auto expirationMs = *reinterpret_cast<const uint32_t *>(aura + Offsets::OFF_AURA_EXPIRATION_MS);
        const uint32_t endMs = durationMs != 0 ? expirationMs : 0;
        const auto *auras = reinterpret_cast<const int *>(record + Offsets::OFF_SPELL_EFFECT_APPLY_AURA_NAME);
        const auto *mechanics = reinterpret_cast<const int *>(record + Offsets::OFF_SPELL_EFFECT_MECHANIC);
        for (int effect = 0; effect < Offsets::SPELL_EFFECT_COUNT; ++effect) {
            if ((aura[Offsets::OFF_AURA_FLAGS] & (1 << effect)) == 0)
                continue;
            const int type = TypeForAura(auras[effect]);
            if (type == TYPE_NONE)
                continue;
            int mechanic = mechanics[effect];
            if (mechanic == 0)
                mechanic = *reinterpret_cast<const int *>(record + Offsets::OFF_SPELL_MECHANIC);
            out.push_back(Entry{type, static_cast<int>(spellID), slot, effect, mechanic, 0, endMs,
                                endMs != 0 ? durationMs : 0, Aura::Instance::IDForSlot(player, slot)});
        }
    }
}

// ---- LOSS_OF_CONTROL_ADDED / _UPDATE ---------------------------------------

constexpr const char kAdded[] = "LOSS_OF_CONTROL_ADDED";
constexpr const char kUpdate[] = "LOSS_OF_CONTROL_UPDATE";
const Event::Custom::AutoReserve _added{kAdded};
const Event::Custom::AutoReserve _update{kUpdate};

void FireAdded(int index0) { Event::Custom::Fire(Event::Custom::Lookup(kAdded), "%s%d", "player", index0 + 1); }

// No packet or callback marks an effect's end (a lockout timing out, an aura
// falling off), so the list is brought up to date once a frame.
void OnFrame() {
    std::vector<Entry> now;
    Collect(now);
    bool changed = false;

    for (size_t i = 0; i < g_list.size();) {
        bool live = false;
        for (const Entry &e : now)
            live = live || SameEntry(g_list[i], e);
        if (live) {
            ++i;
        } else {
            g_list.erase(g_list.begin() + static_cast<std::ptrdiff_t>(i));
            changed = true;
        }
    }

    const uint32_t tick = NowMs();
    for (const Entry &e : now) {
        size_t at = g_list.size();
        for (size_t i = 0; i < g_list.size(); ++i)
            if (SameEntry(g_list[i], e))
                at = i;

        if (at == g_list.size()) {
            // 3.80.2's add (FUN_14197eed0): not already over.
            if (e.endMs != 0 && Reached(tick, e.endMs))
                continue;
            FireAdded(Insert(e));
            changed = true;
            continue;
        }

        const Entry old = g_list[at];
        if (old.endMs == e.endMs && old.durationMs == e.durationMs && old.auraInstanceID == e.auraInstanceID)
            continue;
        // A refresh: 3.80.2 unlinks the entry and inserts it again, firing
        // ADDED only when the new end is later.
        g_list.erase(g_list.begin() + static_cast<std::ptrdiff_t>(at));
        const int index = Insert(e);
        changed = true;
        if (old.endMs != 0 && !Reached(old.endMs, e.endMs))
            FireAdded(index);
    }

    if (changed)
        Event::Custom::Fire(Event::Custom::Lookup(kUpdate), "%s", "player");
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrame};

// ---- Lua ---------------------------------------------------------------------

constexpr const char kDataUsage[] = "Usage: local event = C_LossOfControl.GetActiveLossOfControlData(index)";
constexpr const char kDataByUnitUsage[] =
    "Usage: local event = C_LossOfControl.GetActiveLossOfControlDataByUnit(unitToken, index)";
constexpr const char kCountByUnitUsage[] =
    "Usage: local count = C_LossOfControl.GetActiveLossOfControlDataCountByUnit(unitToken)";
constexpr const char kDurationUsage[] =
    "Usage: local duration = C_LossOfControl.GetActiveLossOfControlDuration(unitToken, index)";

// 3.80.2's index argument: a number 0..4294967295, less one.
bool ReadIndex(void *L, int arg, const char *usage, int &index0) {
    const double v = Game::Lua::Type(L, arg) == Game::Lua::TYPE_NUMBER ? Game::Lua::ToNumber(L, arg) : -1.0;
    if (!(v >= 0.0 && v <= 4294967295.0)) {
        Game::Lua::ArgError(L, arg, usage);
        return false;
    }
    index0 = static_cast<int>(static_cast<uint32_t>(v)) - 1;
    return true;
}

// The unit token at argument 1: true when it names the player, the one unit
// the list is for.
bool ReadUnitIsPlayer(void *L, const char *usage, bool &isPlayer) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_STRING) {
        Game::Lua::ArgError(L, 1, usage);
        return false;
    }
    const uint64_t guid = Unit::GuidForToken(Game::Lua::ToString(L, 1));
    isPlayer = guid != 0 && guid == Unit::LocalPlayerGuid().value();
    return true;
}

const Entry *At(int index0) {
    return index0 >= 0 && index0 < static_cast<int>(g_list.size()) ? &g_list[index0] : nullptr;
}

// The table 3.80.2's FUN_140d208c0 pushes.
void PushData(void *L, const Entry &e) {
    const TypeInfo &t = kTypes[e.type];
    const char *icon = e.spellID != 0 ? Spell::Lookup::IconPathForSpell(static_cast<uint32_t>(e.spellID)) : nullptr;
    Game::Lua::NewTable(L);
    Game::Lua::SetFieldString(L, "locType", t.locType);
    Game::Lua::SetFieldNumber(L, "spellID", e.spellID);
    PushDisplayText(L, e.type, e.mechanic);
    Game::Lua::SetField(L, -2, "displayText");
    Game::Lua::SetFieldString(L, "iconTexture", icon != nullptr ? icon : "");
    if (e.endMs != 0) {
        Game::Lua::SetFieldNumber(L, "startTime", (e.endMs - e.durationMs) * 0.001);
        Game::Lua::SetFieldNumber(L, "timeRemaining", Remaining(NowMs(), e.endMs) * 0.001);
        Game::Lua::SetFieldNumber(L, "duration", e.durationMs * 0.001);
    }
    Game::Lua::SetFieldNumber(L, "lockoutSchool", e.lockoutSchool);
    Game::Lua::SetFieldNumber(L, "priority", t.priority);
    Game::Lua::SetFieldNumber(L, "displayType", t.displayType);
    if (e.auraInstanceID != 0)
        Game::Lua::SetFieldNumber(L, "auraInstanceID", e.auraInstanceID);
}

int PushEntry(void *L, const Entry *e) {
    if (e == nullptr)
        Game::Lua::PushNil(L);
    else
        PushData(L, *e);
    return 1;
}

int __cdecl Script_GetActiveLossOfControlDataCount(void *L) {
    Game::Lua::PushNumber(L, static_cast<double>(g_list.size()));
    return 1;
}

int __cdecl Script_GetActiveLossOfControlDataCountByUnit(void *L) {
    bool isPlayer = false;
    if (!ReadUnitIsPlayer(L, kCountByUnitUsage, isPlayer))
        return 0;
    Game::Lua::PushNumber(L, isPlayer ? static_cast<double>(g_list.size()) : 0.0);
    return 1;
}

int __cdecl Script_GetActiveLossOfControlData(void *L) {
    int index0 = 0;
    if (!ReadIndex(L, 1, kDataUsage, index0))
        return 0;
    return PushEntry(L, At(index0));
}

int __cdecl Script_GetActiveLossOfControlDataByUnit(void *L) {
    bool isPlayer = false;
    int index0 = 0;
    if (!ReadUnitIsPlayer(L, kDataByUnitUsage, isPlayer) || !ReadIndex(L, 2, kDataByUnitUsage, index0))
        return 0;
    return PushEntry(L, isPlayer ? At(index0) : nullptr);
}

int __cdecl Script_GetActiveLossOfControlDuration(void *L) {
    bool isPlayer = false;
    int index0 = 0;
    if (!ReadUnitIsPlayer(L, kDurationUsage, isPlayer) || !ReadIndex(L, 2, kDurationUsage, index0))
        return 0;
    const Entry *e = isPlayer ? At(index0) : nullptr;
    if (e == nullptr) {
        Game::Lua::PushNil(L);
        return 1;
    }
    const uint32_t start = e->endMs != 0 ? e->endMs - e->durationMs : 0;
    Duration::Object::PushFromMs(L, start, e->endMs != 0 ? e->endMs : 0);
    return 1;
}

// ---- Which spells an effect blocks ------------------------------------------

template <typename T>
T Field(const uint8_t *record, uintptr_t offset) {
    return *reinterpret_cast<const T *>(record + offset);
}

// Whether the spell would end the effect (Spell_C_Cancels*).
bool Cancels(uintptr_t check, void *player, const uint8_t *record) {
    using Cancels_t = bool(__cdecl *)(const void *unit, const void *spell, int *reason);
    return reinterpret_cast<Cancels_t>(check)(player, record, nullptr);
}

// A stun, fear or confuse lets a spell with its allow bit through.
bool AllowedWhile(const uint8_t *record, uint32_t ex5Bit) {
    return (Field<uint32_t>(record, Offsets::OFF_SPELL_ATTRIBUTES_EX5) & ex5Bit) != 0 ||
           (Field<uint32_t>(record, Offsets::OFF_SPELL_ATTRIBUTES_EX7) &
            Offsets::SPELL_ATTR7_NO_CLIENT_FAIL_WHILE_CONTROLLED) != 0;
}

bool Blocks(const Entry &e, const uint8_t *record, void *player) {
    const int prevention = Field<int>(record, Offsets::OFF_SPELL_PREVENTION_TYPE);
    switch (e.type) {
    case TYPE_SCHOOL_INTERRUPT:
        return (e.lockoutSchool & Field<int>(record, Offsets::OFF_SPELL_SCHOOL_MASK)) != 0;
    case TYPE_STUN:
        return !AllowedWhile(record, Offsets::SPELL_ATTR5_ALLOW_WHILE_STUNNED) &&
               !Cancels(Offsets::FUN_SPELL_CANCELS_STUN, player, record);
    case TYPE_FEAR:
        return !AllowedWhile(record, Offsets::SPELL_ATTR5_ALLOW_WHILE_FLEEING) &&
               !Cancels(Offsets::FUN_SPELL_CANCELS_FEAR, player, record);
    case TYPE_CONFUSE:
        return !AllowedWhile(record, Offsets::SPELL_ATTR5_ALLOW_WHILE_CONFUSED) &&
               !Cancels(Offsets::FUN_SPELL_CANCELS_CONFUSE, player, record);
    case TYPE_CHARM:
    case TYPE_POSSESS:
        return !Cancels(Offsets::FUN_SPELL_CANCELS_CHARM, player, record);
    case TYPE_SILENCE:
    case TYPE_PACIFY:
    case TYPE_PACIFYSILENCE:
        if (e.type != TYPE_PACIFY && prevention == Offsets::SPELL_PREVENTION_TYPE_SILENCE)
            return !Cancels(Offsets::FUN_SPELL_CANCELS_SILENCE, player, record);
        if (e.type != TYPE_SILENCE && prevention == Offsets::SPELL_PREVENTION_TYPE_PACIFY)
            return !Cancels(Offsets::FUN_SPELL_CANCELS_PACIFY, player, record);
        return false;
    default:
        return false;
    }
}

// Constants.LossOfControlConsts (3.80.2: FUN_140d215f0).
const Game::Lua::EnumIntegerEntry kConsts[] = {{"LOSS_OF_CONTROL_ACTIVE_INDEX", 1}};

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_LossOfControl", "GetActiveLossOfControlDataCount",
                                     &Script_GetActiveLossOfControlDataCount);
    Game::Lua::RegisterTableFunction("C_LossOfControl", "GetActiveLossOfControlDataCountByUnit",
                                     &Script_GetActiveLossOfControlDataCountByUnit);
    Game::Lua::RegisterTableFunction("C_LossOfControl", "GetActiveLossOfControlData",
                                     &Script_GetActiveLossOfControlData);
    Game::Lua::RegisterTableFunction("C_LossOfControl", "GetActiveLossOfControlDataByUnit",
                                     &Script_GetActiveLossOfControlDataByUnit);
    Game::Lua::RegisterTableFunction("C_LossOfControl", "GetActiveLossOfControlDuration",
                                     &Script_GetActiveLossOfControlDuration);
    Game::Lua::RegisterIntegerEnum("Constants", "LossOfControlConsts", kConsts, 1);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

bool LockoutForSpell(int spellID, uint32_t *startMs, uint32_t *endMs) {
    uint8_t record[Offsets::SPELL_DBC_RECORD_SIZE];
    void *player = Unit::LocalPlayer();
    if (spellID <= 0 || player == nullptr || !Spell::Lookup::CopyRecord(static_cast<uint32_t>(spellID), record))
        return false;
    const uint32_t now = NowMs();
    bool found = false;
    for (const Entry &e : g_list) {
        if (e.endMs != 0 && Reached(now, e.endMs))
            continue;
        if (!Blocks(e, record, player))
            continue;
        if (e.endMs == 0) {
            *startMs = now;
            *endMs = now;
            return true;
        }
        if (!found || !Reached(*endMs, e.endMs)) {
            *startMs = e.endMs - e.durationMs;
            *endMs = e.endMs;
            found = true;
        }
    }
    return found;
}

} // namespace LossOfControl

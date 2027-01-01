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

// The 3.80.2 ScrollingMessageFrame message methods: `BackFillMessage`,
// `RemoveMessagesByPredicate`, `TransformMessages` and `AdjustMessageColors`.
//
// 3.80.2's frame is a Lua mixin (Blizzard_SharedXML/ScrollingMessageFrame.lua)
// over a CircularBuffer of entries. Each entry is AddMessage's arguments: the
// text, r, g, b, then every value after b. The predicate, transform and colour
// functions get those values back. 3.3.5's frame is the C
// CSimpleMessageScrollFrame (Offsets.h, OFF_SMF_*): a ring of records that keep
// the text, the colour, and three integers AddMessage reads from its arguments
// (typeID, accessID, extraData).
//
// So AddMessage is registered again over the engine's. It reads its arguments
// as Script_AddMessage (0x00972F20) reads them, calls the engine's AddMessage
// (FUN_SMF_ADD_MESSAGE) with them, and then keeps every value after b beside
// the record it wrote. Its shape and the record are unchanged, so stock
// FrameXML, GetMessageInfo and UpdateColorByID see what they always saw.
//
// The values live in a registry table (kStoreKey), keyed by the frame's Lua
// table, then by record + 1. A record's values follow it when records move.
// The engine moves records in one place, RemoveLinesByAccessID, so
// RemoveMessagesByAccessID is registered again too: it moves the values as
// the engine is about to move the records, then calls the engine. The engine
// writes a record in one place, AddMessage, and only Script_AddMessage calls
// it. Every record a frame shows was written through one of these methods,
// so its values are current. Values left behind by Clear or SetMaxLines
// belong to records no message reaches until a write replaces them.
//
// The walks go in ring order, oldest first. Each one notes the ring before it
// calls Lua, and stops when a callback has added, removed or cleared messages
// or set the line limit: the records it holds by number have then moved, or
// been freed.

#include "Game.h"
#include "Offsets.h"
#include "scrollingmessageframe/Methods.h"
#include "storm/Memory.h"
#include "ui/FrameObject.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <numeric>
#include <vector>

namespace ScrollingMessageFrame::Messages {

namespace {

constexpr const char *kStoreKey = "WrathClassicAPI.ScrollingMessageFrame.values";
constexpr int kFirstExtra = 6; // self, text, r, g, b, then the values kept with the message

using AddMessage_t = void(__fastcall *)(void *smf, void *, const char *text, const uint32_t *color, int typeID,
                                        int addToTop, int accessID, int extraData);
using ScrollMessages_t = void(__fastcall *)(void *smf, void *, int scroll);
using Clear_t = void(__fastcall *)(void *smf, void *);
using RemoveLines_t = void(__fastcall *)(void *smf, void *, int accessID);
using SetColor_t = void(__fastcall *)(uint32_t *color, void *, float a, float r, float g, float b);

template <typename T> T &At(void *object, uintptr_t offset) {
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

void *Self(void *L) { return UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SMF_OBJECT_TYPE)); }

int &Count(void *smf) { return At<int>(smf, Offsets::OFF_SMF_NUM_MESSAGES); }
int Max(void *smf) { return At<int>(smf, Offsets::OFF_SMF_MAX_MESSAGES); }
int &Newest(void *smf) { return At<int>(smf, Offsets::OFF_SMF_CURRENT_LINE); }
int &Scroll(void *smf) { return At<int>(smf, Offsets::OFF_SMF_CURRENT_SCROLL); }
uint8_t *Records(void *smf) { return At<uint8_t *>(smf, Offsets::OFF_SMF_LINES); }
uint8_t *Record(void *smf, int record) { return Records(smf) + record * Offsets::SMF_LINE_STRIDE; }
template <typename T> T &Field(void *smf, int record, uintptr_t offset) { return At<T>(Record(smf, record), offset); }

// The record of message `index`, 1 the oldest.
int RecordOf(void *smf, int index) {
    const int record = Newest(smf) - Count(smf) + index;
    return record < 0 ? record + Max(smf) : record;
}

// The lines between the newest message and the bottom line, in ring order.
int ScrollOffset(void *smf) {
    if (Newest(smf) < 0)
        return 0;
    const int offset = Newest(smf) - Scroll(smf);
    return offset < 0 ? offset + Max(smf) : offset;
}

void Layout(void *smf, int scroll) {
    reinterpret_cast<ScrollMessages_t>(Offsets::FUN_SMF_SCROLL_MESSAGES)(smf, nullptr, scroll);
}

// What a Lua callback can change under a walk: the record array (SetMaxLines
// makes a new one), the limit, the count and the newest record.
struct Ring {
    const uint8_t *records;
    int max;
    int count;
    int newest;
};

Ring RingOf(void *smf) { return {Records(smf), Max(smf), Count(smf), Newest(smf)}; }

bool SameRing(const Ring &a, const Ring &b) {
    return a.records == b.records && a.max == b.max && a.count == b.count && a.newest == b.newest;
}

// ---- The values kept with each record --------------------------------------

// Pushes the record table of the frame whose Lua table is at stack slot 1, or
// nil when it has none and `create` is false.
void PushFrameValues(void *L, bool create) {
    using namespace Game::Lua;
    GetField(L, REGISTRY_INDEX, kStoreKey); // [store]
    if (Type(L, -1) != TYPE_TABLE) {
        SetTop(L, -2);
        if (!create) {
            PushNil(L);
            return;
        }
        NewTable(L);
        PushValue(L, -1);
        SetField(L, REGISTRY_INDEX, kStoreKey);
    }
    PushValue(L, 1);
    RawGet(L, -2); // [store, records]
    if (Type(L, -1) != TYPE_TABLE && create) {
        SetTop(L, -2);
        NewTable(L);
        PushValue(L, 1);
        PushValue(L, -2);
        RawSet(L, -4); // store[self] = records
    }
    Remove(L, -2); // [records]
}

// The `n` of the value table at absolute stack slot `values`.
int ValueCount(void *L, int values) {
    using namespace Game::Lua;
    GetField(L, values, "n");
    const int n = static_cast<int>(ToNumber(L, -1));
    SetTop(L, -2);
    return n;
}

// Keeps stack slots first..top as the values of `record`. The record's table
// is refilled in place, so a full ring makes no garbage.
void StoreValues(void *L, int record, int first, int top) {
    using namespace Game::Lua;
    const int count = top >= first ? top - first + 1 : 0;
    PushFrameValues(L, count > 0); // [records]
    const int records = GetTop(L);
    if (Type(L, records) != TYPE_TABLE) {
        SetTop(L, records - 1);
        return;
    }
    RawGetI(L, records, record + 1); // [records, values]
    if (Type(L, -1) != TYPE_TABLE) {
        SetTop(L, records);
        if (count == 0) {
            SetTop(L, records - 1);
            return;
        }
        CreateTable(L, count, 1);
        PushValue(L, -1);
        RawSetI(L, records, record + 1);
    }
    const int values = GetTop(L);
    const int was = ValueCount(L, values);
    for (int i = 1; i <= count; ++i) {
        PushValue(L, first - 1 + i);
        RawSetI(L, values, i);
    }
    for (int i = count + 1; i <= was; ++i) {
        PushNil(L);
        RawSetI(L, values, i);
    }
    PushNumber(L, count);
    SetField(L, values, "n");
    SetTop(L, records - 1);
}

// Turns records 0..span-1 so that record i holds what record (i + by) % span
// held: the records as whole values (each text keeps one owner), their kept
// values, the newest and scroll records, and the record each shown line points
// at. Each cycle of the rotation moves every value table once, so a call makes
// no garbage.
void Rotate(void *L, void *smf, int span, int by) {
    using namespace Game::Lua;
    struct RecordBytes {
        uint8_t bytes[Offsets::SMF_LINE_STRIDE];
    };
    if (span <= 1)
        return;
    by %= span;
    if (by == 0)
        return;
    auto *records = reinterpret_cast<RecordBytes *>(Records(smf));
    std::rotate(records, records + by, records + span);
    auto moved = [span, by](int record) { return record >= 0 && record < span ? (record - by + span) % span : record; };
    Newest(smf) = moved(Newest(smf));
    Scroll(smf) = moved(Scroll(smf));
    auto *nodes = At<uint8_t *>(smf, Offsets::OFF_SMF_DISPLAY_NODES);
    const int shown = At<int>(smf, Offsets::OFF_SMF_NUM_DISPLAYED);
    for (int i = 0; i < shown; ++i) {
        auto &line = At<RecordBytes *>(nodes + i * Offsets::SMF_DISPLAY_NODE_STRIDE, Offsets::OFF_SMF_DISPLAY_NODE_LINE);
        if (line != nullptr)
            line = records + moved(static_cast<int>(line - records));
    }

    PushFrameValues(L, false);
    const int table = GetTop(L);
    if (Type(L, table) == TYPE_TABLE) {
        const int cycles = std::gcd(span, by);
        for (int start = 0; start < cycles; ++start) {
            RawGetI(L, table, start + 1); // the cycle's first table, until its record comes round
            int i = start;
            for (int next = (i + by) % span; next != start; next = (i + by) % span) {
                RawGetI(L, table, next + 1);
                RawSetI(L, table, i + 1);
                i = next;
            }
            RawSetI(L, table, i + 1);
        }
    }
    SetTop(L, table - 1);
}

// Turns the ring so that its oldest message is record 0 and the rest follow in
// order: the layout the engine keeps for a ring that is not full.
void MakeOldestFirst(void *L, void *smf) {
    const int oldest = RecordOf(smf, 1);
    if (Count(smf) > 0 && oldest != 0)
        Rotate(L, smf, Max(smf), oldest);
}

// ---- Reading and writing records ---------------------------------------------

// A colour channel as FrameScript_GetColorNoAlpha (0x0061BE50) reads it:
// clamped to 0..1, NaN to 1.
float Channel(double value) {
    if (value < 0.0)
        return 0.0f;
    return value < 1.0 ? static_cast<float>(value) : 1.0f;
}

uint32_t MakeColor(float r, float g, float b) {
    uint32_t color = 0;
    reinterpret_cast<SetColor_t>(Offsets::FUN_CIMVECTOR_SET)(&color, nullptr, 1.0f, r, g, b);
    return color;
}

uint32_t FontColor(void *smf) {
    return At<uint32_t>(At<void *>(smf, Offsets::OFF_SMF_FONT), Offsets::OFF_SMF_FONT_COLOR);
}

bool HasColor(void *L, int r) {
    using namespace Game::Lua;
    return IsNumber(L, r) && IsNumber(L, r + 1) && IsNumber(L, r + 2);
}

// The colour at stack slots r..r+2 when all three are numbers, else the
// frame's text colour, as AddMessage takes it.
uint32_t ColorAt(void *L, void *smf, int r) {
    using namespace Game::Lua;
    if (!HasColor(L, r))
        return FontColor(smf);
    return MakeColor(Channel(ToNumber(L, r)), Channel(ToNumber(L, r + 1)), Channel(ToNumber(L, r + 2)));
}

// The number at `slot` truncated (__ftol), 0 when it is not a number.
int IntAt(void *L, int slot) {
    using namespace Game::Lua;
    return IsNumber(L, slot) ? static_cast<int>(ToNumber(L, slot)) : 0;
}

// Script_AddMessage's reading of its arguments after the text (0x00972FAC..
// 0x0097313F). With r, g and b all numbers: the colour, then typeID, a
// boolean backFill, accessID and extraData. Otherwise the frame's text colour,
// and the four from r's slot on.
struct MessageArgs {
    uint32_t color;
    int typeID;
    int addToTop;
    int accessID;
    int extraData;
};

MessageArgs ReadMessageArgs(void *L, void *smf) {
    using namespace Game::Lua;
    MessageArgs args{};
    const int first = HasColor(L, 3) ? 6 : 3;
    args.color = ColorAt(L, smf, 3);
    args.typeID = IntAt(L, first);
    args.addToTop = Type(L, first + 1) == TYPE_BOOLEAN ? ToBoolean(L, first + 1) : 0;
    args.accessID = IntAt(L, first + 2);
    args.extraData = IntAt(L, first + 3);
    return args;
}

// A Storm copy of `text`, as the ring frees its texts with SMemFree.
char *CopyText(const char *text) {
    const size_t bytes = std::strlen(text) + 1;
    auto *copy = static_cast<char *>(Storm::Alloc(bytes, __FILE__, __LINE__));
    if (copy != nullptr)
        std::memcpy(copy, text, bytes);
    return copy;
}

// Writes `record` as the engine's AddMessage writes a new message: the text
// (taking ownership of `text`), the colour and the three ids, shown, and the
// frame's display and fade times.
void WriteRecord(void *smf, int record, char *text, const MessageArgs &args) {
    char *&stored = Field<char *>(smf, record, Offsets::OFF_SMF_LINE_TEXT);
    if (stored != nullptr)
        Storm::Free(stored, __FILE__, __LINE__);
    stored = text;
    Field<uint32_t>(smf, record, Offsets::OFF_SMF_LINE_COLOR) = args.color;
    Field<int>(smf, record, Offsets::OFF_SMF_LINE_VISIBLE) = 1;
    Field<float>(smf, record, Offsets::OFF_SMF_LINE_TIME_LEFT) = At<float>(smf, Offsets::OFF_SMF_TIME_VISIBLE);
    Field<float>(smf, record, Offsets::OFF_SMF_LINE_FADE_LEFT) = At<float>(smf, Offsets::OFF_SMF_FADE_DURATION);
    Field<int>(smf, record, Offsets::OFF_SMF_LINE_TYPE_ID) = args.typeID;
    Field<int>(smf, record, Offsets::OFF_SMF_LINE_ACCESS_ID) = args.accessID;
    Field<int>(smf, record, Offsets::OFF_SMF_LINE_EXTRA_DATA) = args.extraData;
}

// Pushes a record's values for a callback — its text, r, g, b (each byte /
// 255), then the values kept with it — for the frame whose Lua table is at
// stack slot 1, and returns how many.
int PushMessage(void *L, void *smf, int record) {
    using namespace Game::Lua;
    const uint32_t color = Field<uint32_t>(smf, record, Offsets::OFF_SMF_LINE_COLOR);
    PushFrameValues(L, false);
    const int records = GetTop(L);
    int n = 0;
    if (Type(L, records) == TYPE_TABLE) {
        RawGetI(L, records, record + 1);
        Replace(L, records);
        if (Type(L, records) == TYPE_TABLE)
            n = ValueCount(L, records);
    }
    CheckStack(L, 4 + n);
    PushString(L, Field<const char *>(smf, record, Offsets::OFF_SMF_LINE_TEXT));
    PushNumber(L, ((color >> 16) & 0xFF) / 255.0);
    PushNumber(L, ((color >> 8) & 0xFF) / 255.0);
    PushNumber(L, (color & 0xFF) / 255.0);
    for (int i = 1; i <= n; ++i)
        RawGetI(L, records, i);
    Remove(L, records);
    return 4 + n;
}

// ---- The methods ---------------------------------------------------------------

// The record the engine's AddMessage (0x0096A9F0) writes next: after the
// newest, or with addToTop the one before the oldest, once it has counted the
// new message (in a full ring, the oldest itself).
int NextRecord(void *smf, bool addToTop) {
    const int max = Max(smf);
    const int newest = Newest(smf);
    if (!addToTop)
        return (newest + 1) % max;
    const int count = Count(smf) < max ? Count(smf) + 1 : Count(smf);
    const int record = (newest == -1 ? 0 : newest) - count + 1;
    return record < 0 ? record + max : record;
}

// `AddMessage(text, [r, g, b,] typeID, backFill, accessID, extraData)`: the
// engine's, reading its arguments as Script_AddMessage does, and keeping the
// values after b with the record it writes. The values go in first: the
// engine's layout can run OnMessageScrollChanged, whose handler may add a
// message of its own.
int __cdecl Script_AddMessage(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    if (!IsString(L, 2)) {
        Error(L, "Usage: %s:AddMessage(\"text\", [r, g, b,] typeID, backFill, accessID, extraData)",
              UI::FrameObject::DisplayName(smf));
        return 0;
    }
    const char *text = ToString(L, 2);
    if (text == nullptr || *text == '\0')
        return 0;
    const int top = GetTop(L);
    const MessageArgs args = ReadMessageArgs(L, smf);
    if (Max(smf) > 0)
        StoreValues(L, NextRecord(smf, args.addToTop != 0), kFirstExtra, top);
    reinterpret_cast<AddMessage_t>(Offsets::FUN_SMF_ADD_MESSAGE)(smf, nullptr, text, &args.color, args.typeID,
                                                                 args.addToTop, args.accessID, args.extraData);
    return 0;
}

// `RemoveMessagesByAccessID(accessID)`: the engine's. Before the engine
// compacts the records, the kept values move as its loop will move the
// records (0x0096A510): forward in ring order from the oldest, each kept
// record to the first slot a removed one left.
int __cdecl Script_RemoveMessagesByAccessID(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    if (!IsNumber(L, 2)) {
        Error(L, "Usage: %s:RemoveMessagesByAccessID(accessID)", UI::FrameObject::DisplayName(smf));
        return 0;
    }
    const int accessID = ToInteger(L, 2);
    const int max = Max(smf);
    const int count = Count(smf);
    PushFrameValues(L, false);
    const int table = GetTop(L);
    if (Type(L, table) == TYPE_TABLE && max > 0) {
        int src = RecordOf(smf, 1);
        int dst = src;
        for (int i = 0; i < count; ++i) {
            if (Field<int>(smf, src, Offsets::OFF_SMF_LINE_ACCESS_ID) != accessID) {
                if (src != dst) {
                    RawGetI(L, table, src + 1);
                    RawSetI(L, table, dst + 1);
                    PushNil(L);
                    RawSetI(L, table, src + 1);
                }
                dst = (dst + 1) % max;
            } else {
                PushNil(L);
                RawSetI(L, table, src + 1);
            }
            src = (src + 1) % max;
        }
    }
    SetTop(L, table - 1);
    reinterpret_cast<RemoveLines_t>(Offsets::FUN_SMF_REMOVE_LINES_BY_ACCESS_ID)(smf, nullptr, accessID);
    return 0;
}

// `BackFillMessage(text, ...)`, 3.80.2's: the message becomes the OLDEST. It
// takes AddMessage's arguments. 3.80.2 drops it when the frame is full
// (CircularBuffer:PushBack, "Won't overwrite front"); the engine's own
// backFill writes over the oldest there instead, and in a ring that is not
// full writes the record before record 0, which leaves the ring where
// ScrollToTop and UpdateColorByID do not look. So the ring is turned oldest
// first, every record moves up one, and the new one is written in record 0.
//
// The lines are laid out again only when they reach the oldest message (the
// engine's top flag), because only then can the new one show. Otherwise each
// line keeps its text, and the record it points at moved with it.
int __cdecl Script_BackFillMessage(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    if (!IsString(L, 2)) {
        Error(L, "Usage: %s:BackFillMessage(\"text\", [r, g, b,] ...)", UI::FrameObject::DisplayName(smf));
        return 0;
    }
    const char *text = ToString(L, 2);
    if (text == nullptr || *text == '\0')
        return 0;
    const int top = GetTop(L);
    int &count = Count(smf);
    if (Max(smf) <= 0 || count >= Max(smf))
        return 0;
    const MessageArgs args = ReadMessageArgs(L, smf);
    char *copy = CopyText(text);
    if (copy == nullptr)
        return 0;

    const bool wasEmpty = count == 0;
    MakeOldestFirst(L, smf);
    Rotate(L, smf, count + 1, count);
    WriteRecord(smf, 0, copy, args);
    StoreValues(L, 0, kFirstExtra, top);
    ++count;
    Newest(smf) = count - 1;
    if (wasEmpty)
        Layout(smf, Newest(smf));
    else if (At<int>(smf, Offsets::OFF_SMF_AT_TOP) != 0)
        Layout(smf, Scroll(smf));
    return 0;
}

// `RemoveMessagesByPredicate(predicate)`, 3.80.2's: predicate(text, r, g, b,
// ...) for every message, oldest first, then the messages it returned true
// for are removed and the rest keep their order. As 3.80.2's safesecurecall,
// a predicate that errors keeps its message and the error goes to the error
// handler. The frame keeps its scroll offset, clamped to the oldest message.
int __cdecl Script_RemoveMessagesByPredicate(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    if (Type(L, 2) != TYPE_FUNCTION) {
        Error(L, "Usage: %s:RemoveMessagesByPredicate(predicate)", UI::FrameObject::DisplayName(smf));
        return 0;
    }
    const int count = Count(smf);
    if (count <= 0)
        return 0;
    const int top = GetTop(L);
    const int errfunc = PushErrorHandler(L);
    const int base = GetTop(L);
    const Ring ring = RingOf(smf);
    std::vector<uint8_t> remove(static_cast<size_t>(count), 0);
    int kept = count;
    for (int i = 0; i < count; ++i) {
        CheckStack(L, 2);
        PushValue(L, 2);
        const int args = PushMessage(L, smf, RecordOf(smf, i + 1));
        if (PCall(L, args, 1, errfunc) == 0 && ToBoolean(L, -1) != 0) {
            remove[static_cast<size_t>(i)] = 1;
            --kept;
        }
        SetTop(L, base);
        if (!SameRing(RingOf(smf), ring)) {
            SetTop(L, top);
            return 0;
        }
    }
    SetTop(L, top);
    if (kept == count)
        return 0;
    if (kept == 0) {
        reinterpret_cast<Clear_t>(Offsets::FUN_SMF_CLEAR)(smf, nullptr);
        return 0;
    }

    // RemoveLinesByAccessID's compaction, from record 0 once the oldest is there.
    const int offset = ScrollOffset(smf);
    MakeOldestFirst(L, smf);
    PushFrameValues(L, false);
    const int table = GetTop(L);
    const bool values = Type(L, table) == TYPE_TABLE;
    int dst = 0;
    for (int src = 0; src < count; ++src) {
        if (remove[static_cast<size_t>(src)] != 0) {
            if (values) {
                PushNil(L);
                RawSetI(L, table, src + 1);
            }
            continue;
        }
        if (src != dst) {
            char *&landedOn = Field<char *>(smf, dst, Offsets::OFF_SMF_LINE_TEXT);
            if (landedOn != nullptr)
                Storm::Free(landedOn, __FILE__, __LINE__);
            std::memcpy(Record(smf, dst), Record(smf, src), Offsets::SMF_LINE_STRIDE);
            Field<char *>(smf, src, Offsets::OFF_SMF_LINE_TEXT) = nullptr;
            if (values) {
                RawGetI(L, table, src + 1);
                RawSetI(L, table, dst + 1);
                PushNil(L);
                RawSetI(L, table, src + 1);
            }
        }
        ++dst;
    }
    SetTop(L, top);
    Count(smf) = kept;
    Newest(smf) = kept - 1;
    Scroll(smf) = Newest(smf) - std::min(offset, kept - 1);
    Layout(smf, Scroll(smf));
    return 0;
}

// `TransformMessages(predicate, transformFunction)`, 3.80.2's: for each
// message, oldest first, predicate(text, r, g, b, ...); for each one it
// returns true for, transformFunction(text, r, g, b, ...), and the message
// becomes what that returns, in the same order. 3.80.2 packs the returns into
// a new entry, so the message also shows at full alpha and fades again from
// the start.
//
// The record is written in place as AddMessage writes a new one. The colour
// is r, g and b when all three are numbers, else the frame's text colour. The
// ids UpdateColorByID, RemoveMessagesByAccessID and GetMessageInfo use come
// from the values after b, where AddMessage reads them with a colour given:
// typeID the 1st, accessID the 3rd, extraData the 4th. A text that is not a
// string or a number is an empty line (3.80.2's nil message shows as one).
//
// Both functions run as under 3.80.2's safesecurecall: an error goes to the
// error handler and keeps the message as it was.
int __cdecl Script_TransformMessages(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    if (Type(L, 2) != TYPE_FUNCTION || Type(L, 3) != TYPE_FUNCTION) {
        Error(L, "Usage: %s:TransformMessages(predicate, transformFunction)", UI::FrameObject::DisplayName(smf));
        return 0;
    }
    const int count = Count(smf);
    if (count <= 0)
        return 0;
    const int top = GetTop(L);
    const int errfunc = PushErrorHandler(L);
    const int base = GetTop(L);
    const Ring ring = RingOf(smf);
    bool changed = false;
    for (int i = 1; i <= count; ++i) {
        const int record = RecordOf(smf, i);
        CheckStack(L, 2);
        PushValue(L, 2);
        const bool selected = PCall(L, PushMessage(L, smf, record), 1, errfunc) == 0 && ToBoolean(L, -1) != 0;
        SetTop(L, base);
        if (!SameRing(RingOf(smf), ring))
            break;
        if (!selected)
            continue;
        CheckStack(L, 2);
        PushValue(L, 3);
        const bool transformed = PCall(L, PushMessage(L, smf, record), MULTRET, errfunc) == 0;
        if (!SameRing(RingOf(smf), ring))
            break;
        if (transformed) {
            // text, r, g, b at base+1..base+4, nil where fewer came back. A
            // call for all results leaves no free slot, so room is made for the
            // padding and StoreValues' pushes.
            const int results = GetTop(L);
            CheckStack(L, 8);
            if (results < base + 4)
                SetTop(L, base + 4);
            const int text = base + 1;
            char *copy = CopyText(IsString(L, text) ? ToString(L, text) : "");
            if (copy != nullptr) {
                MessageArgs args{};
                args.color = ColorAt(L, smf, text + 1);
                args.typeID = IntAt(L, text + 4);
                args.accessID = IntAt(L, text + 6);
                args.extraData = IntAt(L, text + 7);
                WriteRecord(smf, record, copy, args);
                StoreValues(L, record, text + 4, results);
                changed = true;
            }
        }
        SetTop(L, base);
    }
    SetTop(L, top);
    if (changed)
        Layout(smf, Scroll(smf));
    return 0;
}

// `AdjustMessageColors(transformFunction)`, 3.80.2's: transformFunction(text,
// r, g, b, ...) for every message, oldest first. When it returns true and then
// at least one number among r, g and b, the message takes that colour; a
// channel that is not a number takes the frame's text colour's, as 3.80.2
// draws an entry's missing channel. The fade state stays. 3.80.2 calls the
// function directly, so an error reaches the caller, after the lines show the
// colours changed before it.
int __cdecl Script_AdjustMessageColors(void *L) {
    using namespace Game::Lua;
    void *smf = Self(L);
    if (smf == nullptr)
        return 0;
    if (Type(L, 2) != TYPE_FUNCTION) {
        Error(L, "Usage: %s:AdjustMessageColors(transformFunction)", UI::FrameObject::DisplayName(smf));
        return 0;
    }
    const int count = Count(smf);
    if (count <= 0)
        return 0;
    const int top = GetTop(L);
    const Ring ring = RingOf(smf);
    bool changed = false;
    for (int i = 1; i <= count; ++i) {
        const int record = RecordOf(smf, i);
        CheckStack(L, 2);
        PushValue(L, 2);
        if (PCall(L, PushMessage(L, smf, record), 4, 0) != 0) {
            if (changed && SameRing(RingOf(smf), ring))
                Layout(smf, Scroll(smf));
            RawError(L);
            return 0;
        }
        if (!SameRing(RingOf(smf), ring)) {
            SetTop(L, top);
            break;
        }
        const int change = top + 1;
        const bool anyNumber = Type(L, change + 1) == TYPE_NUMBER || Type(L, change + 2) == TYPE_NUMBER ||
                               Type(L, change + 3) == TYPE_NUMBER;
        if (ToBoolean(L, change) != 0 && anyNumber) {
            uint32_t &color = Field<uint32_t>(smf, record, Offsets::OFF_SMF_LINE_COLOR);
            const uint32_t font = FontColor(smf);
            auto channel = [&](int slot, int shift) {
                return Type(L, slot) == TYPE_NUMBER ? Channel(ToNumber(L, slot))
                                                    : static_cast<float>((font >> shift) & 0xFF) / 255.0f;
            };
            const uint32_t rgb = MakeColor(channel(change + 1, 16), channel(change + 2, 8), channel(change + 3, 0));
            color = (color & 0xFF000000u) | (rgb & 0x00FFFFFFu);
            changed = true;
        }
        SetTop(L, top);
    }
    if (changed)
        Layout(smf, Scroll(smf));
    return 0;
}

const Frame::Methods::Entry kMethods[] = {
    {"AddMessage", &Script_AddMessage},
    {"RemoveMessagesByAccessID", &Script_RemoveMessagesByAccessID},
    {"BackFillMessage", &Script_BackFillMessage},
    {"RemoveMessagesByPredicate", &Script_RemoveMessagesByPredicate},
    {"TransformMessages", &Script_TransformMessages},
    {"AdjustMessageColors", &Script_AdjustMessageColors},
};

const ScrollingMessageFrame::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

} // namespace

} // namespace ScrollingMessageFrame::Messages

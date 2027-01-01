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

// `UNIT_TARGETABLE_CHANGED(unitTarget)` — as the 3.80.2 client fires it.
// Ported from ClassicAPI's src/unit/Targetable.cpp.
//
// 3.80.2's unit-flags handler (0x14149A080) acts when UNIT_FLAG_NOT_SELECTABLE
// flips. When the bit is gained it first drops the unit as the target (and
// the focus, the last target, the soft targets). Then, either way, it queues
// the event (0x140EBCBC0): one pending entry per unit, fired at the frame's
// event drain once per token the unit has then, payload the token.
//
// 3.3.5's CGUnit_C::OnFlagChanged (FUN_UNIT_ON_FLAG_CHANGED) already drops
// the target when the bit sets, and 3.3.5 has the same queue
// (FUN_SCRIPT_SEND_UNIQUE_UNIT_SIGNAL). So a post-hook there queues the event
// when the bit flips. 3.80.2's second source, a UNIT_FIELD_FLAGS_2 bit on a
// hostile unit, has no 3.3.5 meaning.

#include "Game.h"
#include "Offsets.h"
#include "event/Custom.h"
#include "object/Object.h"
#include "unit/Resolve.h"

#include <cstdint>

namespace Unit::Targetable {

namespace {

constexpr const char *kName = "UNIT_TARGETABLE_CHANGED";
const Event::Custom::AutoReserve _reserve{kName};

using OnFlagChanged_t = void(__fastcall *)(void *unit, void *edx, uint32_t oldFlags);
OnFlagChanged_t g_original = nullptr;

void __fastcall OnFlagChanged_h(void *unit, void *edx, uint32_t oldFlags) {
    g_original(unit, edx, oldFlags);
    const uint8_t *fields = Unit::Descriptor(unit);
    if (fields == nullptr)
        return;
    const uint32_t flags = Object::Read<uint32_t>(fields, Offsets::OFF_UNIT_FIELD_FLAGS);
    if (((flags ^ oldFlags) & Offsets::UNIT_FLAG_NOT_SELECTABLE) == 0)
        return;
    const int eventID = Event::Custom::Lookup(kName);
    if (eventID < 0)
        return;
    const uint64_t guid = Object::Guid(unit);
    using SendUniqueUnitSignal_t = void(__cdecl *)(const uint64_t *guid, int eventID);
    reinterpret_cast<SendUniqueUnitSignal_t>(Offsets::FUN_SCRIPT_SEND_UNIQUE_UNIT_SIGNAL)(&guid, eventID);
}

const Game::HookAutoRegister _hook{Offsets::FUN_UNIT_ON_FLAG_CHANGED, reinterpret_cast<void *>(&OnFlagChanged_h),
                                   reinterpret_cast<void **>(&g_original)};

} // namespace

} // namespace Unit::Targetable

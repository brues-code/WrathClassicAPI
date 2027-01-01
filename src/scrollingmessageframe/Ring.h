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

#pragma once

#include "Offsets.h"
#include "ui/FrameObject.h"

#include <cstdint>

// The message ring of a CSimpleMessageScrollFrame (Offsets.h, OFF_SMF_*): `max`
// records, the newest at Newest() (-1 when empty), the oldest Count() - 1
// records before it, wrapping at Max(); Scroll() is the record in the bottom
// line. Record indices count from 0; message indices, as Lua gives them, from
// 1 at the oldest.
namespace ScrollingMessageFrame::Ring {

template <typename T> T &At(void *object, uintptr_t offset) {
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

// The ScrollingMessageFrame at stack slot 1, else null after the engine's own
// errors.
inline void *Self(void *L) {
    return UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SMF_OBJECT_TYPE));
}

inline int &Count(void *smf) { return At<int>(smf, Offsets::OFF_SMF_NUM_MESSAGES); }
inline int Max(void *smf) { return At<int>(smf, Offsets::OFF_SMF_MAX_MESSAGES); }
inline int &Newest(void *smf) { return At<int>(smf, Offsets::OFF_SMF_CURRENT_LINE); }
inline int &Scroll(void *smf) { return At<int>(smf, Offsets::OFF_SMF_CURRENT_SCROLL); }
inline int NumDisplayed(void *smf) { return At<int>(smf, Offsets::OFF_SMF_NUM_DISPLAYED); }
inline uint8_t *Records(void *smf) { return At<uint8_t *>(smf, Offsets::OFF_SMF_LINES); }
inline uint8_t *Record(void *smf, int record) { return Records(smf) + record * Offsets::SMF_LINE_STRIDE; }
template <typename T> T &Field(void *smf, int record, uintptr_t offset) { return At<T>(Record(smf, record), offset); }

// The record of message `index`, 1 the oldest.
inline int RecordOf(void *smf, int index) {
    const int record = Newest(smf) - Count(smf) + index;
    return record < 0 ? record + Max(smf) : record;
}

// The lines between the newest message and the bottom line: 0 at the bottom.
inline int ScrollOffset(void *smf) {
    if (Newest(smf) < 0)
        return 0;
    const int offset = Newest(smf) - Scroll(smf);
    return offset < 0 ? offset + Max(smf) : offset;
}

// The engine's layout (FUN_SMF_SCROLL_MESSAGES): the lines up from record
// `scroll`. It runs OnMessageScrollChanged when `scroll` is not Scroll().
inline void Layout(void *smf, int scroll) {
    using Fn = void(__fastcall *)(void *smf, void *, int scroll);
    reinterpret_cast<Fn>(static_cast<uintptr_t>(Offsets::FUN_SMF_SCROLL_MESSAGES))(smf, nullptr, scroll);
}

} // namespace ScrollingMessageFrame::Ring

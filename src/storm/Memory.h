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

#include <cstddef>
#include <cstdint>

namespace Storm {

// Storm's SMemAlloc / SMemFree (FUN_STORM_SMEM_ALLOC / FUN_STORM_SMEM_FREE),
// __stdcall, RET 0x10. A block from one is freed by the other, so memory the
// engine frees (a message record's text, a file buffer) can come from here and
// memory the engine hands out can go back. `file` and `line` only label the
// block in Storm's leak reports.
inline void *Alloc(size_t size, const char *file, int line, int flags = 0) {
    using Fn = void *(__stdcall *)(size_t, const char *, int, int);
    return reinterpret_cast<Fn>(static_cast<uintptr_t>(Offsets::FUN_STORM_SMEM_ALLOC))(size, file, line, flags);
}

inline void Free(void *block, const char *file, int line, int flags = 0) {
    using Fn = int(__stdcall *)(void *, const char *, int, int);
    reinterpret_cast<Fn>(static_cast<uintptr_t>(Offsets::FUN_STORM_SMEM_FREE))(block, file, line, flags);
}

} // namespace Storm

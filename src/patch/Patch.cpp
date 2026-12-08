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

#include "patch/Patch.h"

#include <windows.h>

namespace Patch {

namespace {

// Replaces the 4 bytes at `address` with `to` when they hold `from`.
void Swap(uintptr_t address, uint32_t from, uint32_t to) {
    auto *site = reinterpret_cast<uint32_t *>(address);
    DWORD protect = 0;
    if (!VirtualProtect(site, sizeof(*site), PAGE_EXECUTE_READWRITE, &protect))
        return;
    if (*site == from)
        *site = to;
    VirtualProtect(site, sizeof(*site), protect, &protect);
    FlushInstructionCache(GetCurrentProcess(), site, sizeof(*site));
}

} // namespace

void RedirectOperand(uintptr_t operand, uint32_t from, const void *to) {
    Swap(operand, from, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(to)));
}

void RedirectCall(uintptr_t site, uintptr_t from, const void *to) {
    if (*reinterpret_cast<const uint8_t *>(site) != 0xE8)
        return;
    const uintptr_t next = site + 5;
    Swap(site + 1, static_cast<uint32_t>(from - next),
         static_cast<uint32_t>(reinterpret_cast<uintptr_t>(to) - next));
}

} // namespace Patch

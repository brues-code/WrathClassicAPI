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

#include <cstdint>

// Single-site rewrites of the engine's code, for a seam that one instruction
// reaches and a function hook would reach too widely. Each rewrite checks the
// bytes it replaces, so running it again, or on a binary that differs, leaves
// the code as it is.
namespace Patch {

// Points the 4-byte absolute operand at `operand` to `to`, when it still
// holds `from`.
void RedirectOperand(uintptr_t operand, uint32_t from, const void *to);

// Sets the byte at `address` (an imm8 operand) to `to`, when it still holds
// `from`.
void ReplaceByte(uintptr_t address, uint8_t from, uint8_t to);

// Points the `call rel32` (E8) at `site` to `to`, when it still calls `from`.
void RedirectCall(uintptr_t site, uintptr_t from, const void *to);

} // namespace Patch

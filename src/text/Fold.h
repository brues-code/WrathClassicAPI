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

#include <cstddef>

// The client's search fold (CaseAccentInsensitiveParse, 0x007E11D0), as its
// trade-skill name filter uses it: both sides folded for the client's locale
// (lowercased, and accents folded in frFR, deDE, esES/esMX and ruRU), then a
// plain substring test.
namespace Text::Fold {

// The engine's fold buffer, in bytes; longer text is cut there.
constexpr size_t kSize = 0x400;

// `text` folded into `out`, NUL-terminated. "" for a null `text`.
void Fold(const char *text, char (&out)[kSize]);

// Whether the folded `text` contains `folded`, text already folded. False
// for a null or empty `text`.
bool Contains(const char *text, const char *folded);

} // namespace Text::Fold

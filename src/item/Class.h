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

// The client's ItemClass.dbc and ItemSubClass.dbc, as Script_GetItemInfo
// reads them.
namespace Item::Class {

// The ItemClass.dbc row's name for `classID`: null when there is no row, ""
// for a row with no name.
const char *ClassName(uint32_t classID);

// The ItemSubClass.dbc row for (`classID`, `subClassID`), or null.
const uint8_t *SubClassRecord(uint32_t classID, uint32_t subClassID);

// A subclass row's name: the verbose name when it has one, else the display
// name, else "".
const char *SubClassName(const uint8_t *record);

} // namespace Item::Class

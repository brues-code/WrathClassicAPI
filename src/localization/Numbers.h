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

#include "lua/Arg.h"

#include <string>
#include <vector>

// What AbbreviateNumbers shares with C_StringUtil's formatters: the global
// strings, and the breakpoint record, reader and format that
// AbbreviatedNumberFormatter is built on, as 3.80.2 shares them.
namespace Localization::Numbers {

// A NumberAbbreviationBreakpoint.
struct AbbreviationBreakpoint {
    double breakpoint = 0.0;
    std::string abbreviation;
    double significandDivisor = 0.0;
    double fractionDivisor = 0.0;
    bool abbreviationIsGlobal = true;
};

// A global string, as 3.80.2's lookup (0x1405B9EB0) gives it: _G[name] read
// raw when it is a string, else "".
std::string GlobalString(void *L, const char *name);

// C_StringUtil.GetDefaultAbbreviationBreakpoints() for the client's locale,
// largest first.
std::vector<AbbreviationBreakpoint> DefaultAbbreviationBreakpoints();

// AbbreviateNumbers' text for `number` over `list` (0x141B91EA0). It looks
// the abbreviation up only after copying the breakpoint, so a finalizer that
// runs during the lookup may replace `list`.
std::string Abbreviate(void *L, const std::vector<AbbreviationBreakpoint> &list, double number);

// Reads the list at stack `list` by its length (0x140B19E10), each entry a
// table read field by field (0x140D185F0), into `out`. Every value is pushed
// to the top to be read, so an error names its slot. `nested` is for the list
// in an options table: the error's Current Field starts "breakpointData".
bool ReadBreakpoints(void *L, int list, const char *usage, std::vector<AbbreviationBreakpoint> &out,
                     Game::Lua::Arg::Error &e, bool nested);

// One entry, the table at stack `entry`, as ReadBreakpoints reads it.
bool ReadBreakpoint(void *L, int entry, const char *usage, AbbreviationBreakpoint &b, Game::Lua::Arg::Error &e,
                    bool nested);

} // namespace Localization::Numbers

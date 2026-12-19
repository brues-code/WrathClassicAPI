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

// `C_StringUtil.CreateAbbreviatedNumberFormatter()`, as the 3.80.2 client does
// it (0x140DE3B70; RTTI AbbreviatedNumberFormatter, a NumericFormatter),
// ported from ClassicAPI's src/text/AbbreviatedNumberFormatter.cpp.
//
// A new formatter holds the client's default breakpoints (ResetBreakpoints,
// 0x141B92850: the list AbbreviateNumbers and
// GetDefaultAbbreviationBreakpoints use, by the client's locale). Its methods
// (0x140B10B60): AddBreakpoint, ClearBreakpoints, Copy, GetBreakpoints,
// ResetBreakpoints, SetBreakpoints, and the base's FormatNumber, which writes
// what AbbreviateNumbers writes (0x141B91EA0, localization/Numbers).
//
// BREAKPOINTS (0x140D185F0, as AbbreviateNumbers' options read them). Fields
// in this order: breakpoint, abbreviation (a string, to its first NUL),
// significandDivisor and fractionDivisor, each required, the numbers finite;
// abbreviationIsGlobal, a bool, true when absent. Each is read from the stack
// slot it is pushed to, so AddBreakpoint names #3 and an entry of
// SetBreakpoints #4; SetBreakpoints reads its list by its length
// (0x140B19E10). A read breakpoint must then have breakpoint,
// significandDivisor and fractionDivisor above zero (0x141B926D0,
// 0x141B91E00), else "AbbreviatedNumberFormatter:<Method>(): Invalid ...";
// the check's power-of-ten bit is masked off by both callers. AddBreakpoint
// (0x140B0FB80) inserts after every breakpoint with the same or a larger
// breakpoint. SetBreakpoints (0x140B10890) reads and checks every entry, then
// replaces the list, sorted by std::sort over reverse iterators on
// `a.breakpoint < b.breakpoint` (0x141B92D20, 0x141B927D0).
//
// Registered in the world only: its abbreviations are global strings, which
// the embedded addon's Locales set.

#include "text/NumericFormatter.h"

#include "localization/Numbers.h"
#include "lua/Arg.h"

#include <algorithm>
#include <string>
#include <vector>

namespace Text::AbbreviatedNumberFormatter {

namespace {

namespace Lua = Game::Lua;
namespace Arg = Game::Lua::Arg;
namespace NF = Text::NumericFormatter;
using Localization::Numbers::AbbreviationBreakpoint;

constexpr const char *kKey = "WrathClassicAPI.AbbreviatedNumberFormatter";
constexpr const char *kClass = "AbbreviatedNumberFormatter";

struct Formatter : NF::Formatter {
    std::vector<AbbreviationBreakpoint> breakpoints; // largest first

    bool FormatValue(void *L, double value, std::string &out) const override {
        out = Localization::Numbers::Abbreviate(L, breakpoints, value);
        return true;
    }
};

// The check's message for a breakpoint that fails it, else null.
const char *Invalid(const AbbreviationBreakpoint &b) {
    if (!(b.breakpoint > 0.0))
        return "Invalid Breakpoint - must be greater than zero and finite";
    if (!(b.significandDivisor > 0.0))
        return "Invalid Significand Divisor - must be greater than zero and finite";
    if (!(b.fractionDivisor > 0.0))
        return "Invalid Fraction Divisor - must be greater than zero and finite";
    return nullptr;
}

bool Check(const AbbreviationBreakpoint &b, const char *method, Arg::Error &e) {
    const char *message = Invalid(b);
    return message == nullptr || Arg::MethodError(e, kClass, method, message);
}

// ---- the methods ----------------------------------------------------------------
// An Impl returns its result count, or -1 with `e` filled; Raising raises it
// once the Impl's locals are gone (the raise is a longjmp, which runs no
// destructors).

using Impl = int (*)(void *L, Arg::Error &e);

template <Impl impl>
int __cdecl Raising(void *L) {
    Arg::Error e;
    const int results = impl(L, e);
    if (results < 0)
        Arg::Raise(L, e);
    return results < 0 ? 0 : results;
}

Formatter *Self(void *L, const char *usage, Arg::Error &e) {
    auto *f = static_cast<Formatter *>(NF::ToClass(L, 1, kKey));
    if (f == nullptr)
        Arg::Usage(L, 1, usage, &e);
    return f;
}

int AddBreakpoint(void *L, Arg::Error &e) {
    constexpr const char *kUsage = "Usage: self:AddBreakpoint(breakpoint)";
    Formatter *f = Self(L, kUsage, e);
    if (f == nullptr)
        return -1;
    if (Lua::Type(L, 2) != Lua::TYPE_TABLE)
        return Arg::Usage(L, 2, kUsage, &e), -1;
    AbbreviationBreakpoint b;
    if (!Localization::Numbers::ReadBreakpoint(L, 2, kUsage, b, e, false) || !Check(b, "AddBreakpoint", e))
        return -1;
    const auto at = std::find_if(f->breakpoints.begin(), f->breakpoints.end(),
                                 [&](const AbbreviationBreakpoint &x) { return x.breakpoint < b.breakpoint; });
    f->breakpoints.insert(at, std::move(b));
    return 0;
}

int SetBreakpoints(void *L, Arg::Error &e) {
    constexpr const char *kUsage = "Usage: self:SetBreakpoints(breakpoints)";
    Formatter *f = Self(L, kUsage, e);
    if (f == nullptr)
        return -1;
    if (Lua::Type(L, 2) != Lua::TYPE_TABLE)
        return Arg::Usage(L, 2, kUsage, &e), -1;
    std::vector<AbbreviationBreakpoint> list;
    if (!Localization::Numbers::ReadBreakpoints(L, 2, kUsage, list, e, false))
        return -1;
    for (const AbbreviationBreakpoint &b : list) {
        if (!Check(b, "SetBreakpoints", e))
            return -1;
    }
    std::sort(list.rbegin(), list.rend(), [](const AbbreviationBreakpoint &a, const AbbreviationBreakpoint &b) {
        return a.breakpoint < b.breakpoint;
    });
    f->breakpoints = std::move(list);
    return 0;
}

int ClearBreakpoints(void *L, Arg::Error &e) {
    Formatter *f = Self(L, "Usage: self:ClearBreakpoints()", e);
    if (f == nullptr)
        return -1;
    f->breakpoints.clear();
    return 0;
}

int ResetBreakpoints(void *L, Arg::Error &e) {
    Formatter *f = Self(L, "Usage: self:ResetBreakpoints()", e);
    if (f == nullptr)
        return -1;
    f->breakpoints = Localization::Numbers::DefaultAbbreviationBreakpoints();
    return 0;
}

int GetBreakpoints(void *L, Arg::Error &e) {
    Formatter *f = Self(L, "Usage: local breakpoints = self:GetBreakpoints()", e);
    if (f == nullptr)
        return -1;
    Lua::NewTable(L);
    int i = 0;
    for (const AbbreviationBreakpoint &b : f->breakpoints) {
        Lua::PushNumber(L, ++i);
        Lua::NewTable(L);
        Lua::SetFieldNumber(L, "breakpoint", b.breakpoint);
        Lua::PushString(L, "abbreviation");
        Lua::PushLString(L, b.abbreviation.data(), static_cast<unsigned int>(b.abbreviation.size()));
        Lua::SetTable(L, -3);
        Lua::SetFieldNumber(L, "significandDivisor", b.significandDivisor);
        Lua::SetFieldNumber(L, "fractionDivisor", b.fractionDivisor);
        Lua::SetFieldBool(L, "abbreviationIsGlobal", b.abbreviationIsGlobal);
        Lua::SetTable(L, -3);
    }
    return 1;
}

int Copy(void *L, Arg::Error &e) {
    Formatter *f = Self(L, "Usage: local copy = self:Copy()", e);
    if (f == nullptr)
        return -1;
    auto *copy = new Formatter;
    copy->breakpoints = f->breakpoints;
    NF::Push(L, kKey, copy);
    return 1;
}

int __cdecl Script_CreateAbbreviatedNumberFormatter(void *L) {
    auto *f = new Formatter;
    f->breakpoints = Localization::Numbers::DefaultAbbreviationBreakpoints();
    NF::Push(L, kKey, f);
    return 1;
}

const Lua::Boxed::Method kMethods[] = {
    {"AddBreakpoint", &Raising<&AddBreakpoint>},       {"ClearBreakpoints", &Raising<&ClearBreakpoints>},
    {"Copy", &Raising<&Copy>},                         {"GetBreakpoints", &Raising<&GetBreakpoints>},
    {"ResetBreakpoints", &Raising<&ResetBreakpoints>}, {"SetBreakpoints", &Raising<&SetBreakpoints>},
};

void RegisterLuaFunctions() {
    NF::CreateClass(Lua::State(), kKey, kClass, kMethods);
    Lua::RegisterTableFunction("C_StringUtil", "CreateAbbreviatedNumberFormatter",
                               &Script_CreateAbbreviatedNumberFormatter);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Text::AbbreviatedNumberFormatter

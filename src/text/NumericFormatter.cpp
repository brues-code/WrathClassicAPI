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

// `C_StringUtil.CreateNumericRuleFormatter()` and `Enum.NumericRuleFormatRounding`,
// as the 3.80.2 client does them (ported from ClassicAPI's
// src/text/NumericFormatter.cpp; RTTI NumericFormatter).
//
// THE OBJECTS. A formatter is a reference-counted C++ object; each Lua value
// is a userdata holding one reference (lua/FullUserdata). Its class is the
// value's metatable:
//   - NumericRuleFormatter (CreateNumericRuleFormatter, Copy): AddBreakpoint,
//     SetBreakpoints, GetBreakpoints, ClearBreakpoints, Copy, FormatNumber.
//   - NumericFormatter, the base (Cooldown:GetCountdownFormatter pushes this
//     one for any formatter, 0x140C13520): FormatNumber only.
//   - the other C_StringUtil classes, each in its own file, built here with
//     CreateClass.
// Copy (0x140D528C0) copies the breakpoints, not the fields.
//
// BREAKPOINTS (readers 0x140D53540 / 0x140D53330). Every field is pushed to
// the top to be read, so an error names that slot: a breakpoint's fields are
// #3 to AddBreakpoint and #4 inside SetBreakpoints' list, a component's #5 and
// #6. Number fields (threshold, step, min, max; a component's div, mod, step)
// must be finite numbers: a wrong type or inf / NaN is "Current Field:
// [<path>], must be a finite number - <usage>", the path joined by commas
// ("components,div"). threshold and format are required. rounding is read as
// an int (1.7 is 1) from 0 to 2; one past the int32 range is "integer
// overflow attempting to store %f". format is a C string (it ends at a NUL).
// The breakpoint list and a components list are read by their length,
// lua_objlen (0x140D56CF0), so a hole is an entry that is not a table.
// SetBreakpoints (0x140D52FF0) replaces the list, all or nothing, sorted
// largest threshold first by std::sort over reverse iterators on
// `a.threshold < b.threshold` (0x141BA5950): this build's std::sort is the
// same introsort, so equal thresholds keep their order up to 32 breakpoints,
// as there. AddBreakpoint (0x140D521D0) inserts after every breakpoint with
// the same or a larger threshold.
//
// FORMATNUMBER (0x141BA5B40 -> 0x141BA5260). The first breakpoint with
// threshold <= value; with none, the value as "%.14g". Its step snaps the
// value (Snap: 0x141BA51F0), then min and max clamp it. Without components
// the value is the one format argument; with them each component makes one:
// divided by div when div > 0, fmod by mod when mod > 0, snapped by its own
// step and rounding. The text is made by the client's own formatter
// (0x1405BA260, ported as FormatText), not string.format.
//
// Every error a method raises is cut to 199 characters (lua/Arg), as 3.80.2's
// method wrappers copy it into char[200].

#include "text/NumericFormatter.h"

#include "lua/Arg.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace Text::NumericFormatter {

namespace {

namespace Lua = Game::Lua;
namespace Arg = Game::Lua::Arg;
namespace FU = Game::Lua::FullUserdata;

// Enum.NumericRuleFormatRounding.
enum Rounding : int {
    ROUNDING_NEAREST = 0,
    ROUNDING_UP = 1,
    ROUNDING_DOWN = 2,
};

struct Component {
    double div = 0.0;
    double mod = 0.0;
    double step = 0.0;
    int rounding = ROUNDING_NEAREST;
};

struct Breakpoint {
    double threshold = 0.0;
    double step = 0.0;
    int rounding = ROUNDING_NEAREST;
    bool hasMin = false;
    bool hasMax = false;
    double min = 0.0;
    double max = 0.0;
    std::string format;
    std::vector<Component> components;
};

struct RuleFormatter : Formatter {
    std::vector<Breakpoint> breakpoints; // largest threshold first

    bool FormatValue(void *L, double value, std::string &out) const override;
};

// The classes' metatables, one each per Lua state.
constexpr const char *kRuleKey = "WrathClassicAPI.NumericRuleFormatter";
constexpr const char *kBaseKey = "WrathClassicAPI.NumericFormatter";
// Every formatter class CreateClass has built, so ToFormatter knows them all.
std::vector<const char *> g_classes;

constexpr std::size_t kFormatBuffer = 0x400; // 0x141BA5199: the formatter's output buffer

// `x` snapped to a multiple of `step`, as 0x141BA51F0 does it: r = fmod(x,
// step); Nearest adds a step when r >= step / 2, Up when r > 0, Down never,
// and each takes r off. A negative value's remainder is negative, so Nearest
// and Down move it toward zero (-2.6 by 1 is -2). Up of 0.7 by 0.1 gives
// 0.7000000000000001, as the arithmetic does.
double Snap(double x, double step, int rounding) {
    if (!(step > 0.0))
        return x;
    const double r = std::fmod(x, step);
    switch (rounding) {
    case ROUNDING_NEAREST:
        return step * 0.5 <= r ? x - r + step : x - r;
    case ROUNDING_UP:
        return r > 0.0 ? x - r + step : x - r;
    case ROUNDING_DOWN:
        return x - r;
    default:
        return x;
    }
}

double Apply(const Component &c, double v) {
    if (c.div > 0.0)
        v /= c.div;
    if (c.mod > 0.0)
        v = std::fmod(v, c.mod);
    return Snap(v, c.step, c.rounding);
}

// ---- the client's formatter (0x1405BA260) -------------------------------------

// Its arguments sit at stack slots as in the Lua state it runs in: the format
// at 2, the numbers from 3. "%N$" picks slot N + 2.
struct FormatArgs {
    const std::string &format;
    const std::vector<double> &numbers;
    std::string error;

    bool Missing(int slot) const { return slot != 2 && (slot < 3 || slot - 3 >= static_cast<int>(numbers.size())); }

    bool TypeError(int slot, const char *expected) {
        char text[96];
        std::snprintf(text, sizeof(text), "bad argument #%d to '?' (%s expected, got %s)", slot, expected,
                      Missing(slot) ? "no value" : "string");
        error = text;
        return false;
    }

    // luaL_checknumber.
    bool Number(int slot, double &out) {
        if (Missing(slot))
            return TypeError(slot, "number");
        if (slot != 2) {
            out = numbers[static_cast<size_t>(slot - 3)];
            return true;
        }
        // The format itself, read as Lua reads a numeric string.
        char *end = nullptr;
        out = std::strtod(format.c_str(), &end);
        while (end != nullptr && (*end == ' ' || (*end >= '\t' && *end <= '\r')))
            ++end;
        if (end == format.c_str() || end == nullptr || *end != '\0')
            return TypeError(slot, "number");
        return true;
    }

    // luaL_checkinteger: lua_tointeger's 64-bit truncation, of which the
    // formatter passes the low 32 bits.
    bool Integer(int slot, int &out) {
        double v;
        if (!Number(slot, v))
            return false;
        const int64_t whole = v > -9223372036854775808.0 && v < 9223372036854775808.0 ? static_cast<int64_t>(v)
                                                                                     : INT64_MIN;
        out = static_cast<int>(static_cast<uint32_t>(static_cast<uint64_t>(whole)));
        return true;
    }

    // luaL_checklstring: a number reads as "%.14g".
    bool String(int slot, std::string &out) {
        if (Missing(slot))
            return TypeError(slot, "string");
        if (slot == 2) {
            out = format;
            return true;
        }
        char text[32];
        std::snprintf(text, sizeof(text), "%.14g", numbers[static_cast<size_t>(slot - 3)]);
        out = text;
        return true;
    }
};

// Appends what SStrPrintf writes into the `budget` bytes left: at most
// budget - 1 characters.
template <typename T> void Append(std::string &out, std::size_t &budget, const char *spec, T value) {
    const int needed = std::snprintf(nullptr, 0, spec, value);
    if (needed <= 0)
        return;
    std::vector<char> text(static_cast<size_t>(needed) + 1);
    std::snprintf(text.data(), text.size(), spec, value);
    const std::size_t n = std::min<std::size_t>(static_cast<size_t>(needed), budget - 1);
    out.append(text.data(), n);
    budget -= n;
}

// The client's formatter: %% %c %d %i %o %u %x %X %e %E %f %g %G %s, %t (as %f)
// and %F / %T (as %f, with the decimal point of the client's locale: always a
// point here), "%N$" for an argument by position, a flag / width / precision
// part of up to 125 characters, the output cut to 1023 characters and ended
// at its first NUL. False with `args.error` set.
bool FormatText(FormatArgs &args, std::string &out) {
    const std::string &format = args.format;
    out.clear();
    std::size_t budget = kFormatBuffer;
    int slot = 2;
    const char *p = format.c_str();
    const char *end = p + format.size();
    while (p < end && budget >= 2) {
        if (*p != '%') {
            out += *p++;
            --budget;
            continue;
        }
        const char *q = p + 1;
        if (*q == '%') {
            out += '%';
            --budget;
            p = q + 1;
            continue;
        }
        if (*q >= '0' && *q <= '9' && q[1] == '$') {
            slot = *q - '0' + 1;
            q += 2;
        }
        ++slot;
        const char *s = q;
        while (*s == '-' || *s == ' ' || *s == '#' || *s == '+' || *s == '0')
            ++s;
        while (*s >= '0' && *s <= '9')
            ++s;
        char c = *s;
        if (c == '.')
            c = *++s;
        if (c == '-')
            ++s;
        while (*s >= '0' && *s <= '9')
            ++s;
        const std::size_t length = static_cast<size_t>(s - q);
        if (length > 0x7D) {
            args.error = "invalid format (width or precision too long)";
            return false;
        }
        std::string spec = "%" + std::string(q, length + 1);
        const char conversion = *s;
        p = s + 1;
        switch (conversion) {
        case 'e':
        case 'E':
        case 'f':
        case 'g':
        case 'G':
        case 't':
        case 'F':
        case 'T': {
            std::replace(spec.begin(), spec.end(), 't', 'f');
            if (conversion == 'F' || conversion == 'T') {
                std::replace(spec.begin(), spec.end(), 'F', 'f');
                std::replace(spec.begin(), spec.end(), 'T', 'f');
            }
            double v;
            if (!args.Number(slot, v))
                return false;
            Append(out, budget, spec.c_str(), v);
            break;
        }
        case 'X':
        case 'o':
        case 'u':
        case 'x':
        case 'd':
        case 'i': {
            int v;
            if (!args.Integer(slot, v))
                return false;
            Append(out, budget, spec.c_str(), v);
            break;
        }
        case 'c': {
            int v;
            if (!args.Integer(slot, v))
                return false;
            out += static_cast<char>(v);
            --budget;
            break;
        }
        case 's': {
            std::string v;
            if (!args.String(slot, v))
                return false;
            Append(out, budget, spec.c_str(), v.c_str());
            break;
        }
        default:
            args.error = "invalid option in `format'";
            return false;
        }
    }
    const std::size_t nul = out.find('\0');
    if (nul != std::string::npos)
        out.resize(nul);
    return true;
}

// ---- reading breakpoints ------------------------------------------------------

// An Enum.NumericRuleFormatRounding value (0x140BB8000): an int, truncated,
// from 0 to 2. Missing keeps the default.
bool ReadRounding(void *L, int t, const char *usage, int &out, Arg::Error &e, const char *path) {
    Lua::PushString(L, "rounding");
    Lua::GetTable(L, t);
    const int slot = Lua::GetTop(L);
    bool ok = true;
    if (Lua::Type(L, slot) > Lua::TYPE_NIL) {
        if (!Lua::IsNumber(L, slot)) {
            ok = Arg::Usage(L, slot, usage, &e, path);
        } else {
            const double v = Lua::ToNumber(L, slot);
            if (!(v > -2147483649.0 && v < 2147483648.0)) {
                std::snprintf(e.text, sizeof e.text, "integer overflow attempting to store %f", v);
                e.arg = 0;
                ok = false;
            } else if (static_cast<unsigned>(static_cast<int>(v)) > ROUNDING_DOWN) {
                ok = Arg::Usage(L, slot, usage, &e, path);
            } else {
                out = static_cast<int>(v);
            }
        }
    }
    Lua::SetTop(L, slot - 1);
    return ok;
}

// An optional finite number field; `present` tells whether it was there.
bool ReadOptional(void *L, int t, const char *key, const char *usage, double &out, bool &present, Arg::Error &e) {
    double v = NAN; // the reader rejects NaN, so a read value is not this
    if (!Arg::FieldFiniteNumber(L, t, key, usage, v, true, &e))
        return false;
    present = !std::isnan(v);
    if (present)
        out = v;
    return true;
}

bool ReadComponent(void *L, int t, const char *usage, Component &c, Arg::Error &e) {
    return Arg::FieldFiniteNumber(L, t, "div", usage, c.div, true, &e, "components,div") &&
           Arg::FieldFiniteNumber(L, t, "mod", usage, c.mod, true, &e, "components,mod") &&
           Arg::FieldFiniteNumber(L, t, "step", usage, c.step, true, &e, "components,step") &&
           ReadRounding(L, t, usage, c.rounding, e, "components,rounding");
}

// The components list at stack `list` (0x140D56CF0).
bool ReadComponents(void *L, int list, const char *usage, std::vector<Component> &out, Arg::Error &e) {
    const unsigned int count = Lua::ObjLen(L, list);
    for (unsigned int i = 1; i <= count; ++i) {
        Lua::PushNumber(L, i);
        Lua::GetTable(L, list);
        const int entry = Lua::GetTop(L);
        Component c;
        const bool ok = Lua::Type(L, entry) == Lua::TYPE_TABLE ? ReadComponent(L, entry, usage, c, e)
                                                               : Arg::Usage(L, entry, usage, &e, "components");
        Lua::SetTop(L, entry - 1);
        if (!ok)
            return false;
        out.push_back(c);
    }
    return true;
}

// The breakpoint table at `t` (0x140D53540). Fields the type does not have
// are ignored.
bool ReadBreakpoint(void *L, int t, const char *usage, Breakpoint &bp, Arg::Error &e) {
    const char *format = nullptr;
    if (!Arg::FieldFiniteNumber(L, t, "threshold", usage, bp.threshold, false, &e) ||
        !Arg::FieldFiniteNumber(L, t, "step", usage, bp.step, true, &e) ||
        !ReadRounding(L, t, usage, bp.rounding, e, "rounding") ||
        !ReadOptional(L, t, "min", usage, bp.min, bp.hasMin, e) ||
        !ReadOptional(L, t, "max", usage, bp.max, bp.hasMax, e) ||
        !Arg::FieldString(L, t, "format", usage, format, false, &e))
        return false;
    bp.format = format;

    Lua::PushString(L, "components");
    Lua::GetTable(L, t);
    const int list = Lua::GetTop(L);
    bool ok = true;
    if (Lua::Type(L, list) == Lua::TYPE_TABLE)
        ok = ReadComponents(L, list, usage, bp.components, e);
    else if (Lua::Type(L, list) > Lua::TYPE_NIL)
        ok = Arg::Usage(L, list, usage, &e, "components");
    Lua::SetTop(L, list - 1);
    return ok;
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

RuleFormatter *Self(void *L, const char *usage, Arg::Error &e) {
    auto *f = static_cast<RuleFormatter *>(ToClass(L, 1, kRuleKey));
    if (f == nullptr)
        Arg::Usage(L, 1, usage, &e);
    return f;
}

int AddBreakpoint(void *L, Arg::Error &e) {
    constexpr const char *kUsage = "Usage: self:AddBreakpoint(breakpoint)";
    RuleFormatter *f = Self(L, kUsage, e);
    if (f == nullptr)
        return -1;
    if (Lua::Type(L, 2) != Lua::TYPE_TABLE)
        return Arg::Usage(L, 2, kUsage, &e), -1;
    Breakpoint bp;
    if (!ReadBreakpoint(L, 2, kUsage, bp, e))
        return -1;
    const auto at = std::find_if(f->breakpoints.begin(), f->breakpoints.end(),
                                 [&](const Breakpoint &b) { return b.threshold < bp.threshold; });
    f->breakpoints.insert(at, std::move(bp));
    return 0;
}

// All or nothing.
int SetBreakpoints(void *L, Arg::Error &e) {
    constexpr const char *kUsage = "Usage: self:SetBreakpoints(breakpoints)";
    RuleFormatter *f = Self(L, kUsage, e);
    if (f == nullptr)
        return -1;
    if (Lua::Type(L, 2) != Lua::TYPE_TABLE)
        return Arg::Usage(L, 2, kUsage, &e), -1;
    std::vector<Breakpoint> list;
    const unsigned int count = Lua::ObjLen(L, 2);
    for (unsigned int i = 1; i <= count; ++i) {
        Lua::PushNumber(L, i);
        Lua::GetTable(L, 2);
        const int entry = Lua::GetTop(L);
        Breakpoint bp;
        const bool ok = Lua::Type(L, entry) == Lua::TYPE_TABLE ? ReadBreakpoint(L, entry, kUsage, bp, e)
                                                               : Arg::Usage(L, entry, kUsage, &e);
        Lua::SetTop(L, entry - 1);
        if (!ok)
            return -1;
        list.push_back(std::move(bp));
    }
    std::sort(list.rbegin(), list.rend(),
              [](const Breakpoint &a, const Breakpoint &b) { return a.threshold < b.threshold; });
    f->breakpoints = std::move(list);
    return 0;
}

int ClearBreakpoints(void *L, Arg::Error &e) {
    RuleFormatter *f = Self(L, "Usage: self:ClearBreakpoints()", e);
    if (f == nullptr)
        return -1;
    f->breakpoints.clear();
    return 0;
}

int GetBreakpoints(void *L, Arg::Error &e) {
    RuleFormatter *f = Self(L, "Usage: local breakpoints = self:GetBreakpoints()", e);
    if (f == nullptr)
        return -1;
    Lua::NewTable(L);
    int i = 0;
    for (const Breakpoint &bp : f->breakpoints) {
        Lua::PushNumber(L, ++i);
        Lua::NewTable(L);
        Lua::SetFieldNumber(L, "threshold", bp.threshold);
        Lua::SetFieldNumber(L, "step", bp.step);
        Lua::SetFieldNumber(L, "rounding", bp.rounding);
        if (bp.hasMin)
            Lua::SetFieldNumber(L, "min", bp.min);
        if (bp.hasMax)
            Lua::SetFieldNumber(L, "max", bp.max);
        Lua::PushString(L, "format");
        Lua::PushLString(L, bp.format.data(), static_cast<unsigned int>(bp.format.size()));
        Lua::SetTable(L, -3);
        Lua::PushString(L, "components");
        Lua::NewTable(L);
        int j = 0;
        for (const Component &c : bp.components) {
            Lua::PushNumber(L, ++j);
            Lua::NewTable(L);
            Lua::SetFieldNumber(L, "div", c.div);
            Lua::SetFieldNumber(L, "mod", c.mod);
            Lua::SetFieldNumber(L, "step", c.step);
            Lua::SetFieldNumber(L, "rounding", c.rounding);
            Lua::SetTable(L, -3);
        }
        Lua::SetTable(L, -3);
        Lua::SetTable(L, -3);
    }
    return 1;
}

int Copy(void *L, Arg::Error &e) {
    RuleFormatter *f = Self(L, "Usage: local copy = self:Copy()", e);
    if (f == nullptr)
        return -1;
    auto *copy = new RuleFormatter;
    copy->breakpoints = f->breakpoints;
    Push(L, kRuleKey, copy);
    return 1;
}

// Any NumericFormatter (0x140C12C40 checks the class chain). `self` at 1 holds
// a reference for the call.
int FormatNumber(void *L, Arg::Error &e) {
    constexpr const char *kUsage = "Usage: local formatted = self:FormatNumber(number)";
    Formatter *f = ToFormatter(L, 1);
    if (f == nullptr)
        return Arg::Usage(L, 1, kUsage, &e), -1;
    double v = 0.0;
    if (!Arg::FiniteNumber(L, 2, kUsage, v, false, &e))
        return -1;
    if (Format(L, f, v) == nullptr) {
        const char *message = Lua::ToString(L, -1);
        std::snprintf(e.text, sizeof e.text, "NumericFormatter:FormatNumber(): %s", message != nullptr ? message : "?");
        e.arg = 0;
        return -1;
    }
    return 1;
}

int __cdecl Script_CreateNumericRuleFormatter(void *L) {
    Push(L, kRuleKey, new RuleFormatter);
    return 1;
}

const Lua::Boxed::Method kRuleMethods[] = {
    {"AddBreakpoint", &Raising<&AddBreakpoint>},     {"SetBreakpoints", &Raising<&SetBreakpoints>},
    {"GetBreakpoints", &Raising<&GetBreakpoints>},   {"ClearBreakpoints", &Raising<&ClearBreakpoints>},
    {"Copy", &Raising<&Copy>},
};

const Lua::EnumIntegerEntry kRounding[] = {
    {"Nearest", ROUNDING_NEAREST},
    {"Up", ROUNDING_UP},
    {"Down", ROUNDING_DOWN},
};

void RegisterLuaFunctions() {
    void *L = Lua::State();
    CreateClass(L, kRuleKey, "NumericRuleFormatter", kRuleMethods);
    CreateClass(L, kBaseKey, "NumericFormatter", nullptr, 0);
    Lua::RegisterTableFunction("C_StringUtil", "CreateNumericRuleFormatter", &Script_CreateNumericRuleFormatter);
    Lua::RegisterIntegerEnum("Enum", "NumericRuleFormatRounding", kRounding,
                             static_cast<int>(sizeof(kRounding) / sizeof(kRounding[0])));
}

// Pure Lua objects: both states have them.
const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterLuaFunctions};

// FORMATNUMBER: the first breakpoint with threshold <= value, else "%.14g".
// It runs no Lua, so `breakpoints` cannot change under it.
bool RuleFormatter::FormatValue(void * /*L*/, double value, std::string &out) const {
    const Breakpoint *bp = nullptr;
    for (const Breakpoint &b : breakpoints) {
        if (b.threshold <= value) {
            bp = &b;
            break;
        }
    }
    if (bp == nullptr) {
        char text[32];
        std::snprintf(text, sizeof(text), "%.14g", value);
        out = text;
        return true;
    }
    double v = Snap(value, bp->step, bp->rounding);
    if (bp->hasMin && !(bp->min <= v))
        v = bp->min;
    if (bp->hasMax && !(v <= bp->max))
        v = bp->max;
    std::vector<double> numbers;
    if (bp->components.empty())
        numbers.push_back(v);
    for (const Component &c : bp->components)
        numbers.push_back(Apply(c, v));
    FormatArgs args{bp->format, numbers, {}};
    if (FormatText(args, out))
        return true;
    out = args.error;
    return false;
}

} // namespace

Formatter *ToClass(void *L, int idx, const char *key) { return static_cast<Formatter *>(FU::To(L, idx, key)); }

Formatter *ToFormatter(void *L, int idx) {
    for (const char *key : g_classes) {
        if (Formatter *f = ToClass(L, idx, key))
            return f;
    }
    return nullptr;
}

void Push(void *L, const char *key, Formatter *f) { FU::Push(L, key, f); }

void PushBase(void *L, Formatter *f) { Push(L, kBaseKey, f); }

void CreateClass(void *L, const char *key, const char *name, const Game::Lua::Boxed::Method *methods,
                 std::size_t count) {
    if (std::find_if(g_classes.begin(), g_classes.end(),
                     [&](const char *k) { return std::strcmp(k, key) == 0; }) == g_classes.end())
        g_classes.push_back(key);
    std::vector<Game::Lua::Boxed::Method> all(methods, methods + count);
    all.push_back({"FormatNumber", &Raising<&FormatNumber>});
    FU::CreateClass(L, key, name, all.data(), all.size());
}

const char *Format(void *L, Formatter *f, double value) {
    std::string text;
    const bool ok = f->FormatValue(L, value, text);
    Lua::PushLString(L, text.data(), static_cast<unsigned int>(text.size()));
    return ok ? Lua::ToString(L, -1) : nullptr;
}

} // namespace Text::NumericFormatter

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

// The number functions of LocalizationDocumentation.lua, as the 3.80.2 client
// does them: BreakUpLargeNumbers (0x141B6C990, hand-written, so not in the
// documentation), AbbreviateNumbers, AbbreviateLargeNumbers and
// C_StringUtil.GetDefaultAbbreviationBreakpoints (registered by 0x140D184D0;
// each Script_ pcalls an inner function that reads its arguments with the
// generated readers, lua/Arg.h), and the breakUpLargeNumbers cvar
// (0x14017CBE0, default "0").
//
// Their text comes from global strings, 3.80.2's lookup (0x1405B9EB0) giving
// "" for a missing one. This client's global strings are _G's, read raw; the
// ones it lacks are set by the embedded addon's Locales.
//
// BreakUpLargeNumbers(number[, natural]). `number` must pass lua_isnumber,
// else luaL_error "Usage: BreakUpLargeNumbers(number[, natural])"; `natural`
// is lua_toboolean. The text is cut to 31 bytes: 3.80.2 writes it into
// char[32].
//   Plain (0x1416D6EC0). Cvar off: "%.1f" of |number| when it has a fraction,
//   else "%lld" of |number| cut to int64, so the sign is lost. Cvar on, below
//   1000: "%.1f" of |number| with "-" in front of a negative, or "%d" of
//   number cut to int32. From 1000: groups of three digits joined by
//   LARGE_NUMBER_SEPERATOR, "-" in front of a negative, the fraction
//   dropped. Each group is an int32 cut of the remainder times a power's
//   reciprocal (a group past 2^31 is -2147483648); in the 1e15 tier the 1e12
//   group needs the remainder past 1e12, every other group reaches its power.
//   Natural (0x1416D77B0) cuts `number` to int64 first (n). Cvar off: "%lld"
//   of n. On (0x1416D7630): the first entry n reaches of {threshold, divisor,
//   subdivisor, word}, 1e12/1e12/1e9 FOURTH_NUMBER, 1e9/1e9/1e6 THIRD_NUMBER,
//   1e6/1e6/1e3 SECOND_NUMBER (koKR, zhCN and zhTW: 1e12/1e12/1e9,
//   1e8/1e8/1e5 and 1e6/1e4/none). whole = n / divisor. With a subdivisor and
//   a whole of fewer than 3 digits, the rest (n - whole * divisor) /
//   subdivisor, when it has 3 digits, gives its first digit as one decimal,
//   written with NATURAL_ABBREVIATION_FORMAT_SEPARATOR (whole, decimal,
//   word); otherwise NATURAL_ABBREVIATION_FORMAT (whole, word). Below every
//   threshold, so for 0 and every negative, it is the plain text of n through
//   a float, (double)(float)n.
//   This port writes a natural format only when its conversions are the
//   ones it passes, in order ("%lld", "%lld", "%s"; "%lld", "%s"), flags,
//   width and precision allowed; any other is treated as missing. 3.80.2
//   needs no such check: its strings are its own, not _G's.
//
// AbbreviateNumbers(number [, options]) and AbbreviateLargeNumbers(number
// [, options]). `number` is a finite number. `options` is nil or a table of
// breakpointData (a list read by its length, lua_objlen, each entry a table:
// breakpoint, abbreviation, significandDivisor and fractionDivisor required,
// abbreviationIsGlobal optional, true by default; 0x140D19EF0, 0x140B19E10,
// 0x140D185F0), locale (a string) and config. An error names the field, as
// "Current Field: [breakpointData,significandDivisor]". config takes an
// AbbreviateConfig from CreateAbbreviateConfig, which is not ported, so any
// value but nil is the usage error.
//   The breakpoints are breakpointData when the table has it (even empty),
//   else the defaults for options.locale (its first four bytes, as given)
//   when that names a locale, else for the client's: koKR, zhCN and zhTW have
//   their own. The first breakpoint the number reaches is used.
//   AbbreviateNumbers (0x141B91EA0): floor(number / significandDivisor) (a
//   quotient past the int64 range is left as it is) / fractionDivisor,
//   "%.14g", then the abbreviation: the global string it names, or the text
//   itself when abbreviationIsGlobal is false. Below every breakpoint, "%.14g"
//   of the number.
//   AbbreviateLargeNumbers (0x141B91F80): the same quotient, "%.0f", or "%.2f"
//   in koKR, zhCN and zhTW when fractionDivisor is over 1. Below every
//   breakpoint, BreakUpLargeNumbers(number). Its Asian 1e10 default divides
//   by 1e7, not 1e8, as 3.80.2 builds it (0x1401ABD40).
//
// C_StringUtil.GetDefaultAbbreviationBreakpoints([locale]) (0x140D18040): the
// AbbreviateNumbers defaults for `locale`, which must be a string naming one
// of 3.80.2's locales by its first four bytes, the first two folded to lower
// case and the next two to upper (0x142A3AD50), else the client's. Each entry
// has all five fields. A string naming no locale is "Invalid locale name
// '<locale>'." in front of the usage.

#include "localization/Numbers.h"

#include "Game.h"
#include "cvar/CVar.h"
#include "localization/Locale.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace Localization::Numbers {

namespace {

namespace Lua = Game::Lua;
namespace Arg = Game::Lua::Arg;

CVar::Handle g_breakUpLargeNumbers = nullptr;

// ---- locales ------------------------------------------------------------------------

// 3.80.2's locale names by id (0x142C25330); id 9 has none.
constexpr const char *kLocales[] = {"enUS", "koKR", "frFR", "deDE", "zhCN", "zhTW",
                                    "esES", "esMX", "ruRU", nullptr, "ptBR", "itIT"};
constexpr int kNoLocale = 12;

// The id whose name has `name`'s first four bytes (0x142A3AD70), or
// kNoLocale. `fold` lowers the first two and raises the next two first.
int LocaleId(const char *name, bool fold) {
    char key[4] = {};
    for (int i = 0; i < 4 && name[i] != '\0'; ++i)
        key[i] = name[i];
    if (fold) {
        key[0] |= 0x20;
        key[1] |= 0x20;
        key[2] &= ~0x20;
        key[3] &= ~0x20;
    }
    for (int id = 0; id < kNoLocale; ++id) {
        if (kLocales[id] != nullptr && std::memcmp(kLocales[id], key, 4) == 0)
            return id;
    }
    return kNoLocale;
}

bool IsAsian(int id) { return id == 1 || id == 4 || id == 5; }

int ClientLocaleId() { return LocaleId(Localization::Locale::Client(), false); }

// ---- text ---------------------------------------------------------------------------

// _G[name] read raw when it is a string, else "".
std::string GlobalString(void *L, const char *name) {
    Lua::PushString(L, name);
    Lua::RawGet(L, Lua::GLOBALS_INDEX);
    std::string s;
    if (Lua::Type(L, -1) == Lua::TYPE_STRING)
        s.assign(Lua::ToString(L, -1), Lua::StrLen(L, -1));
    Lua::SetTop(L, -2);
    return s;
}

template <typename... Args>
std::string Format(const char *format, Args... args) {
    char text[512];
    std::snprintf(text, sizeof text, format, args...);
    return text;
}

// 3.80.2's char[32].
std::string Cap31(std::string s) {
    if (s.size() > 31)
        s.resize(31);
    return s;
}

constexpr double kTwo63 = 9223372036854775808.0;

// cvttsd2si into 32 and 64 bits: the minimum when it does not fit.
int32_t Cut32(double d) { return d > -2147483649.0 && d < 2147483648.0 ? static_cast<int32_t>(d) : INT32_MIN; }
int64_t Cut64(double d) { return d >= -kTwo63 && d < kTwo63 ? static_cast<int64_t>(d) : INT64_MIN; }

// Whether |number| `a` has a fraction, by 3.80.2's int64 cut.
bool HasFraction(double a) {
    const int64_t whole = Cut64(a);
    return whole != INT64_MIN && static_cast<double>(whole) != a && a - static_cast<double>(whole) > 0.0;
}

bool BreakUpOn() { return g_breakUpLargeNumbers != nullptr && CVar::Int(g_breakUpLargeNumbers) != 0; }

// Three-digit groups of |number| `a` (at least 1000), as 0x1416D6EC0 cuts them.
std::string Groups(void *L, double a, bool negative) {
    struct Power {
        double value;
        double reciprocal;
    };
    static const Power kPowers[] = {{1e15, 1e-15}, {1e12, 1e-12}, {1e9, 1e-9}, {1e6, 1e-6}, {1e3, 1e-3}};
    constexpr int kCount = 5;
    int top = 0;
    while (top < kCount - 1 && !(a >= kPowers[top].value))
        ++top;
    const std::string separator = GlobalString(L, "LARGE_NUMBER_SEPERATOR");
    const int32_t lead = Cut32(a * kPowers[top].reciprocal);
    double rest = a - static_cast<double>(lead) * kPowers[top].value;
    std::string out = Format(negative ? "-%d" : "%d", lead);
    for (int i = top + 1; i < kCount; ++i) {
        const bool reaches = top == 0 && i == 1 ? rest > kPowers[i].value : rest >= kPowers[i].value;
        const int32_t group = reaches ? Cut32(rest * kPowers[i].reciprocal) : 0;
        rest -= static_cast<double>(group) * kPowers[i].value;
        out += separator + Format("%.3d", group);
    }
    return out + separator + Format("%.3d", Cut32(rest));
}

// BreakUpLargeNumbers' plain text (0x1416D6EC0).
std::string BreakUp(void *L, double number) {
    const double a = std::fabs(number);
    const bool negative = !(number >= 0.0);
    if (!BreakUpOn()) {
        const std::string s = HasFraction(a) ? Format("%.1f", a) : Format("%lld", static_cast<long long>(Cut64(a)));
        return Cap31(s);
    }
    if (a >= 1000.0)
        return Cap31(Groups(L, a, negative));
    if (HasFraction(a))
        return Cap31(Format(negative ? "-%.1f" : "%.1f", a));
    return Cap31(Format("%d", Cut32(number)));
}

// Whether `format`'s conversions are those of `expected`, in order: 'q' a
// "%lld" (or "%lli"), 's' a "%s". Flags, a width and a precision may come
// before each; "%%" is text.
bool FormatTakes(const char *format, const char *expected) {
    std::string found;
    for (const char *p = format; *p != '\0'; ++p) {
        if (*p != '%')
            continue;
        ++p;
        if (*p == '%')
            continue;
        while (*p != '\0' && std::strchr("-+ #0", *p) != nullptr)
            ++p;
        while (*p >= '0' && *p <= '9')
            ++p;
        if (*p == '.') {
            ++p;
            while (*p >= '0' && *p <= '9')
                ++p;
        }
        if (p[0] == 'l' && p[1] == 'l' && (p[2] == 'd' || p[2] == 'i')) {
            found += 'q';
            p += 2;
        } else if (*p == 's') {
            found += 's';
        } else {
            return false;
        }
    }
    return found == expected;
}

// BreakUpLargeNumbers' natural text (0x1416D77B0, 0x1416D7630).
std::string Natural(void *L, int64_t n) {
    if (!BreakUpOn())
        return Cap31(Format("%lld", static_cast<long long>(n)));
    struct Scale {
        int64_t threshold;
        int64_t divisor;
        int64_t subdivisor;
        const char *word;
    };
    static const Scale kScales[] = {
        {1000000000000LL, 1000000000000LL, 1000000000LL, "FOURTH_NUMBER"},
        {1000000000LL, 1000000000LL, 1000000LL, "THIRD_NUMBER"},
        {1000000LL, 1000000LL, 1000LL, "SECOND_NUMBER"},
    };
    static const Scale kScalesAsian[] = {
        {1000000000000LL, 1000000000000LL, 1000000000LL, "FOURTH_NUMBER"},
        {100000000LL, 100000000LL, 100000LL, "THIRD_NUMBER"},
        {1000000LL, 10000LL, 0, "SECOND_NUMBER"},
    };
    const Scale *scales = IsAsian(ClientLocaleId()) ? kScalesAsian : kScales;
    const Scale *scale = nullptr;
    for (int i = 0; i < 3 && scale == nullptr; ++i) {
        if (n >= scales[i].threshold)
            scale = &scales[i];
    }
    if (scale == nullptr)
        return BreakUp(L, static_cast<double>(static_cast<float>(n)));

    const auto digits = [](int64_t x) {
        int count = 0;
        for (; x != 0; x /= 10)
            ++count;
        return count;
    };
    const std::string word = GlobalString(L, scale->word);
    const int64_t whole = n / scale->divisor;
    if (scale->subdivisor > 0 && digits(whole) < 3) {
        int64_t decimal = (n - scale->divisor * whole) / scale->subdivisor;
        int count = digits(decimal);
        if (count == 3 && decimal != 0) {
            while (count > 1) {
                --count;
                decimal /= 10;
                if (decimal == 0)
                    break;
            }
            if (decimal > 0) {
                const std::string format = GlobalString(L, "NATURAL_ABBREVIATION_FORMAT_SEPARATOR");
                if (!FormatTakes(format.c_str(), "qqs"))
                    return std::string();
                return Cap31(Format(format.c_str(), static_cast<long long>(whole), static_cast<long long>(decimal),
                                    word.c_str()));
            }
        }
    }
    const std::string format = GlobalString(L, "NATURAL_ABBREVIATION_FORMAT");
    if (!FormatTakes(format.c_str(), "qs"))
        return std::string();
    return Cap31(Format(format.c_str(), static_cast<long long>(whole), word.c_str()));
}

// ---- breakpoints --------------------------------------------------------------------

using Breakpoint = AbbreviationBreakpoint;

struct Default {
    double breakpoint;
    const char *abbreviation;
    double significandDivisor;
    double fractionDivisor;
};

// The lists 3.80.2 builds at startup (0x1401AB2A0, 0x1401AB890, 0x1401ABBA0,
// 0x1401ABD40), largest first.
const Default kNumber[] = {
    {1e13, "FOURTH_NUMBER_CAP_NO_SPACE", 1e12, 1}, {1e12, "FOURTH_NUMBER_CAP_NO_SPACE", 1e11, 10},
    {1e10, "THIRD_NUMBER_CAP_NO_SPACE", 1e9, 1},   {1e9, "THIRD_NUMBER_CAP_NO_SPACE", 1e8, 10},
    {1e7, "SECOND_NUMBER_CAP_NO_SPACE", 1e6, 1},   {1e6, "SECOND_NUMBER_CAP_NO_SPACE", 1e5, 10},
    {1e4, "FIRST_NUMBER_CAP_NO_SPACE", 1e3, 1},    {1e3, "FIRST_NUMBER_CAP_NO_SPACE", 1e2, 10},
};
const Default kNumberAsian[] = {
    {1e9, "SECOND_NUMBER_CAP_NO_SPACE", 1e8, 1},
    {1e8, "SECOND_NUMBER_CAP_NO_SPACE", 1e7, 10},
    {1e5, "FIRST_NUMBER_CAP_NO_SPACE", 1e4, 1},
    {1e4, "FIRST_NUMBER_CAP_NO_SPACE", 1e3, 10},
};
const Default kLarge[] = {
    {1e8, "SECOND_NUMBER_CAP", 1e6, 1},
    {1e5, "FIRST_NUMBER_CAP", 1e3, 1},
};
const Default kLargeAsian[] = {
    {1e10, "SECOND_NUMBER_CAP", 1e7, 1},
    {1e8, "SECOND_NUMBER_CAP", 1e6, 100},
    {1e6, "FIRST_NUMBER_CAP", 1e4, 1},
};

template <std::size_t N>
std::vector<Breakpoint> List(const Default (&defaults)[N]) {
    std::vector<Breakpoint> out;
    for (const Default &d : defaults)
        out.push_back({d.breakpoint, d.abbreviation, d.significandDivisor, d.fractionDivisor, true});
    return out;
}

// The first breakpoint `number` reaches, or null.
const Breakpoint *Reached(const std::vector<Breakpoint> &list, double number) {
    for (const Breakpoint &b : list) {
        if (b.breakpoint <= number)
            return &b;
    }
    return nullptr;
}

// floor(number / significandDivisor) by the x64 cut: cvttsd2si, then one
// less for a negative fraction; past the int64 range the quotient stays.
double Quotient(const Breakpoint &b, double number) {
    double q = number / b.significandDivisor;
    const int64_t whole = Cut64(q);
    if (whole != INT64_MIN && static_cast<double>(whole) != q)
        q = static_cast<double>(whole - (std::signbit(q) ? 1 : 0));
    return q;
}

std::string Label(void *L, const Breakpoint &b) {
    return b.abbreviationIsGlobal ? GlobalString(L, b.abbreviation.c_str()) : b.abbreviation;
}

// ---- options ------------------------------------------------------------------------

struct Options {
    bool present = false;
    bool hasBreakpoints = false;
    std::vector<Breakpoint> breakpoints;
    int locale = kNoLocale; // options.locale's id
};

// Reads the options at stack 2 (0x140D19EF0).
bool ReadOptions(void *L, const char *usage, Options &o, Arg::Error &e) {
    const int type = Lua::Type(L, 2);
    if (type <= Lua::TYPE_NIL)
        return true;
    if (type != Lua::TYPE_TABLE)
        return Arg::Usage(L, 2, usage, &e);
    o.present = true;

    Lua::PushString(L, "breakpointData");
    Lua::GetTable(L, 2);
    const int list = Lua::GetTop(L);
    bool ok = true;
    if (Lua::Type(L, list) == Lua::TYPE_TABLE) {
        o.hasBreakpoints = true;
        ok = ReadBreakpoints(L, list, usage, o.breakpoints, e, true);
    } else if (Lua::Type(L, list) > Lua::TYPE_NIL) {
        ok = Arg::Usage(L, list, usage, &e, "breakpointData");
    }
    Lua::SetTop(L, list - 1);
    if (!ok)
        return false;

    const char *locale = nullptr;
    if (!Arg::FieldString(L, 2, "locale", usage, locale, true, &e))
        return false;
    if (locale != nullptr)
        o.locale = LocaleId(locale, false);

    Lua::PushString(L, "config");
    Lua::GetTable(L, 2);
    const int config = Lua::GetTop(L);
    if (Lua::Type(L, config) > Lua::TYPE_NIL)
        ok = Arg::Usage(L, config, usage, &e, "config");
    Lua::SetTop(L, config - 1);
    return ok;
}

// Whether the defaults are the Asian ones: options.locale when it names a
// locale, else the client's.
bool OptionsAsian(const Options &o) { return IsAsian(o.locale != kNoLocale ? o.locale : ClientLocaleId()); }

// ---- the functions ------------------------------------------------------------------

using Impl = bool (*)(void *L, Arg::Error &e);

// Runs `impl`, then raises its error once its locals are gone: the raise is a
// longjmp, which runs no destructors.
template <Impl impl>
int __cdecl Raising(void *L) {
    Arg::Error e;
    if (!impl(L, e))
        Arg::Raise(L, e);
    return 1;
}

void PushText(void *L, const std::string &s) {
    Lua::PushLString(L, s.data(), static_cast<unsigned int>(s.size()));
}

int __cdecl Script_BreakUpLargeNumbers(void *L) {
    if (!Lua::IsNumber(L, 1)) {
        Lua::Error(L, "Usage: BreakUpLargeNumbers(number[, natural])");
        return 0;
    }
    const double number = Lua::ToNumber(L, 1);
    std::string text = Lua::ToBoolean(L, 2) != 0 ? Natural(L, Cut64(number)) : BreakUp(L, number);
    Lua::PushString(L, text.c_str());
    return 1;
}

bool AbbreviateNumbersImpl(void *L, Arg::Error &e) {
    constexpr const char *kUsage = "Usage: local result = AbbreviateNumbers(number [, options])";
    double number = 0.0;
    Options o;
    if (!Arg::FiniteNumber(L, 1, kUsage, number, false, &e) || !ReadOptions(L, kUsage, o, e))
        return false;
    const std::vector<Breakpoint> list =
        o.hasBreakpoints ? std::move(o.breakpoints) : OptionsAsian(o) ? List(kNumberAsian) : List(kNumber);
    PushText(L, Abbreviate(L, list, number));
    return true;
}

bool AbbreviateLargeNumbersImpl(void *L, Arg::Error &e) {
    constexpr const char *kUsage = "Usage: local result = AbbreviateLargeNumbers(number [, options])";
    double number = 0.0;
    Options o;
    if (!Arg::FiniteNumber(L, 1, kUsage, number, false, &e) || !ReadOptions(L, kUsage, o, e))
        return false;
    const bool asian = OptionsAsian(o);
    const std::vector<Breakpoint> list =
        o.hasBreakpoints ? std::move(o.breakpoints) : asian ? List(kLargeAsian) : List(kLarge);
    const Breakpoint *found = Reached(list, number);
    if (found == nullptr) {
        PushText(L, BreakUp(L, number));
        return true;
    }
    const Breakpoint b = *found;
    const char *format = b.fractionDivisor > 1.0 && asian ? "%.2f" : "%.0f";
    PushText(L, Format(format, Quotient(b, number) / b.fractionDivisor) + Label(L, b));
    return true;
}

bool GetDefaultAbbreviationBreakpointsImpl(void *L, Arg::Error &e) {
    constexpr const char *kUsage =
        "Usage: local breakpoints = C_StringUtil.GetDefaultAbbreviationBreakpoints([locale])";
    int locale = ClientLocaleId();
    if (Lua::Type(L, 1) > Lua::TYPE_NIL) {
        const char *name = Lua::ToString(L, 1); // null for a value that is not a string or number
        if (name == nullptr)
            return Arg::Usage(L, 1, kUsage, &e);
        locale = LocaleId(name, true);
        if (locale == kNoLocale) {
            std::snprintf(e.text, sizeof e.text, "bad argument #1 to '?' (Invalid locale name '%s'. - %s)", name,
                          kUsage);
            e.arg = 0;
            return false;
        }
    }
    const std::vector<Breakpoint> list = IsAsian(locale) ? List(kNumberAsian) : List(kNumber);
    Lua::NewTable(L);
    int i = 0;
    for (const Breakpoint &b : list) {
        Lua::PushNumber(L, ++i);
        Lua::NewTable(L);
        Lua::SetFieldNumber(L, "breakpoint", b.breakpoint);
        Lua::SetFieldString(L, "abbreviation", b.abbreviation.c_str());
        Lua::SetFieldNumber(L, "significandDivisor", b.significandDivisor);
        Lua::SetFieldNumber(L, "fractionDivisor", b.fractionDivisor);
        Lua::SetFieldBool(L, "abbreviationIsGlobal", b.abbreviationIsGlobal);
        Lua::SetTable(L, -3);
    }
    return true;
}

void RegisterLuaFunctions() {
    g_breakUpLargeNumbers = CVar::Register("breakUpLargeNumbers", "Toggles using commas in large numbers", "0");
    Lua::RegisterGlobalFunction("BreakUpLargeNumbers", &Script_BreakUpLargeNumbers);
    Lua::RegisterGlobalFunction("AbbreviateNumbers", &Raising<&AbbreviateNumbersImpl>);
    Lua::RegisterGlobalFunction("AbbreviateLargeNumbers", &Raising<&AbbreviateLargeNumbersImpl>);
    Lua::RegisterTableFunction("C_StringUtil", "GetDefaultAbbreviationBreakpoints",
                               &Raising<&GetDefaultAbbreviationBreakpointsImpl>);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

std::vector<AbbreviationBreakpoint> DefaultAbbreviationBreakpoints() {
    return IsAsian(ClientLocaleId()) ? List(kNumberAsian) : List(kNumber);
}

std::string Abbreviate(void *L, const std::vector<AbbreviationBreakpoint> &list, double number) {
    const AbbreviationBreakpoint *found = Reached(list, number);
    if (found == nullptr)
        return Format("%.14g", number);
    const AbbreviationBreakpoint b = *found;
    return Format("%.14g", Quotient(b, number) / b.fractionDivisor) + Label(L, b);
}

bool ReadBreakpoint(void *L, int entry, const char *usage, AbbreviationBreakpoint &b, Arg::Error &e, bool nested) {
    const char *abbreviation = nullptr;
    if (!Arg::FieldFiniteNumber(L, entry, "breakpoint", usage, b.breakpoint, false, &e,
                                nested ? "breakpointData,breakpoint" : nullptr) ||
        !Arg::FieldString(L, entry, "abbreviation", usage, abbreviation, false, &e,
                          nested ? "breakpointData,abbreviation" : nullptr))
        return false;
    b.abbreviation = abbreviation;
    return Arg::FieldFiniteNumber(L, entry, "significandDivisor", usage, b.significandDivisor, false, &e,
                                  nested ? "breakpointData,significandDivisor" : nullptr) &&
           Arg::FieldFiniteNumber(L, entry, "fractionDivisor", usage, b.fractionDivisor, false, &e,
                                  nested ? "breakpointData,fractionDivisor" : nullptr) &&
           Arg::FieldBool(L, entry, "abbreviationIsGlobal", usage, b.abbreviationIsGlobal, true, &e,
                          nested ? "breakpointData,abbreviationIsGlobal" : nullptr);
}

bool ReadBreakpoints(void *L, int list, const char *usage, std::vector<AbbreviationBreakpoint> &out, Arg::Error &e,
                     bool nested) {
    const unsigned int count = Lua::ObjLen(L, list);
    for (unsigned int i = 1; i <= count; ++i) {
        Lua::PushNumber(L, i);
        Lua::GetTable(L, list);
        const int entry = Lua::GetTop(L);
        AbbreviationBreakpoint b;
        const bool ok = Lua::Type(L, entry) == Lua::TYPE_TABLE
                            ? ReadBreakpoint(L, entry, usage, b, e, nested)
                            : Arg::Usage(L, entry, usage, &e, nested ? "breakpointData" : nullptr);
        Lua::SetTop(L, entry - 1);
        if (!ok)
            return false;
        out.push_back(std::move(b));
    }
    return true;
}

} // namespace Localization::Numbers

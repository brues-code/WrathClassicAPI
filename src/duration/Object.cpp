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

// `C_DurationUtil.CreateDuration()` and `Enum.DurationTimeModifier`
// (DurationUtilDocumentation.lua, LuaDurationObjectAPIDocumentation.lua), the
// port of ClassicAPI's src/duration/Object.cpp. The object is C in retail, so
// what follows is retail's behaviour as ClassicAPI probed it in a 12.1.5
// client:
//
//   - The object is a userdata, tostring "LuaDurationObject: <address>",
//     getmetatable false. A span is a start time, a total and a mod rate.
//   - Elapsed is now - start clamped to [0, total]; remaining is total -
//     elapsed, so before the start it is the whole total. The percents are
//     0 to 1; a zero span is 100% elapsed, 0% remaining.
//   - HasStarted is now >= start, HasExpired now >= end, IsActive between
//     them. A fresh or Reset object (start 0, total 0) has started and
//     expired.
//   - SetTimeSpan with the end before the start keeps the start and a zero
//     total. SetTimeFromEnd sets the start to end - duration.
//   - modRate leaves every real-time answer alone. In base time the total is
//     total / modRate, kept at the span's anchor as 3.80 keeps it: from the
//     same start for SetTimeFromStart (1 s into a 4 s span at mod rate 2 has
//     1 s left of a 2 s total), up to the same end for SetTimeFromEnd. A mod
//     rate that is not more than 0 counts as 1.
//   - Copy is independent of the original; Reset does not reach a copy.
//
// Times are GetTime() seconds on GetTime()'s clock (time/Clock), so a span
// straddling the 2^32 ms wrap of that clock jumps exactly as GetTime() does.
//
// The Format* methods hand the value to a Text::NumericFormatter. The
// Evaluate* methods (3.80.2's 0x140D2C690 and siblings) hand it, as a float,
// to a curve of either kind, which pushes its value there: a number, or a
// ColorMixin. Not ported: SetClock / C_DurationUtil.CreateManualClock. There are no secret values, so
// HasSecretValues is always false.
//
// Each object is a full userdata object (lua/FullUserdata): it keeps fields
// (`d.name = 1`), its method names are read-only, and two values of one span
// are equal. Argument and method errors are raised as the generated readers
// raise them (lua/Arg).

#include "duration/Object.h"

#include "Game.h"
#include "curve/Curve.h"
#include "lua/Arg.h"
#include "lua/FullUserdata.h"
#include "text/NumericFormatter.h"
#include "time/Clock.h"

#include <cmath>
#include <cstdio>

namespace Duration::Object {

namespace Lua = Game::Lua;
namespace FU = Game::Lua::FullUserdata;

struct Span : FU::Object {
    double start = 0.0;
    double total = 0.0;
    double modRate = 1.0;
    bool fromEnd = false; // SetTimeFromEnd: base time keeps the end
};

void Retain(Span *s) { FU::Retain(s); }

void Release(Span *s) { FU::Release(s); }

namespace {

// Enum.DurationTimeModifier.
enum Modifier : int {
    MODIFIER_REAL_TIME = 0,
    MODIFIER_BASE_TIME = 1,
};

constexpr const char *kKey = "WrathClassicAPI.LuaDurationObject";

double Total(const Span &s, int m) { return m == MODIFIER_BASE_TIME ? s.total / s.modRate : s.total; }

double Start(const Span &s, int m) {
    return m == MODIFIER_BASE_TIME && s.fromEnd ? s.start + s.total - Total(s, m) : s.start;
}

double End(const Span &s, int m) { return Start(s, m) + Total(s, m); }

double Elapsed(const Span &s, int m, double now) {
    const double e = now - Start(s, m);
    const double total = Total(s, m);
    return e < 0.0 ? 0.0 : (e > total ? total : e);
}

double ElapsedPct(const Span &s, int m, double now) {
    const double total = Total(s, m);
    return total > 0.0 ? Elapsed(s, m, now) / total : 1.0;
}

double RemainingPct(const Span &s, int m, double now) {
    const double total = Total(s, m);
    return total > 0.0 ? (total - Elapsed(s, m, now)) / total : 0.0;
}

void Set(Span &s, double start, double total, double modRate, bool fromEnd = false) {
    s.start = start;
    s.total = total > 0.0 ? total : 0.0;
    s.modRate = modRate > 0.0 ? modRate : 1.0;
    s.fromEnd = fromEnd;
}

// ---- arguments ------------------------------------------------------------------

// The raise does not unwind C++ frames, so every caller returns right after.
void Usage(void *L, int arg, const char *usage) { Lua::Arg::Usage(L, arg, usage); }

Span *Self(void *L, const char *usage) {
    Span *s = ToSpan(L, 1);
    if (s == nullptr)
        Usage(L, 1, usage);
    return s;
}

// A finite number at `idx`; raises the usage error otherwise.
bool Number(void *L, int idx, const char *usage, double &out) {
    out = Lua::Type(L, idx) == Lua::TYPE_NUMBER ? Lua::ToNumber(L, idx) : NAN;
    if (std::isfinite(out))
        return true;
    Usage(L, idx, usage);
    return false;
}

// The optional mod rate at `idx`: 1 when nil, else a number (Set makes one
// that is not more than 0 into 1).
bool ModRate(void *L, int idx, const char *usage, double &out) {
    out = 1.0;
    if (Lua::Type(L, idx) <= Lua::TYPE_NIL)
        return true;
    return Number(L, idx, usage, out);
}

// The optional DurationTimeModifier at `idx`: RealTime when nil.
bool ModifierArg(void *L, int idx, const char *usage, int &out) {
    out = MODIFIER_REAL_TIME;
    if (Lua::Type(L, idx) <= Lua::TYPE_NIL)
        return true;
    const double n = Lua::Type(L, idx) == Lua::TYPE_NUMBER ? Lua::ToNumber(L, idx) : NAN;
    if (n == MODIFIER_REAL_TIME || n == MODIFIER_BASE_TIME) {
        out = static_cast<int>(n);
        return true;
    }
    Usage(L, idx, usage);
    return false;
}

// ---- the methods ----------------------------------------------------------------

// The getters that take a modifier: `self:Get...([modifier])`.
template <typename Answer> int Query(void *L, const char *usage, Answer answer) {
    Span *s = Self(L, usage);
    int m;
    if (s == nullptr || !ModifierArg(L, 2, usage, m))
        return 0;
    answer(*s, m, Time::Clock::NowSeconds());
    return 1;
}

int __cdecl Script_GetStartTime(void *L) {
    return Query(L, "Usage: local startTime = self:GetStartTime([modifier])",
                 [L](const Span &s, int m, double) { Lua::PushNumber(L, Start(s, m)); });
}

int __cdecl Script_GetEndTime(void *L) {
    return Query(L, "Usage: local endTime = self:GetEndTime([modifier])",
                 [L](const Span &s, int m, double) { Lua::PushNumber(L, End(s, m)); });
}

int __cdecl Script_GetTotalDuration(void *L) {
    return Query(L, "Usage: local totalDuration = self:GetTotalDuration([modifier])",
                 [L](const Span &s, int m, double) { Lua::PushNumber(L, Total(s, m)); });
}

int __cdecl Script_GetElapsedDuration(void *L) {
    return Query(L, "Usage: local elapsedDuration = self:GetElapsedDuration([modifier])",
                 [L](const Span &s, int m, double now) { Lua::PushNumber(L, Elapsed(s, m, now)); });
}

int __cdecl Script_GetRemainingDuration(void *L) {
    return Query(L, "Usage: local remainingDuration = self:GetRemainingDuration([modifier])",
                 [L](const Span &s, int m, double now) { Lua::PushNumber(L, Total(s, m) - Elapsed(s, m, now)); });
}

int __cdecl Script_GetElapsedPercent(void *L) {
    return Query(L, "Usage: local elapsedPercent = self:GetElapsedPercent([modifier])",
                 [L](const Span &s, int m, double now) { Lua::PushNumber(L, ElapsedPct(s, m, now)); });
}

int __cdecl Script_GetRemainingPercent(void *L) {
    return Query(L, "Usage: local remainingPercent = self:GetRemainingPercent([modifier])",
                 [L](const Span &s, int m, double now) { Lua::PushNumber(L, RemainingPct(s, m, now)); });
}

int __cdecl Script_HasStarted(void *L) {
    return Query(L, "Usage: local hasStarted = self:HasStarted([modifier])",
                 [L](const Span &s, int m, double now) { Lua::PushBool(L, now >= Start(s, m)); });
}

int __cdecl Script_HasExpired(void *L) {
    return Query(L, "Usage: local hasExpired = self:HasExpired([modifier])",
                 [L](const Span &s, int m, double now) { Lua::PushBool(L, now >= End(s, m)); });
}

int __cdecl Script_IsActive(void *L) {
    return Query(L, "Usage: local isActive = self:IsActive([modifier])", [L](const Span &s, int m, double now) {
        Lua::PushBool(L, now >= Start(s, m) && now < End(s, m));
    });
}

enum Property {
    PROPERTY_ELAPSED,
    PROPERTY_REMAINING,
    PROPERTY_TOTAL,
};

// `self:Format...Duration(formatter [, modifier])`: the formatter's text for
// the value, or its format error, raised as FormatNumber raises it. Both
// objects stay alive through the call: the arguments hold them.
int Format(void *L, const char *usage, const char *method, Property property) {
    Span *s = Self(L, usage);
    if (s == nullptr)
        return 0;
    Text::NumericFormatter::Formatter *f = Text::NumericFormatter::ToFormatter(L, 2);
    if (f == nullptr) {
        Usage(L, 2, usage);
        return 0;
    }
    int m;
    if (!ModifierArg(L, 3, usage, m))
        return 0;
    const double now = Time::Clock::NowSeconds();
    const double value = property == PROPERTY_ELAPSED   ? Elapsed(*s, m, now)
                         : property == PROPERTY_REMAINING ? Total(*s, m) - Elapsed(*s, m, now)
                                                          : Total(*s, m);
    if (Text::NumericFormatter::Format(L, f, value) == nullptr) {
        const char *msg = Lua::ToString(L, -1);
        char text[Lua::Arg::kErrorCap + 1];
        std::snprintf(text, sizeof text, "LuaDurationObject:%s(): %s", method, msg != nullptr ? msg : "?");
        Lua::Arg::RaiseMessage(L, text);
    }
    return 1;
}

int __cdecl Script_FormatElapsedDuration(void *L) {
    return Format(L, "Usage: local formatted = self:FormatElapsedDuration(formatter [, modifier])",
                  "FormatElapsedDuration", PROPERTY_ELAPSED);
}

int __cdecl Script_FormatRemainingDuration(void *L) {
    return Format(L, "Usage: local formatted = self:FormatRemainingDuration(formatter [, modifier])",
                  "FormatRemainingDuration", PROPERTY_REMAINING);
}

int __cdecl Script_FormatTotalDuration(void *L) {
    return Format(L, "Usage: local formatted = self:FormatTotalDuration(formatter [, modifier])", "FormatTotalDuration",
                  PROPERTY_TOTAL);
}

// `self:Evaluate...(curve [, modifier])`: the value through a required curve
// of either kind, read in that order. The curve stays on the stack, so it
// lives through the push.
int Evaluate(void *L, const char *usage, double (*value)(const Span &, int, double)) {
    Span *s = Self(L, usage);
    if (s == nullptr)
        return 0;
    const Curve::Base *curve = Curve::ToAny(L, 2);
    if (curve == nullptr) {
        Usage(L, 2, usage);
        return 0;
    }
    int m;
    if (!ModifierArg(L, 3, usage, m))
        return 0;
    curve->PushEvaluated(L, static_cast<float>(value(*s, m, Time::Clock::NowSeconds())));
    return 1;
}

int __cdecl Script_EvaluateElapsedDuration(void *L) {
    return Evaluate(L, "Usage: local result = self:EvaluateElapsedDuration(curve [, modifier])",
                    [](const Span &s, int m, double now) { return Elapsed(s, m, now); });
}

int __cdecl Script_EvaluateRemainingDuration(void *L) {
    return Evaluate(L, "Usage: local result = self:EvaluateRemainingDuration(curve [, modifier])",
                    [](const Span &s, int m, double now) { return Total(s, m) - Elapsed(s, m, now); });
}

int __cdecl Script_EvaluateTotalDuration(void *L) {
    return Evaluate(L, "Usage: local result = self:EvaluateTotalDuration(curve [, modifier])",
                    [](const Span &s, int m, double) { return Total(s, m); });
}

int __cdecl Script_EvaluateElapsedPercent(void *L) {
    return Evaluate(L, "Usage: local result = self:EvaluateElapsedPercent(curve [, modifier])",
                    [](const Span &s, int m, double now) { return ElapsedPct(s, m, now); });
}

int __cdecl Script_EvaluateRemainingPercent(void *L) {
    return Evaluate(L, "Usage: local result = self:EvaluateRemainingPercent(curve [, modifier])",
                    [](const Span &s, int m, double now) { return RemainingPct(s, m, now); });
}

int __cdecl Script_IsZero(void *L) {
    Span *s = Self(L, "Usage: local isZero = self:IsZero()");
    if (s == nullptr)
        return 0;
    Lua::PushBool(L, s->total == 0.0);
    return 1;
}

int __cdecl Script_GetModRate(void *L) {
    Span *s = Self(L, "Usage: local modRate = self:GetModRate()");
    if (s == nullptr)
        return 0;
    Lua::PushNumber(L, s->modRate);
    return 1;
}

// Nil: the default clock, GetTime().
int __cdecl Script_GetClock(void *L) {
    if (Self(L, "Usage: local clock = self:GetClock()") == nullptr)
        return 0;
    Lua::PushNil(L);
    return 1;
}

int __cdecl Script_GetClockTime(void *L) {
    if (Self(L, "Usage: local clockTime = self:GetClockTime()") == nullptr)
        return 0;
    Lua::PushNumber(L, Time::Clock::NowSeconds());
    return 1;
}

int __cdecl Script_HasSecretValues(void *L) {
    if (Self(L, "Usage: local hasSecretValues = self:HasSecretValues()") == nullptr)
        return 0;
    Lua::PushBool(L, false);
    return 1;
}

int __cdecl Script_SetTimeFromStart(void *L) {
    constexpr const char *kUsage = "Usage: self:SetTimeFromStart(startTime, duration [, modRate])";
    Span *s = Self(L, kUsage);
    double start, duration, modRate;
    if (s == nullptr || !Number(L, 2, kUsage, start) || !Number(L, 3, kUsage, duration) ||
        !ModRate(L, 4, kUsage, modRate))
        return 0;
    Set(*s, start, duration, modRate);
    return 0;
}

int __cdecl Script_SetTimeFromEnd(void *L) {
    constexpr const char *kUsage = "Usage: self:SetTimeFromEnd(endTime, duration [, modRate])";
    Span *s = Self(L, kUsage);
    double end, duration, modRate;
    if (s == nullptr || !Number(L, 2, kUsage, end) || !Number(L, 3, kUsage, duration) ||
        !ModRate(L, 4, kUsage, modRate))
        return 0;
    if (duration < 0.0)
        duration = 0.0;
    Set(*s, end - duration, duration, modRate, /*fromEnd=*/true);
    return 0;
}

// Takes no mod rate, so the span has none.
int __cdecl Script_SetTimeSpan(void *L) {
    constexpr const char *kUsage = "Usage: self:SetTimeSpan(startTime, endTime)";
    Span *s = Self(L, kUsage);
    double start, end;
    if (s == nullptr || !Number(L, 2, kUsage, start) || !Number(L, 3, kUsage, end))
        return 0;
    Set(*s, start, end - start, 1.0);
    return 0;
}

int __cdecl Script_Reset(void *L) {
    if (Span *s = Self(L, "Usage: self:Reset()"))
        Set(*s, 0.0, 0.0, 1.0);
    return 0;
}

// Reset plus retail's secret flag and clock, neither of which exists here.
int __cdecl Script_SetToDefaults(void *L) {
    if (Span *s = Self(L, "Usage: self:SetToDefaults()"))
        Set(*s, 0.0, 0.0, 1.0);
    return 0;
}

int __cdecl Script_Assign(void *L) {
    constexpr const char *kUsage = "Usage: self:Assign(other)";
    Span *s = Self(L, kUsage);
    if (s == nullptr)
        return 0;
    const Span *other = ToSpan(L, 2);
    if (other == nullptr) {
        Usage(L, 2, kUsage);
        return 0;
    }
    Set(*s, other->start, other->total, other->modRate, other->fromEnd);
    return 0;
}

int __cdecl Script_Copy(void *L) {
    Span *s = Self(L, "Usage: local copy = self:Copy()");
    if (s == nullptr)
        return 0;
    Span *copy = new Span;
    Set(*copy, s->start, s->total, s->modRate, s->fromEnd);
    Push(L, copy);
    return 1;
}

int __cdecl Script_CreateDuration(void *L) {
    Push(L, new Span);
    return 1;
}

const Lua::Boxed::Method kMethods[] = {
    {"Assign", &Script_Assign},
    {"Copy", &Script_Copy},
    {"EvaluateElapsedDuration", &Script_EvaluateElapsedDuration},
    {"EvaluateElapsedPercent", &Script_EvaluateElapsedPercent},
    {"EvaluateRemainingDuration", &Script_EvaluateRemainingDuration},
    {"EvaluateRemainingPercent", &Script_EvaluateRemainingPercent},
    {"EvaluateTotalDuration", &Script_EvaluateTotalDuration},
    {"FormatElapsedDuration", &Script_FormatElapsedDuration},
    {"FormatRemainingDuration", &Script_FormatRemainingDuration},
    {"FormatTotalDuration", &Script_FormatTotalDuration},
    {"GetClock", &Script_GetClock},
    {"GetClockTime", &Script_GetClockTime},
    {"GetElapsedDuration", &Script_GetElapsedDuration},
    {"GetElapsedPercent", &Script_GetElapsedPercent},
    {"GetEndTime", &Script_GetEndTime},
    {"GetModRate", &Script_GetModRate},
    {"GetRemainingDuration", &Script_GetRemainingDuration},
    {"GetRemainingPercent", &Script_GetRemainingPercent},
    {"GetStartTime", &Script_GetStartTime},
    {"GetTotalDuration", &Script_GetTotalDuration},
    {"HasExpired", &Script_HasExpired},
    {"HasSecretValues", &Script_HasSecretValues},
    {"HasStarted", &Script_HasStarted},
    {"IsActive", &Script_IsActive},
    {"IsZero", &Script_IsZero},
    {"Reset", &Script_Reset},
    {"SetTimeFromEnd", &Script_SetTimeFromEnd},
    {"SetTimeFromStart", &Script_SetTimeFromStart},
    {"SetTimeSpan", &Script_SetTimeSpan},
    {"SetToDefaults", &Script_SetToDefaults},
};

const Lua::EnumIntegerEntry kModifiers[] = {
    {"RealTime", MODIFIER_REAL_TIME},
    {"BaseTime", MODIFIER_BASE_TIME},
};

void RegisterLuaFunctions() {
    FU::CreateClass(Lua::State(), kKey, "LuaDurationObject", kMethods);
    Lua::RegisterTableFunction("C_DurationUtil", "CreateDuration", &Script_CreateDuration);
    Lua::RegisterIntegerEnum("Enum", "DurationTimeModifier", kModifiers,
                             static_cast<int>(sizeof(kModifiers) / sizeof(kModifiers[0])));
}

// Pure Lua objects: both states have them.
const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterLuaFunctions};

} // namespace

Span *ToSpan(void *L, int idx) { return static_cast<Span *>(FU::To(L, idx, kKey)); }

void Push(void *L, Span *s) { FU::Push(L, kKey, s); }

void PushFromMs(void *L, uint32_t startMs, uint32_t endMs) {
    Span *s = new Span;
    Set(*s, startMs * 0.001, static_cast<int32_t>(endMs - startMs) * 0.001, 1.0);
    Push(L, s);
}

double ElapsedPercent(const Span *s) { return ElapsedPct(*s, MODIFIER_REAL_TIME, Time::Clock::NowSeconds()); }

double RemainingPercent(const Span *s) { return RemainingPct(*s, MODIFIER_REAL_TIME, Time::Clock::NowSeconds()); }

} // namespace Duration::Object

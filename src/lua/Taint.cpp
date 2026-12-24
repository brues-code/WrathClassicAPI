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

#include "lua/Taint.h"

#include "Offsets.h"

#include <cstdint>

namespace Game::Lua::Taint {

namespace {

template <typename T> T &Global(uintptr_t address) { return *reinterpret_cast<T *>(address); }

const char *&Tainted() { return Global<const char *>(Offsets::VAR_LUA_TAINTED); }
int &Expected() { return Global<int>(Offsets::VAR_LUA_TAINT_EXPECTED); }
bool ClosureTainted() { return Global<int>(Offsets::VAR_LUA_TAINTED_CLOSURE) != 0; }

} // namespace

const char *Enter(bool secure) {
    const char *const saved = Tainted();
    if (++Expected() != 0 && secure && !ClosureTainted())
        Tainted() = nullptr;
    return saved;
}

const char *EnterAs(const char *taint) {
    const char *const saved = Tainted();
    if (++Expected() != 0 && !ClosureTainted())
        Tainted() = taint;
    return saved;
}

void Leave(const char *saved) {
    if (Expected() != 0 && !ClosureTainted())
        Tainted() = saved;
    if (--Expected() <= 0)
        Expected() = 0;
}

void Take(const char *taint) {
    if (taint != nullptr && Expected() != 0 && !ClosureTainted())
        Tainted() = taint;
}

void SetValue(void *L, int idx, const char *taint) {
    using SetValueTaint_t = void(__cdecl *)(void *L, int idx, const char *taint);
    reinterpret_cast<SetValueTaint_t>(Offsets::LUA_SET_VALUE_TAINT)(L, idx, taint);
}

} // namespace Game::Lua::Taint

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

#include "lua/MixinTable.h"

#include "Game.h"
#include "baselib/Mixin.h"

namespace Game::Lua::MixinTable {

void Push(void *L, const char *name, int nFields) {
    CreateTable(L, 0, nFields);
    const int t = GetTop(L);
    GetGlobal(L, name);
    if (Type(L, -1) == TYPE_TABLE)
        BaseLib::Mixin::Into(L, t, t + 1);
    SetTop(L, t);
}

void PushColor(void *L, uint32_t argb) {
    const auto channel = [argb](int shift) {
        return static_cast<float>((argb >> shift) & 0xFF) * (1.0f / 255.0f);
    };
    Push(L, "ColorMixin", 4);
    SetFieldNumber(L, "r", channel(16));
    SetFieldNumber(L, "g", channel(8));
    SetFieldNumber(L, "b", channel(0));
    SetFieldNumber(L, "a", channel(24));
}

} // namespace Game::Lua::MixinTable

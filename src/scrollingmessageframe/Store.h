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

#include "Game.h"

// Per-frame Lua tables kept in the registry: registry[storeKey][frameTable].
// The registry belongs to the Lua state, so a /reload or a glue visit starts
// with empty stores and nothing in C++ needs clearing.
namespace ScrollingMessageFrame::Store {

// Pushes the table of the frame whose Lua table is at absolute stack slot
// `frame`, or nil when it has none and `create` is false.
inline void PushFrameTable(void *L, const char *storeKey, int frame, bool create) {
    using namespace Game::Lua;
    GetField(L, REGISTRY_INDEX, storeKey); // [store]
    if (Type(L, -1) != TYPE_TABLE) {
        SetTop(L, -2);
        if (!create) {
            PushNil(L);
            return;
        }
        NewTable(L);
        PushValue(L, -1);
        SetField(L, REGISTRY_INDEX, storeKey);
    }
    PushValue(L, frame);
    RawGet(L, -2); // [store, table]
    if (Type(L, -1) != TYPE_TABLE && create) {
        SetTop(L, -2);
        NewTable(L);
        PushValue(L, frame);
        PushValue(L, -2);
        RawSet(L, -4); // store[frame] = table
    }
    Remove(L, -2); // [table]
}

} // namespace ScrollingMessageFrame::Store

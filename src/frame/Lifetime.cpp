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

#include "frame/Lifetime.h"

#include "Game.h"
#include "Offsets.h"

namespace Frame::Lifetime {

namespace {

OnDestroyed *g_head = nullptr;

using Destructor_t = void(__fastcall *)(void *frame, void *edx);
Destructor_t g_destructor = nullptr;

void __fastcall Destructor_h(void *frame, void *edx) {
    for (OnDestroyed *s = g_head; s != nullptr; s = s->next)
        s->fn(frame);
    g_destructor(frame, edx);
}

const Game::HookAutoRegister _destructorHook{Offsets::FUN_SIMPLEFRAME_DESTRUCTOR,
                                             reinterpret_cast<void *>(&Destructor_h),
                                             reinterpret_cast<void **>(&g_destructor)};

} // namespace

OnDestroyed::OnDestroyed(Fn f) : fn(f), next(g_head) { g_head = this; }

} // namespace Frame::Lifetime

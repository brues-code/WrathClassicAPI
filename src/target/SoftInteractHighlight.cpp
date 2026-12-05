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

// The soft-interact highlight: `softinteract` glows as the object under the
// cursor does, while the player can use it from where they stand. Units and
// game objects alike. `softenemy` / `softfriend` get no glow; they get the
// soft circle and name (SoftTargetCircle, SoftTargetName). No cvar of its
// own: it follows SoftTargetInteract, and the engine's own switches for the
// target's and the mouseover's glow (the interface shown, or unitHighlights).
//
// 3.80.2 does the same: its per-frame soft check (FUN_1405e1900) sets a
// highlight bit on the soft interact while it is usable and clears it when
// that stops or the soft interact moves on, with the call the mouseover's
// glow makes, so the look is the mouseover's.
//
// Here that is CGObject_C::ShowHighlight with type 2, past the engine's
// target (0) and mouseover (1), so neither of those leaving takes the soft
// glow, nor the reverse: the emissive goes dark only once no type is left.
// ShowHighlight runs every frame, not only on a change, so a model loaded or
// swapped after the pick lights too.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "object/Object.h"
#include "target/SoftInteract.h"
#include "tick/FrameTick.h"

#include <cstdint>

namespace Target::SoftInteractHighlight {

namespace {

using Highlight_t = void(__thiscall *)(void *object, char type);

constexpr char kType = Offsets::HIGHLIGHT_SOFT_INTERACT;

// The lit GUID, 0 for none.
uint64_t g_lit = 0;

// 0x00513CF0's test.
bool Allowed() {
    if (Object::ReadGlobal<int>(Offsets::VAR_UI_VISIBLE) != 0)
        return true;
    const auto cvar = Object::ReadGlobal<CVar::Handle>(Offsets::VAR_CVAR_UNIT_HIGHLIGHTS);
    return cvar != nullptr && CVar::Int(cvar) != 0;
}

void OnFrameTick() {
    if (!Object::InWorld()) {
        g_lit = 0;
        return;
    }
    const uint64_t lit = SoftInteract::Usable() && Allowed() ? SoftInteract::Get() : 0;
    if (lit != g_lit) {
        if (void *old = g_lit != 0 ? Object::ByGuid(g_lit, Offsets::OBJ_FLAGS_OBJECT) : nullptr)
            reinterpret_cast<Highlight_t>(Offsets::FUN_CGOBJECT_HIDE_HIGHLIGHT)(old, kType);
        g_lit = lit;
    }
    if (void *object = lit != 0 ? Object::ByGuid(lit, Offsets::OBJ_FLAGS_OBJECT) : nullptr)
        reinterpret_cast<Highlight_t>(Offsets::FUN_CGOBJECT_SHOW_HIGHLIGHT)(object, kType);
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrameTick};

} // namespace

} // namespace Target::SoftInteractHighlight

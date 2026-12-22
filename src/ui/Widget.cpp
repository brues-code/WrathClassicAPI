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

// C_Widget, as 3.80 has it (FUN_141BBA410 / 460 / 4B0): each takes any value
// and is true when it is a UI object of a kind, checked as the client's own
// methods check `self`, without raising.
//
//   IsWidget(value)            a region: a frame, texture or font string
//                              (3.80's anchor loader's "non-region" type)
//   IsFrameWidget(value)       a frame
//   IsRenderableWidget(value)  a region that is not a frame: a texture or
//                              font string
//
// Animations, animation groups and Font objects are none of these.

#include "Game.h"
#include "Offsets.h"
#include "ui/FrameObject.h"

namespace UI::Widget {

namespace {

bool Is(void *L, uintptr_t typeVar) {
    return UI::FrameObject::Resolve(L, 1, UI::FrameObject::TypeId(typeVar)) != nullptr;
}

int __cdecl Script_IsWidget(void *L) {
    Game::Lua::PushBool(L, Is(L, Offsets::VAR_SCRIPTREGION_OBJECT_TYPE));
    return 1;
}

int __cdecl Script_IsFrameWidget(void *L) {
    Game::Lua::PushBool(L, Is(L, Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE));
    return 1;
}

int __cdecl Script_IsRenderableWidget(void *L) {
    Game::Lua::PushBool(L, Is(L, Offsets::VAR_SCRIPTREGION_OBJECT_TYPE) &&
                               !Is(L, Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE));
    return 1;
}

void Register() {
    Game::Lua::RegisterTableFunction("C_Widget", "IsWidget", &Script_IsWidget);
    Game::Lua::RegisterTableFunction("C_Widget", "IsFrameWidget", &Script_IsFrameWidget);
    Game::Lua::RegisterTableFunction("C_Widget", "IsRenderableWidget", &Script_IsRenderableWidget);
}

const Game::ModuleAutoRegister _autoreg{&Register};
const Game::GlueModuleAutoRegister _glue{&Register};

} // namespace

} // namespace UI::Widget

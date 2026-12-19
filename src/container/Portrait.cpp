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

// SetBagPortraitTexture(texture, bagIndex), as 3.80.2's C_Container has it
// (FUN_140BEA1B0, WowClassicGM-China.exe 3.80.2.69496): its argument readers
// and errors, then what 3.3.5's own SetBagPortraitTexture does (0x005D7180).
// For a bag (1..4, and 5..11 while a banker is open) it clears the texture,
// then puts the round portrait of the bag's icon on it; an empty bag slot
// leaves it cleared. Any other bagIndex does nothing.

#include "Game.h"
#include "Offsets.h"
#include "container/Bag.h"
#include "item/Instance.h"
#include "lua/Arg.h"
#include "ui/FrameObject.h"

#include <cstdint>

namespace Container::Portrait {

namespace {

using SetTexture_t = int(__thiscall *)(void *texture, void *handle);
using SetPortraitToTexture_t = void(__cdecl *)(void *texture, const char *path);

int __cdecl Script_SetBagPortraitTexture(void *L) {
    static const char kUsage[] = "Usage: C_Container.SetBagPortraitTexture(texture, bagIndex)";
    void *texture = UI::FrameObject::Resolve(L, 1, UI::FrameObject::TypeId(Offsets::VAR_TEXTURE_OBJECT_TYPE));
    if (texture == nullptr) {
        Game::Lua::Arg::Usage(L, 1, kUsage);
        return 0;
    }
    const int bagID = Bag::BagArg(L, 2, kUsage);
    if (bagID < 1 || bagID > Offsets::LAST_BANK_BAG_ID)
        return 0;
    reinterpret_cast<SetTexture_t>(Offsets::FUN_TEXTURE_SET_TEXTURE)(texture, nullptr);
    Bag::View view;
    if (!Bag::ViewFor(bagID, view))
        return 0;
    char path[260];
    Item::Instance::IconPath(view.bag, path, sizeof path);
    reinterpret_cast<SetPortraitToTexture_t>(Offsets::FUN_SET_PORTRAIT_TO_TEXTURE)(texture, path);
    return 0;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_Container", "SetBagPortraitTexture", &Script_SetBagPortraitTexture);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Container::Portrait

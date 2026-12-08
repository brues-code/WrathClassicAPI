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

// `C_NamePlate.SetNamePlateSize(width, height)` / `GetNamePlateSize()`, as
// 3.80.2 has them (FUN_140d4b420 / FUN_140d4b330): Set stores the two numbers
// as given, with no clamp, and resizes every live plate at once; every plate
// takes the size when a unit acquires it (FUN_1419b51b0). The plate is the
// area the cursor finds it in, and 3.80.2's interface fills it with the unit
// frame (Blizzard_NamePlateBase: UnitFrame:SetAllPoints), so what is drawn
// follows the size. A Set lasts until the client closes, /reload included.
// A missing or non-number argument raises the usage error at that argument.
//
// 3.3.5 draws the plate's contents itself: CGNamePlateFrame::Initialize
// sizes the plate from VAR_NAMEPLATE_WIDTH / HEIGHT (layout units) and lays
// the health bar, cast bar and level text out from the same two. Set writes
// the size there, converted the way Script SetWidth converts, and lays each
// live plate out again as an acquire does (Initialize, then the cast bar).
// The conversion follows the screen's aspect, so a new display size
// (DISPLAY_SIZE_CHANGED) converts and lays out again. Before any Set, Get
// returns the engine's size in UI units.

#include "Game.h"
#include "Offsets.h"
#include "event/SignalHook.h"
#include "nameplate/Plates.h"
#include "object/Object.h"
#include "ui/Units.h"

#include <cstdint>

namespace NamePlate::Size {

namespace {

constexpr const char kSetUsage[] = "Usage: C_NamePlate.SetNamePlateSize(width, height)";

// The size a script set, in UI units.
bool g_set = false;
float g_width = 0.0f;
float g_height = 0.0f;

float &EngineSize(uintptr_t address) { return *reinterpret_cast<float *>(address); }

// Writes the set size into the engine's two floats and lays every live
// plate out again from them.
void Apply() {
    if (!g_set || !UI::Units::Ready())
        return;
    EngineSize(Offsets::VAR_NAMEPLATE_WIDTH) = UI::Units::ToLayout(g_width);
    EngineSize(Offsets::VAR_NAMEPLATE_HEIGHT) = UI::Units::ToLayout(g_height);

    using Initialize_t = void(__thiscall *)(void *plate, void *unit);
    using UpdateCastBars_t = void(__thiscall *)(void *unit, uint32_t timeMs);
    const uint32_t now = reinterpret_cast<uint32_t(__cdecl *)()>(Offsets::FUN_OS_GET_ASYNC_TIME_MS)();
    ForEachShown([now](const uint8_t *plate, uint64_t guid) {
        void *unit = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT);
        reinterpret_cast<Initialize_t>(Offsets::FUN_NAMEPLATE_INITIALIZE)(const_cast<uint8_t *>(plate), unit);
        reinterpret_cast<UpdateCastBars_t>(Offsets::FUN_UNIT_UPDATE_SPELL_CAST_BARS)(unit, now);
    });
}

const Event::SignalHook::AutoObserve _display{Offsets::EVENT_DISPLAY_SIZE_CHANGED, &Apply};

int __cdecl Script_GetNamePlateSize(void *L) {
    if (g_set) {
        Game::Lua::PushNumber(L, g_width);
        Game::Lua::PushNumber(L, g_height);
    } else {
        Game::Lua::PushNumber(L, UI::Units::ToUi(EngineSize(Offsets::VAR_NAMEPLATE_WIDTH)));
        Game::Lua::PushNumber(L, UI::Units::ToUi(EngineSize(Offsets::VAR_NAMEPLATE_HEIGHT)));
    }
    return 2;
}

int __cdecl Script_SetNamePlateSize(void *L) {
    for (int arg = 1; arg <= 2; ++arg)
        if (!Game::Lua::IsNumber(L, arg))
            return Game::Lua::ArgError(L, arg, kSetUsage);
    const auto width = static_cast<float>(Game::Lua::ToNumber(L, 1));
    const auto height = static_cast<float>(Game::Lua::ToNumber(L, 2));
    if (g_set && width == g_width && height == g_height)
        return 0;
    g_set = true;
    g_width = width;
    g_height = height;
    Apply();
    return 0;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterTableFunction("C_NamePlate", "GetNamePlateSize", &Script_GetNamePlateSize);
    Game::Lua::RegisterTableFunction("C_NamePlate", "SetNamePlateSize", &Script_SetNamePlateSize);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace NamePlate::Size

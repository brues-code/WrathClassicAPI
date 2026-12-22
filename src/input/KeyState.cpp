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

// IsKeyDown(keyOrMouseName [, excludeCurrentBindingState]), as 3.80 has it
// (0x141B6DF50; ClassicAPI's docs/notes/gamepad-input-region-api-3802.md §1):
//   1. a key name answers whether that key is held, a boolean;
//   2. any other name that is a mouse button answers whether it is held;
//   3. anything else returns nothing.
// A first argument that is not a string raises the usage error.
//
// Keys: 3.80's name parser (FUN_140596500) is this client's
// ParseKeyNameToKeyCode (FUN_PARSE_KEY_NAME) with a few more names. LMETA,
// RMETA, OEMCOMMA, OEMPERIOD and OEM1..OEM8 are keys this client never holds
// (it gives those keys their characters, so IsKeyDown(";") reads one), and
// F<n> is a key only for n 1..19. There is no bare SHIFT, CTRL or ALT. A
// single character keeps its case, and letters are held upper case.
//
// The held state is CGGameUI::IsKeyDown, as 3.80's: while a key binding runs,
// a modifier the binding was pressed with reads up. With the second argument
// true, EventIsKeyDown reads every key as it is held.
//
// Mouse buttons: 3.80's parser (FUN_140597C00) is this client's
// StringToMouseButton with Button1, Button2 and Button3 for the left, right
// and middle buttons.
//
// 3.80 also refuses non-modifier keys to tainted code while a forbidden edit
// box has focus; this client has no forbidden edit boxes.

#include "Game.h"
#include "Offsets.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace Input::KeyState {

namespace {

constexpr const char *kUsage = "Usage: IsKeyDown(keyOrMouseName [, excludeCurrentBindingState])";

using IsKeyDown_t = int(__cdecl *)(int key);
using IsButtonDown_t = bool(__cdecl *)(uint32_t button);

int ParseKeyName(const char *name) {
    const uint32_t fn = Offsets::FUN_PARSE_KEY_NAME;
    int code;
    __asm {
        mov esi, name
        call fn
        mov code, eax
    }
    return code;
}

uint32_t ParseMouseButton(const char *name) {
    const uint32_t fn = Offsets::FUN_STRING_TO_MOUSE_BUTTON;
    uint32_t button;
    __asm {
        mov esi, name
        call fn
        mov button, eax
    }
    return button;
}

// A name 3.80 knows as a key that this client never holds.
bool IsNeverHeld(const char *name) {
    if (_stricmp(name, "LMETA") == 0 || _stricmp(name, "RMETA") == 0 || _stricmp(name, "OEMCOMMA") == 0 ||
        _stricmp(name, "OEMPERIOD") == 0)
        return true;
    if (_strnicmp(name, "OEM", 3) != 0)
        return false;
    const long n = std::strtol(name + 3, nullptr, 10);
    return n >= 1 && n <= 8;
}

enum class Kind { Unknown, Never, Key };

Kind ParseKey(const char *name, int &code) {
    if (IsNeverHeld(name))
        return Kind::Never;
    // The parser reads any number after an `F`; 3.80 knows F1..F19.
    if (name[0] == 'F' && name[1] != '\0') {
        const long n = std::strtol(name + 1, nullptr, 10);
        if (n < 1 || n > 19)
            return Kind::Unknown;
    }
    code = ParseKeyName(name);
    return code < 0 ? Kind::Unknown : Kind::Key;
}

uint32_t ParseButton(const char *name) {
    if (_stricmp(name, "Button1") == 0)
        return ParseMouseButton("LeftButton");
    if (_stricmp(name, "Button2") == 0)
        return ParseMouseButton("RightButton");
    if (_stricmp(name, "Button3") == 0)
        return ParseMouseButton("MiddleButton");
    return ParseMouseButton(name);
}

int __cdecl Script_IsKeyDown(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, kUsage);
        return 0;
    }
    const char *name = Game::Lua::ToString(L, 1);
    const bool exclude = Game::Lua::ToBoolean(L, 2) != 0;

    int code = 0;
    switch (ParseKey(name, code)) {
    case Kind::Never:
        Game::Lua::PushBool(L, false);
        return 1;
    case Kind::Key: {
        const uintptr_t fn = exclude ? Offsets::FUN_EVENT_IS_KEY_DOWN : Offsets::FUN_GAMEUI_IS_KEY_DOWN;
        Game::Lua::PushBool(L, reinterpret_cast<IsKeyDown_t>(fn)(code) != 0);
        return 1;
    }
    case Kind::Unknown:
        break;
    }

    const uint32_t button = ParseButton(name);
    if (button == 0)
        return 0;
    Game::Lua::PushBool(L, reinterpret_cast<IsButtonDown_t>(Offsets::FUN_EVENT_IS_BUTTON_DOWN)(button));
    return 1;
}

void RegisterLuaFunctions() { Game::Lua::RegisterGlobalFunction("IsKeyDown", &Script_IsKeyDown); }

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};

} // namespace

} // namespace Input::KeyState

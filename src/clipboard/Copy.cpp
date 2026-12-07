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

// `length = CopyToClipboard(text [, removeMarkup])`, as 3.80.2 has it
// (0x141b6d220), except that it is not protected: addon code may call it.
//
//   - `text` must be a string or a number, else "Usage: CopyToClipboard(
//     "string" [, removeMarkup])".
//   - `removeMarkup` true strips the escape codes an edit box's Ctrl+C strips
//     (GxuFontStripEscapeCodes with mask 0x1500): colors and link markers
//     go and the visible text stays.
//   - returns the byte length of the text put on the clipboard (the stripped
//     text's when removeMarkup is set). Like 3.80.2 it does not report a
//     clipboard the OS refused.
//
// The text goes through the engine's OsClipboardPutString, so it reaches the
// clipboard as Unicode (clipboard/Unicode.cpp).

#include "Game.h"
#include "Offsets.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace Clipboard::Copy {

namespace {

using StripEscapeCodes_t = const char *(__cdecl *)(const char *text, uint32_t length, uint32_t mask,
                                                   char *out, uint32_t outSize);
using PutString_t = int(__cdecl *)(const char *utf8);

int __cdecl Script_CopyToClipboard(void *L) {
    if (!Game::Lua::IsString(L, 1)) {
        Game::Lua::Error(L, "Usage: CopyToClipboard(\"string\" [, removeMarkup])");
        return 0;
    }
    const unsigned length = Game::Lua::StrLen(L, 1);
    const char *text = Game::Lua::ToString(L, 1);
    const auto put = reinterpret_cast<PutString_t>(Offsets::FUN_OS_CLIPBOARD_PUT_STRING);

    if (Game::Lua::ToBoolean(L, 2) == 0) {
        put(text);
        Game::Lua::PushNumber(L, static_cast<double>(length));
        return 1;
    }

    std::string stripped(static_cast<size_t>(length) + 1, '\0');
    reinterpret_cast<StripEscapeCodes_t>(Offsets::FUN_GXU_FONT_STRIP_ESCAPE_CODES)(
        text, length, Offsets::GXU_STRIP_MASK_COPY, stripped.data(), static_cast<uint32_t>(stripped.size()));
    put(stripped.c_str());
    Game::Lua::PushNumber(L, static_cast<double>(std::strlen(stripped.c_str())));
    return 1;
}

void RegisterLuaFunctions() {
    Game::Lua::RegisterGlobalFunction("CopyToClipboard", &Script_CopyToClipboard);
}

const Game::ModuleAutoRegister _autoreg{&RegisterLuaFunctions};
const Game::GlueModuleAutoRegister _autoregGlue{&RegisterLuaFunctions};

} // namespace

} // namespace Clipboard::Copy

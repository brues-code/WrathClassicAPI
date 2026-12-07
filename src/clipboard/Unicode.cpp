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

// The engine's clipboard pair, replaced so text round-trips in Unicode.
//
// IOsClipboardGetString / IOsClipboardPutString go through CF_TEXT in the
// ANSI code page, so any character outside it (Cyrillic on a Western system,
// CJK, most symbols) reads back as '?'. Both are replaced, not wrapped: they
// read and write CF_UNICODETEXT and convert to and from the engine's UTF-8.
// Windows still synthesizes CF_TEXT for programs that ask for it.
//
// Every engine path reaches the clipboard through these two (edit-box Ctrl+C,
// Ctrl+X, Ctrl+V, and CopyToClipboard here), so they all get the fix.

#include "Game.h"
#include "Offsets.h"

#include <cstdint>

#include <windows.h>

namespace Clipboard::Unicode {

namespace {

using SMemAlloc_t = void *(__stdcall *)(uint32_t size, const char *file, int line, uint32_t flags);
using GetString_t = char *(__cdecl *)(HWND window);
using PutString_t = int(__cdecl *)(const char *utf8, HWND window);

GetString_t g_getOriginal = nullptr;
PutString_t g_putOriginal = nullptr;

// The caller frees the result with SMemFree (OsClipboardFreeString), so it is
// SMemAlloc'd like the engine's own.
char *__cdecl GetString_h(HWND window) {
    if (!OpenClipboard(window))
        return nullptr;

    char *result = nullptr;
    if (HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
        if (const auto *wide = static_cast<const wchar_t *>(GlobalLock(data))) {
            const int size = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
            if (size > 0) {
                result = static_cast<char *>(reinterpret_cast<SMemAlloc_t>(Offsets::FUN_STORM_SMEM_ALLOC)(
                    static_cast<uint32_t>(size), __FILE__, __LINE__, 0));
                if (result != nullptr)
                    WideCharToMultiByte(CP_UTF8, 0, wide, -1, result, size, nullptr, nullptr);
            }
            GlobalUnlock(data);
        }
    }

    CloseClipboard();
    return result;
}

int __cdecl PutString_h(const char *utf8, HWND window) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    if (length <= 0)
        return 0;

    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, static_cast<SIZE_T>(length) * sizeof(wchar_t));
    if (memory == nullptr)
        return 0;
    auto *wide = static_cast<wchar_t *>(GlobalLock(memory));
    if (wide == nullptr) {
        GlobalFree(memory);
        return 0;
    }
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide, length);
    GlobalUnlock(memory);

    if (!OpenClipboard(window)) {
        GlobalFree(memory);
        return 0;
    }
    if (!EmptyClipboard() || SetClipboardData(CF_UNICODETEXT, memory) == nullptr) {
        CloseClipboard();
        GlobalFree(memory);
        return 0;
    }
    CloseClipboard(); // the clipboard owns `memory` now
    return 1;
}

const Game::HookAutoRegister _hookGet{Offsets::FUN_OS_CLIPBOARD_GET_STRING_IMPL,
                                      reinterpret_cast<void *>(&GetString_h),
                                      reinterpret_cast<void **>(&g_getOriginal)};
const Game::HookAutoRegister _hookPut{Offsets::FUN_OS_CLIPBOARD_PUT_STRING_IMPL,
                                      reinterpret_cast<void *>(&PutString_h),
                                      reinterpret_cast<void **>(&g_putOriginal)};

} // namespace

} // namespace Clipboard::Unicode

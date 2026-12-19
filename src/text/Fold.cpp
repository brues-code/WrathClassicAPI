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

#include "text/Fold.h"

#include "Offsets.h"
#include "object/Object.h"

#include <cstdint>
#include <cstring>

namespace Text::Fold {

namespace {

using Parse_t = void(__cdecl *)(char *text, uint32_t size, int locale);

static_assert(kSize == Offsets::FOLD_BUFFER_SIZE, "the engine folds through a buffer of this size");

} // namespace

void Fold(const char *text, char (&out)[kSize]) {
    std::memset(out, 0, kSize);
    if (text == nullptr)
        return;
    std::memcpy(out, text, strnlen(text, kSize - 1));
    reinterpret_cast<Parse_t>(Offsets::FUN_CASE_ACCENT_INSENSITIVE_PARSE)(
        out, kSize, Object::ReadGlobal<int32_t>(Offsets::VAR_LOCALE_INDEX));
    out[kSize - 1] = '\0';
}

bool Contains(const char *text, const char *folded) {
    if (text == nullptr || text[0] == '\0')
        return false;
    char buf[kSize];
    Fold(text, buf);
    return std::strstr(buf, folded) != nullptr;
}

} // namespace Text::Fold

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

#include "xml/KeyPath.h"

#include "Game.h"
#include "Offsets.h"
#include "ui/FrameObject.h"

#include <cstdint>
#include <cstring>

namespace Xml::KeyPath {

namespace {

// The script object at stack index -1, or null. Font objects count, as in 3.80,
// though their IsA here is not the base type's.
void *ScriptObjectAtTop(void *L) {
    void *found = UI::FrameObject::Resolve(L, -1, UI::FrameObject::TypeId(Offsets::VAR_SCRIPTOBJECT_OBJECT_TYPE));
    return found != nullptr ? found
                            : UI::FrameObject::Resolve(L, -1, UI::FrameObject::TypeId(Offsets::VAR_FONT_OBJECT_TYPE));
}

} // namespace

void *Resolve(void *L, void *object, const char *path) {
    void *current = object;
    for (const char *p = path; *p != '\0';) {
        const char *dot = std::strchr(p, '.');
        size_t n = dot != nullptr ? static_cast<size_t>(dot - p) : std::strlen(p);
        char part[1024];
        if (n >= sizeof part)
            n = sizeof part - 1;
        std::memcpy(part, p, n);
        part[n] = '\0';
        if (_strnicmp(part, "$parent", 7) == 0) {
            current = *reinterpret_cast<void **>(static_cast<uint8_t *>(current) + Offsets::OFF_REGION_PARENT);
            if (current == nullptr)
                return nullptr;
        } else if (n != 0) {
            const int top = Game::Lua::GetTop(L);
            UI::FrameObject::Push(L, current);
            Game::Lua::GetField(L, -1, part);
            void *found = ScriptObjectAtTop(L);
            Game::Lua::SetTop(L, top);
            if (found == nullptr)
                return current;
            current = found;
        }
        if (dot == nullptr)
            break;
        p = dot + 1;
    }
    return current;
}

} // namespace Xml::KeyPath

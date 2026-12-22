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

// `<Anchor point="LEFT" relativeKey="$parent.Icon"/>` on frames, textures and
// font strings, as 3.80 has it (anchor FUN_1405951D0, key path
// FUN_140593270): the relative region found by a key path from the anchoring
// object instead of by global name.
//
// The client's anchor loader (CLayoutFrame::LoadXML) knows `relativeTo` only,
// and sets an anchor without it against the parent. The hook runs right after
// it and sets each anchor with a relativeKey again, against the region the
// path names, with the point, relative point and offsets the loader read. That
// is when 3.80 resolves the key too: during the object's own load, so earlier
// siblings (whose parentKeys are set) are found and later ones are not.
//
// The path is split at dots and starts at the anchoring object. A part that
// starts with `$parent` steps to the parent; any other part indexes the
// current object's table and steps to the object found there. A part that
// finds no object ends the path at the current object, as 3.80's does, so a
// missing first key reports "anchored to itself". A failed anchor keeps the
// loader's anchor against the parent.

#include "Game.h"
#include "Offsets.h"
#include "ui/FrameObject.h"
#include "xml/Node.h"

#include <cstdint>
#include <cstring>

namespace Xml::RelativeKey {

namespace {

using StringToPoint_t = int(__cdecl *)(const char *, int *point);
using ReadDimension_t = bool(__cdecl *)(const void *node, float *x, float *y, void *status);
using SetPoint_t = void(__fastcall *)(void *layout, void *, int point, void *relative, int relativePoint, float x,
                                      float y, int doResize);

template <typename T> T Read(const void *p, unsigned off) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(p) + off);
}

bool HasValue(const char *s) { return s != nullptr && *s != '\0'; }

const char *ObjectName(void *object) {
    using GetName_t = const char *(__thiscall *)(void *);
    const auto getName = Read<GetName_t>(Read<const void *>(object, 0), Offsets::VTBL_SCRIPTOBJECT_GET_NAME);
    const char *name = getName(object);
    return name != nullptr ? name : "Unknown";
}

// The script object at stack index -1, or null. Font objects count, as in 3.80,
// though their IsA here is not the base type's.
void *ScriptObjectAtTop(void *L) {
    void *found = UI::FrameObject::Resolve(L, -1, UI::FrameObject::TypeId(Offsets::VAR_SCRIPTOBJECT_OBJECT_TYPE));
    return found != nullptr ? found
                            : UI::FrameObject::Resolve(L, -1, UI::FrameObject::TypeId(Offsets::VAR_FONT_OBJECT_TYPE));
}

// The object `path` names from `object`, or null when a `$parent` step has no
// parent.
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
            current = Read<void *>(current, Offsets::OFF_REGION_PARENT);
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

void Apply(void *layout, void *object, const void *anchor, void *status, void *L) {
    const char *key = Attr(anchor, "relativeKey");
    if (!HasValue(key))
        return;
    if (HasValue(Attr(anchor, "relativeTo"))) {
        Warn(status, "%s: has relativeTo AND relativeKey (bad dog, no biscuit!)", ObjectName(object));
        return;
    }
    const auto toPoint = reinterpret_cast<StringToPoint_t>(Offsets::FUN_STRING_TO_FRAME_POINT);
    const char *pointName = Attr(anchor, "point");
    int point = 0;
    if (!HasValue(pointName) || toPoint(pointName, &point) == 0)
        return; // the loader has reported it
    int relativePoint = point;
    if (const char *name = Attr(anchor, "relativePoint"); HasValue(name) && toPoint(name, &relativePoint) == 0)
        return;

    void *target = Resolve(L, object, key);
    if (target == nullptr) {
        Warn(status, "%s: Couldn't find relative key: %s", ObjectName(object), key);
        return;
    }
    if (!UI::FrameObject::IsA(target, UI::FrameObject::TypeId(Offsets::VAR_SCRIPTREGION_OBJECT_TYPE))) {
        Warn(status, "%s: Attempt to anchor to non-region: %s", ObjectName(object), key);
        return;
    }
    if (target == object) {
        Warn(status, "%s: anchored to itself: %s", ObjectName(object), key);
        return;
    }

    float x = 0.0f, y = 0.0f;
    const void *offset = Child(anchor, "Offset");
    reinterpret_cast<ReadDimension_t>(Offsets::FUN_XML_READ_DIMENSION)(offset != nullptr ? offset : anchor, &x, &y,
                                                                       status);
    reinterpret_cast<SetPoint_t>(Offsets::FUN_LAYOUT_SET_POINT)(
        layout, nullptr, point, static_cast<uint8_t *>(target) + Offsets::OFF_REGION_LAYOUT, relativePoint, x, y, 1);
}

using LoadXML_t = void(__fastcall *)(void *layout, void *, const void *node, void *status);
LoadXML_t g_orig = nullptr;

void __fastcall LoadXML(void *layout, void *edx, const void *node, void *status) {
    g_orig(layout, edx, node, status);
    const void *anchors = node != nullptr ? Child(node, "Anchors") : nullptr;
    void *L = Game::Lua::State();
    if (anchors == nullptr || L == nullptr)
        return;
    void *object = static_cast<uint8_t *>(layout) - Offsets::OFF_REGION_LAYOUT;
    for (const void *a = FirstChild(anchors); a != nullptr; a = NextSibling(a))
        if (TagIs(a, "Anchor"))
            Apply(layout, object, a, status, L);
}

const Game::HookAutoRegister _hook{Offsets::FUN_LAYOUT_LOAD_XML, reinterpret_cast<void *>(&LoadXML),
                                   reinterpret_cast<void **>(&g_orig)};

} // namespace

} // namespace Xml::RelativeKey

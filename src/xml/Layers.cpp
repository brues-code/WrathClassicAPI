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

// `<MaskTexture>` in a frame's `<Layer>`, as 3.80 has it. Ported from
// ClassicAPI's xml/Layers.cpp.
//
//   <Layer level="ARTWORK">
//     <Texture parentKey="Icon" file="..."/>
//     <MaskTexture file="Interface\CharacterFrame\TempPortraitAlphaMask">
//       <Anchors>...</Anchors>
//       <MaskedTextures>
//         <MaskedTexture childKey="Icon"/>      <!-- parent.Icon -->
//         <MaskedTexture childKey="Art.Icon"/>  <!-- parent.Art.Icon -->
//         <MaskedTexture target="$parentIcon"/> <!-- a global name -->
//       </MaskedTextures>
//     </MaskTexture>
//   </Layer>
//
// The engine's layer loader (CSimpleFrame::LoadXML_Layers,
// FUN_SIMPLEFRAME_LOAD_XML_LAYERS) builds only <Texture> and <FontString> and
// warns on any other child, so this replaces it with the same loop plus a
// <MaskTexture> branch. Every step is the engine's own: the `level` parse,
// the element builders, the placement in the frame's layer, and the warning
// text. A MaskTexture is built exactly like a Texture, so `file`, `inherits`,
// `parentKey`, anchors and size all load through the texture loader; it is
// then made a mask (Texture::Mask::MakeMask), the state frame:CreateMaskTexture
// leaves.
//
// <MaskedTextures> follow 3.80's binder (0x1405AE3B0): `target`, when present,
// wins over `childKey`; `target` is a global name; `childKey` is a key path
// from the mask's parent frame (Xml::KeyPath, 3.80's FUN_140593270), so a
// `$parent` part steps up from that frame, and it must end on a texture. The
// templates a mask inherits bind their <MaskedTextures> first, as 3.80's
// loader runs on the inherited node. Two things follow ClassicAPI instead:
// the binding waits for the whole <Layers> node, so a mask can name a texture
// from a later layer (3.80 binds as the mask loads), and a leading `$parent`
// in `target` stands for the parent frame's name (3.80 takes the name as
// written, and its lookup finds only a mask texture by it).

#include "Game.h"
#include "Offsets.h"
#include "texture/Mask.h"
#include "ui/FrameObject.h"
#include "xml/KeyPath.h"
#include "xml/Node.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace Xml::Layers {

namespace {

using LoadLayers_t = void(__fastcall *)(void *frame, void *edx, const void *layers, void *status);
using LoadRegion_t = void *(__cdecl *)(const void *node, void *frame, void *status);
using SetFrame_t = void(__fastcall *)(void *region, void *edx, void *frame, uint32_t layer, int shown);
using StringToDrawLayer_t = int(__cdecl *)(const char *name, uint32_t &layer);
using GetName_t = const char *(__fastcall *)(void *object, void *edx);

LoadLayers_t g_orig = nullptr;

template <typename T> T Read(const void *p, uintptr_t off) {
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(p) + off);
}

const char *NameOf(void *object) {
    return Read<GetName_t>(Read<const void *>(object, 0), Offsets::VTBL_SCRIPTOBJECT_GET_NAME)(object, nullptr);
}

const char *DisplayName(void *object) {
    const char *name = NameOf(object);
    return name != nullptr ? name : "<unnamed>";
}

// The engine's warning for a child it does not know.
void WarnUnknown(void *status, void *frame, const void *parent, const void *child) {
    Warn(status, "Frame %s: Unknown child node in %s element: %s", DisplayName(frame), Tag(parent), Tag(child));
}

int TextureType() { return UI::FrameObject::TypeId(Offsets::VAR_SIMPLETEXTURE_OBJECT_TYPE); }

// `target`: the texture a global name holds, a leading `$parent` standing for
// the parent frame's name.
void *TargetTexture(void *L, void *frame, const char *target) {
    constexpr char kParent[] = "$parent";
    constexpr size_t kParentLen = sizeof kParent - 1;
    std::string name = target;
    if (_strnicmp(target, kParent, kParentLen) == 0) {
        const char *parentName = NameOf(frame);
        name = std::string(parentName != nullptr ? parentName : "") + name.substr(kParentLen);
    }
    const int top = Game::Lua::GetTop(L);
    Game::Lua::GetGlobal(L, name.c_str());
    void *texture = UI::FrameObject::Resolve(L, -1, TextureType());
    Game::Lua::SetTop(L, top);
    return texture;
}

// `childKey`: the object the key path names from the mask's parent frame,
// when it is a texture.
void *ChildTexture(void *L, void *frame, const char *path) {
    void *object = KeyPath::Resolve(L, frame, path);
    return object != nullptr && UI::FrameObject::IsA(object, TextureType()) ? object : nullptr;
}

// One node's <MaskedTextures>.
void BindNode(void *L, void *frame, void *mask, const void *maskNode, void *status) {
    for (const void *c = FirstChild(maskNode); c != nullptr; c = NextSibling(c)) {
        if (!TagIs(c, "MaskedTextures"))
            continue;
        for (const void *e = FirstChild(c); e != nullptr; e = NextSibling(e)) {
            if (!TagIs(e, "MaskedTexture")) {
                WarnUnknown(status, frame, c, e);
                continue;
            }
            const char *target = Attr(e, "target");
            const char *key = Attr(e, "childKey");
            if (target != nullptr && *target != '\0') {
                if (void *base = TargetTexture(L, frame, target))
                    Texture::Mask::Add(base, mask);
                else
                    Warn(status, "Texture %s: Can't find texture to be masked %s", DisplayName(mask), target);
            } else if (key != nullptr && *key != '\0') {
                if (void *base = ChildTexture(L, frame, key))
                    Texture::Mask::Add(base, mask);
                else
                    Warn(status, "Texture %s: Can't find child texture to be masked %s", DisplayName(mask), key);
            }
        }
    }
}

// Deeper than any real chain; stops a template that inherits itself.
constexpr int kMaxInheritDepth = 32;

// The node's inherited templates first (each with its own `inherits`), then
// the node itself.
void BindWithTemplates(void *L, void *frame, void *mask, const void *node, void *status, int depth) {
    if (depth > kMaxInheritDepth)
        return; // a template cycle; the loader reports it
    ForEachName(Attr(node, "inherits"), [&](const char *name) {
        if (const void *t = Template(name))
            BindWithTemplates(L, frame, mask, t, status, depth + 1);
    });
    BindNode(L, frame, mask, node, status);
}

// FUN_SIMPLEFRAME_LOAD_XML_LAYERS, `__thiscall` as `__fastcall` with a dummy
// edx.
void __fastcall LoadLayers_h(void *frame, void * /*edx*/, const void *layers, void *status) {
    const auto loadTexture = reinterpret_cast<LoadRegion_t>(Offsets::FUN_XML_LOAD_TEXTURE);
    const auto loadFontString = reinterpret_cast<LoadRegion_t>(Offsets::FUN_XML_LOAD_FONTSTRING);
    const auto setFrame = reinterpret_cast<SetFrame_t>(Offsets::FUN_REGION_SET_FRAME);

    std::vector<std::pair<void *, const void *>> masks;
    for (const void *layer = FirstChild(layers); layer != nullptr; layer = NextSibling(layer)) {
        if (!TagIs(layer, "Layer")) {
            WarnUnknown(status, frame, layers, layer);
            continue;
        }
        uint32_t level = Offsets::DRAWLAYER_ARTWORK;
        if (const char *name = Attr(layer, "level"); name != nullptr && *name != '\0')
            reinterpret_cast<StringToDrawLayer_t>(Offsets::FUN_STRING_TO_DRAW_LAYER)(name, level);
        for (const void *child = FirstChild(layer); child != nullptr; child = NextSibling(child)) {
            const bool isMask = TagIs(child, "MaskTexture");
            void *region = nullptr;
            if (isMask || TagIs(child, "Texture")) {
                region = loadTexture(child, frame, status);
            } else if (TagIs(child, "FontString")) {
                region = loadFontString(child, frame, status);
            } else {
                WarnUnknown(status, frame, layer, child);
                continue;
            }
            const int shown = (Read<uint8_t>(region, Offsets::OFF_REGION_SHOWN_FLAGS) & Offsets::REGION_SHOWN_BIT) != 0;
            setFrame(region, nullptr, frame, level, shown);
            if (isMask) {
                Texture::Mask::MakeMask(region);
                masks.emplace_back(region, child);
            }
        }
    }
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    for (const auto &[mask, node] : masks)
        BindWithTemplates(L, frame, mask, node, status, 0);
}

const Game::HookAutoRegister _hook{Offsets::FUN_SIMPLEFRAME_LOAD_XML_LAYERS, reinterpret_cast<void *>(&LoadLayers_h),
                                   reinterpret_cast<void **>(&g_orig)};

} // namespace

} // namespace Xml::Layers

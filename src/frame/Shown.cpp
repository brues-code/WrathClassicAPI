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

// `region:SetShown([shown])` on frames, textures and font strings — 3.80's
// ScriptRegion method ("Usage: self:SetShown([shown])"): a true value shows,
// a false one (or none) hides. Ported from ClassicAPI's frame/Modern.cpp
// SetShown, which runs each type's Show or Hide.
//
// Here each branch does what 3.3.5's own Show / Hide does, through the same
// internal calls:
//   - Frame (Script 0x0049FD70 / 0x0049FDD0): CSimpleFrame::Show / Hide when
//     the frame's protected state may change, else the blocked-action report
//     (ADDON_ACTION_BLOCKED), as for a protected frame shown from tainted code
//     in combat.
//   - Texture (0x0048C530 / 0x0048C570) and FontString (0x0048D1C0 /
//     0x0048D200): the region's shown bit, then its show / hide update.

#include "Game.h"
#include "Offsets.h"
#include "fontstring/Methods.h"
#include "frame/Methods.h"
#include "texture/Methods.h"
#include "ui/FrameObject.h"

#include <cstdint>

namespace Frame::Shown {

namespace {

bool Shown(void *L) { return Game::Lua::ToBoolean(L, 2) != 0; }

int __cdecl Script_FrameSetShown(void *L) {
    void *frame = UI::FrameObject::ResolveSelf(
        L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE));
    if (frame == nullptr)
        return 0;
    using CanChange_t = bool(__fastcall *)(void *region);
    if (!reinterpret_cast<CanChange_t>(Offsets::FUN_REGION_CAN_CHANGE_PROTECTED_STATE)(frame)) {
        const auto *top = *reinterpret_cast<const uint8_t *const *>(
            static_cast<uintptr_t>(Offsets::VAR_SIMPLE_TOP));
        using Blocked_t = void(__cdecl *)(void *frame);
        const auto blocked =
            *reinterpret_cast<const Blocked_t *>(top + Offsets::OFF_SIMPLE_TOP_ACTION_BLOCKED);
        if (blocked != nullptr)
            blocked(frame);
        return 0;
    }
    using FrameCall_t = int(__fastcall *)(void *frame, void *);
    reinterpret_cast<FrameCall_t>(Shown(L) ? Offsets::FUN_SIMPLEFRAME_SHOW
                                           : Offsets::FUN_SIMPLEFRAME_HIDE)(frame, nullptr);
    return 0;
}

void SetRegionShown(void *region, bool shown) {
    auto &flags = static_cast<uint8_t *>(region)[Offsets::OFF_REGION_SHOWN_FLAGS];
    using Update_t = void(__fastcall *)(void *region);
    if (shown) {
        flags |= static_cast<uint8_t>(Offsets::REGION_SHOWN_BIT);
        reinterpret_cast<Update_t>(Offsets::FUN_REGION_SHOW_UPDATE)(region);
    } else {
        flags &= static_cast<uint8_t>(~Offsets::REGION_SHOWN_BIT);
        reinterpret_cast<Update_t>(Offsets::FUN_REGION_HIDE_UPDATE)(region);
    }
}

template <uintptr_t TypeVar> int __cdecl Script_RegionSetShown(void *L) {
    void *region = UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(TypeVar));
    if (region != nullptr)
        SetRegionShown(region, Shown(L));
    return 0;
}

const Frame::Methods::Entry kFrameMethods[] = {
    {"SetShown", &Script_FrameSetShown},
};
const Frame::Methods::Entry kTextureMethods[] = {
    {"SetShown", &Script_RegionSetShown<Offsets::VAR_SIMPLETEXTURE_OBJECT_TYPE>},
};
const Frame::Methods::Entry kFontStringMethods[] = {
    {"SetShown", &Script_RegionSetShown<Offsets::VAR_SIMPLEFONTSTRING_OBJECT_TYPE>},
};

const Frame::Methods::AutoRegister _frame{kFrameMethods, 1};
const Texture::Methods::AutoRegister _texture{kTextureMethods, 1};
const FontString::Methods::AutoRegister _fontString{kFontStringMethods, 1};

} // namespace

} // namespace Frame::Shown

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

// GameTooltip content methods mirroring the modern WoW API:
//   * `:HasSpell()` / `:HasItem()` / `:HasUnit()` / `:HasGameObject()` —
//     boolean predicates.
//   * `:GetGameObject()` — (name, id, guid) of the gameobject shown.
//   * `:GetItem()` — a post-hook on the engine's method appends the
//     itemID after its (name, link).
//
// 3.3.5 already has `:GetSpell()` / `:GetItem()` / `:GetUnit()`, which
// return nil when the tooltip isn't displaying that content type, so
// the `Has*` predicates are conceptually `(self:GetX()) ~= nil`. Doing
// it natively (rather than via an addon-side Lua shim) is the project's
// stated goal — these become real frame methods registered into the
// engine's `GameTooltip` method table the same way `Set*` / `Get*` are.
//
// Implementation strategy:
//   * The engine registers tooltip methods by walking a static table at
//     `Offsets::FUN_TOOLTIP_METHODS_WALKER`. Body of that walker is just
//     `parent_methods(L); register_frame_methods(L, methodTable, count)`.
//   * We hook the walker; our hook calls the original (which registers
//     all 69 stock entries), then calls `register_frame_methods` again
//     with each subscriber's table (`Tooltip::Methods::AutoRegister`),
//     this module's own included.
//   * The registrar is the simple `for (i; i<n) lua_settable` loop at
//     `Offsets::FUN_REGISTER_FRAME_METHODS`, so multiple invocations
//     accumulate into the same method table on the Lua stack.
//
// Reading the content state:
//   * Lua method calls pass `self` as arg 1 (a Lua table representing
//     the frame). The C++ frame pointer is stored at `self[0]` as a
//     `lightuserdata`. Pattern is verified against the engine's own
//     `Get*` methods, which do the equivalent via the `FUN_004A81B0`
//     helper. We extract directly via `lua_rawgeti` + `lua_touserdata`
//     to avoid the engine's type-check error (we'd rather degrade to
//     `false` than raise if someone misuses the API).
//   * Spell / item / unit / gameobject content offsets all live on the
//     tooltip frame itself — see comments on `OFF_TOOLTIP_*` in `Offsets.h`.

#include "tooltip/Methods.h"

#include "Game.h"
#include "Guid.h"
#include "Offsets.h"

#include <cstdint>
#include <iterator>

namespace Tooltip::Methods {

namespace {

using TooltipMethodWalker_t = void(__cdecl *)(void *L);
using RegisterFrameMethods_t = void(__cdecl *)(void *L, const void *table, int count);

TooltipMethodWalker_t Walker_o = nullptr;
AutoRegister *g_head = nullptr;

// Returns the C++ frame pointer for the Lua `self` table at stack
// index 1. `self[0]` (rawget by integer key) is the lightuserdata the
// engine stashes when binding a frame to a Lua table. Returns nullptr
// for any unexpected shape; caller pushes `false` and returns.
//
// Leaves the Lua stack as it found it (pushes the userdata, reads it,
// pops it).
void *FrameFromSelf(void *L) {
    if (Game::Lua::Type(L, 1) != Game::Lua::TYPE_TABLE)
        return nullptr;
    Game::Lua::RawGetI(L, 1, 0);
    void *frame = Game::Lua::ToUserdata(L, -1);
    Game::Lua::SetTop(L, -2);
    return frame;
}

int __cdecl Script_HasSpell(void *L) {
    auto *frame = static_cast<const uint8_t *>(FrameFromSelf(L));
    if (frame == nullptr) {
        Game::Lua::PushBool(L, false);
        return 1;
    }
    const int32_t spellID = *reinterpret_cast<const int32_t *>(
        frame + Offsets::OFF_TOOLTIP_SPELL_ID);
    Game::Lua::PushBool(L, spellID != 0);
    return 1;
}

int __cdecl Script_HasItem(void *L) {
    auto *frame = static_cast<const uint8_t *>(FrameFromSelf(L));
    if (frame == nullptr) {
        Game::Lua::PushBool(L, false);
        return 1;
    }
    const int32_t itemID = *reinterpret_cast<const int32_t *>(
        frame + Offsets::OFF_TOOLTIP_ITEM_ID);
    Game::Lua::PushBool(L, itemID != 0);
    return 1;
}

int __cdecl Script_HasUnit(void *L) {
    auto *frame = static_cast<const uint8_t *>(FrameFromSelf(L));
    if (frame == nullptr) {
        Game::Lua::PushBool(L, false);
        return 1;
    }
    const uint32_t guidLo = *reinterpret_cast<const uint32_t *>(
        frame + Offsets::OFF_TOOLTIP_UNIT_GUID_LO);
    const uint32_t guidHi = *reinterpret_cast<const uint32_t *>(
        frame + Offsets::OFF_TOOLTIP_UNIT_GUID_HI);
    Game::Lua::PushBool(L, (guidLo | guidHi) != 0);
    return 1;
}

// GUID of the gameobject the tooltip is showing — {0, 0} when it isn't
// showing one (the shared tooltip clear zeroes the slot on every Set*).
Guid::Pair GameObjectGuid(const uint8_t *frame) {
    return {*reinterpret_cast<const uint32_t *>(
                frame + Offsets::OFF_TOOLTIP_GAMEOBJECT_GUID_LO),
            *reinterpret_cast<const uint32_t *>(
                frame + Offsets::OFF_TOOLTIP_GAMEOBJECT_GUID_HI)};
}

int __cdecl Script_HasGameObject(void *L) {
    auto *frame = static_cast<const uint8_t *>(FrameFromSelf(L));
    Game::Lua::PushBool(L, frame != nullptr && GameObjectGuid(frame).valid());
    return 1;
}

// `:GetGameObject()` → name, id, guid — the same (name, …, id) shape as
// `:GetItem()`. `id` is the gameobject's entry (template) ID, `guid` the
// "0xHHHHHHHHLLLLLLLL" string UnitGUID uses. `name` is "" until the
// gameobject's cache record has loaded. Returns nothing when the tooltip
// isn't showing a gameobject, or the gameobject has since left the object
// manager.
int __cdecl Script_GetGameObject(void *L) {
    auto *frame = static_cast<const uint8_t *>(FrameFromSelf(L));
    if (frame == nullptr)
        return 0;
    const Guid::Pair guid = GameObjectGuid(frame);
    if (!guid.valid())
        return 0;
    auto *obj = static_cast<const uint8_t *>(
        Guid::ResolveObject(guid, Offsets::OBJ_FLAGS_GAMEOBJECT));
    if (obj == nullptr)
        return 0;

    using GetName_t = const char *(__fastcall *)(const void *gameObject);
    const char *name =
        reinterpret_cast<GetName_t>(Offsets::FUN_GAMEOBJECT_GET_NAME)(obj);
    const auto *descriptors = *reinterpret_cast<const uint8_t *const *>(
        obj + Offsets::OFF_OBJECT_DESCRIPTORS);
    const uint32_t entryID = *reinterpret_cast<const uint32_t *>(
        descriptors + Offsets::OFF_DESCRIPTOR_ENTRY);

    char buf[Guid::STRING_SIZE];
    Game::Lua::PushString(L, name != nullptr ? name : "");
    Game::Lua::PushNumber(L, static_cast<double>(entryID));
    Game::Lua::PushString(L, Guid::Format(guid, buf, sizeof buf));
    return 3;
}

// `:GetItem()` → name, link, itemID. The engine's method pushes (name, link)
// only when the tooltip shows an item; its usage check has already passed, so
// `self` is a tooltip.
Game::Lua::CFunction GetItem_o = nullptr;

int __cdecl Script_GetItem_h(void *L) {
    const int count = GetItem_o(L);
    if (count != 2)
        return count;
    auto *frame = static_cast<const uint8_t *>(FrameFromSelf(L));
    if (frame == nullptr)
        return count;
    const int32_t itemID = *reinterpret_cast<const int32_t *>(
        frame + Offsets::OFF_TOOLTIP_ITEM_ID);
    Game::Lua::PushNumber(L, static_cast<double>(itemID));
    return 3;
}

const Game::HookAutoRegister _getItemHook{
    Offsets::FUN_SCRIPT_TOOLTIP_GET_ITEM,
    reinterpret_cast<void *>(&Script_GetItem_h),
    reinterpret_cast<void **>(&GetItem_o)};

void __cdecl Walker_h(void *L) {
    Walker_o(L);  // stock 69 entries
    auto registerFn = reinterpret_cast<RegisterFrameMethods_t>(
        Offsets::FUN_REGISTER_FRAME_METHODS);
    for (const AutoRegister *node = g_head; node != nullptr; node = node->next)
        registerFn(L, node->table, node->count);
}

const Game::HookAutoRegister _hookreg{
    Offsets::FUN_TOOLTIP_METHODS_WALKER,
    reinterpret_cast<void *>(&Walker_h),
    reinterpret_cast<void **>(&Walker_o)};

} // namespace

AutoRegister::AutoRegister(const Frame::Methods::Entry *t, int n) : table(t), count(n), next(g_head) { g_head = this; }

namespace {

const Frame::Methods::Entry kContentMethods[] = {
    { "HasSpell", &Script_HasSpell },
    { "HasItem",  &Script_HasItem  },
    { "HasUnit",  &Script_HasUnit  },
    { "HasGameObject", &Script_HasGameObject },
    { "GetGameObject", &Script_GetGameObject },
};

const AutoRegister _contentMethods{kContentMethods, static_cast<int>(std::size(kContentMethods))};

} // namespace
} // namespace Tooltip::Methods

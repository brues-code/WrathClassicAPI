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

// `GameTooltip:SetUnitAuraByAuraInstanceID("unit", auraInstanceID[, "filter"])`
// and its `SetUnitBuff…` / `SetUnitDebuff…` forms, as 3.80 has them: the unit
// and the ID are required; with no filter SetUnitAura… takes either polarity,
// SetUnitBuff… keeps HELPFUL and SetUnitDebuff… HARMFUL over the filter's own.
// An aura that does not pass the filter, or that the unit does not have, sets
// nothing.
//
// The tooltip is the engine's own: the aura's slot (Aura::Instance) becomes
// its index in the engine's sorted order (GetSortedAuraSlot, asked index by
// index), and the engine's SetUnitAura body (FUN_TOOLTIP_SET_UNIT_AURA)
// fills the tooltip from it. An aura the buff frame never shows has no index
// and sets nothing, as with SetUnitAura.

#include "Game.h"
#include "Offsets.h"
#include "aura/Data.h"
#include "aura/Instance.h"
#include "tooltip/Methods.h"
#include "ui/FrameObject.h"
#include "unit/Resolve.h"

#include <cstdint>
#include <iterator>

namespace Tooltip::AuraInstance {

namespace {

template <typename T> T &At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
}

// ScriptAuraInfo, as Script_GetUnitAuraInfo fills it.
struct AuraInfo {
    uint64_t guid;
    int32_t index;
    const char *name;
    const char *rank;
    uint8_t filter;
};

// FUN_TOOLTIP_SET_UNIT_AURA takes the tooltip on the stack and the info in EAX;
// a __cdecl callee keeps EBX, ESI and EDI.
int SetTooltipUnitAura(void *tooltip, const AuraInfo *info) {
    const uint32_t fn = Offsets::FUN_TOOLTIP_SET_UNIT_AURA;
    int result;
    __asm {
        mov eax, info
        push tooltip
        call fn
        add esp, 4
        mov result, eax
    }
    return result;
}

enum class Polarity { Any, Helpful, Harmful };

// The usage error, with the tooltip's name as the engine's own methods give it.
int Usage(void *L, void *tooltip, const char *format) {
    using GetName_t = const char *(__fastcall *)(void *object);
    const char *name = At<GetName_t>(At<const void *>(tooltip, 0), Offsets::VTBL_SCRIPTOBJECT_GET_NAME)(tooltip);
    Game::Lua::Error(L, format, name != nullptr ? name : "<unnamed>");
    return 0;
}

int Set(void *L, Polarity polarity, const char *usage) {
    void *tooltip =
        UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_TOOLTIP_OBJECT_TYPE));
    if (tooltip == nullptr)
        return 0;
    if (Game::Lua::IsString(L, 2) == 0 || Game::Lua::IsNumber(L, 3) == 0)
        return Usage(L, tooltip, usage);
    const auto *unit = static_cast<const uint8_t *>(Unit::ResolveToken(Game::Lua::ToString(L, 2)));
    const double id = Game::Lua::ToNumber(L, 3);
    const int slot = id > 0.0 ? Aura::Instance::SlotForID(unit, static_cast<uint32_t>(id)) : -1;
    if (slot < 0)
        return 0;

    // The aura's own polarity: whether it passes as HELPFUL.
    Aura::Data::Filter probe;
    probe.includeHidden = true;
    const bool helpful = Aura::Data::NextSlot(unit, slot, probe) == slot;

    Aura::Data::Filter filter =
        Game::Lua::IsString(L, 4) != 0 ? Aura::Data::ParseFilter(Game::Lua::ToString(L, 4)) : Aura::Data::Filter{};
    if (polarity != Polarity::Any)
        filter.harmful = polarity == Polarity::Harmful;
    else if (!filter.polarityGiven)
        filter.harmful = !helpful;
    if (Aura::Data::NextSlot(unit, slot, filter) != slot)
        return 0;

    // Its index among the auras of its polarity the engine sorts.
    using GetSortedAuraSlot_t = uint32_t(__fastcall *)(const void *unit, void *edx, int32_t index, const char *name,
                                                       const char *rank, uint32_t filter);
    const auto sortedSlot = reinterpret_cast<GetSortedAuraSlot_t>(Offsets::FUN_CGUNIT_GET_SORTED_AURA_SLOT);
    const uint32_t bit = helpful ? Offsets::AURA_FILTER_HELPFUL : Offsets::AURA_FILTER_HARMFUL;
    for (int32_t index = 0;; ++index) {
        const uint32_t found = sortedSlot(unit, nullptr, index, nullptr, nullptr, bit);
        if (found == 0xFFFFFFFFu)
            return 0;
        if (static_cast<int>(found) != slot)
            continue;
        const uint8_t *data = At<const uint8_t *>(unit, Offsets::OFF_OBJECT_DATA);
        const AuraInfo info{At<uint64_t>(data, Offsets::OFF_OBJECT_DATA_GUID), index, nullptr, nullptr,
                            static_cast<uint8_t>(bit)};
        return SetTooltipUnitAura(tooltip, &info);
    }
}

int __cdecl Script_SetUnitAuraByAuraInstanceID(void *L) {
    return Set(L, Polarity::Any, "Usage: %s:SetUnitAuraByAuraInstanceID(\"unit\", [auraInstanceID][, \"filter\"])");
}

int __cdecl Script_SetUnitBuffByAuraInstanceID(void *L) {
    return Set(L, Polarity::Helpful,
               "Usage: %s:SetUnitBuffByAuraInstanceID(\"unit\", [auraInstanceID][, \"filter\"])");
}

int __cdecl Script_SetUnitDebuffByAuraInstanceID(void *L) {
    return Set(L, Polarity::Harmful,
               "Usage: %s:SetUnitDebuffByAuraInstanceID(\"unit\", [auraInstanceID][, \"filter\"])");
}

const Frame::Methods::Entry kMethods[] = {
    {"SetUnitAuraByAuraInstanceID", &Script_SetUnitAuraByAuraInstanceID},
    {"SetUnitBuffByAuraInstanceID", &Script_SetUnitBuffByAuraInstanceID},
    {"SetUnitDebuffByAuraInstanceID", &Script_SetUnitDebuffByAuraInstanceID},
};

const Tooltip::Methods::AutoRegister _methods{kMethods, static_cast<int>(std::size(kMethods))};

} // namespace

} // namespace Tooltip::AuraInstance

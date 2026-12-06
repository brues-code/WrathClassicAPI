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

// The soft-target tooltip — retail's "Show Target Tooltip": the
// SoftTargetTooltipInteract / Locked / Enemy / Friend / DurationMs cvars, as
// the 3.80.2 Classic client runs them each frame (FUN_1405e1f00):
//   - only while nothing is hovered in the world (the mouseover owns the
//     tooltip); with a mouseover, the soft tooltip is forgotten;
//   - the first of the soft interact object, the target, the soft enemy and
//     the soft friend whose cvar is on and which exists is the one;
//   - a new one gets its tooltip, as the mouseover would show it;
//   - SoftTargetTooltipDurationMs after that it fades (the tooltip's own
//     fade: at once at the cursor, else over 2 s); 0 keeps it;
//   - with none, a shown one is hidden.
// The tooltip is GameTooltip, shown the way 3.3.5's world mouseover
// (CGGameUI::HandleObjectTrackChange) shows it: SetDefaultAnchor — or, for
// a game object whose floating-tooltip test holds, UIParent at the cursor —
// then SetUnit or the game object builder.
// The fade and the hide touch the tooltip only while it still shows the
// object this set — GameTooltip is shared, and another frame may own it now.
// They go through GameTooltip's Lua methods, so an addon that wraps them sees
// the tooltip go (CallMethod).
//
// GameTooltip:GetUnit names the unit with the token 3.80.2 gives
// (Unit::TokenExtensions): "target", else "softenemy" / "softfriend" /
// "softinteract".
//
// The name line takes the unit's reaction colour, as on the mouseover
// tooltip. That one is coloured by FrameXML after the build
// (UPDATE_MOUSEOVER_UNIT → GameTooltip_UnitColor("mouseover")), so this
// makes the same call with the unit's token, at the same point. 3.80.2
// colours only the mouseover tooltip, and leaves this name in
// NORMAL_FONT_COLOR (FUN_141b08b00); ClassicAPI colours it, and so does this.

#include "Game.h"
#include "Offsets.h"
#include "cvar/CVar.h"
#include "object/Object.h"
#include "target/Reason.h"
#include "target/SoftInteract.h"
#include "target/SoftUnit.h"
#include "tick/FrameTick.h"
#include "time/Clock.h"

#include <cstdint>

namespace Target::SoftTargetTooltip {

namespace {

using Object::Read;

using SetDefaultAnchor_t = void(__thiscall *)(void *tooltip);
using SetUnit_t = int(__thiscall *)(void *tooltip, const uint64_t *guid, int showHealth, const uint64_t *healthGuid,
                                    int hideOffline);
using SetObject_t = void(__thiscall *)(void *tooltip, const uint64_t *guid);
using SetOwner_t = void(__thiscall *)(void *tooltip, void *owner, int anchor, float x, float y);
using Floating_t = int(__thiscall *)(void *object);
using TokenOf_t = const char *(__cdecl *)(const uint64_t *guid);

CVar::Handle g_interact = nullptr;
CVar::Handle g_locked = nullptr;
CVar::Handle g_enemy = nullptr;
CVar::Handle g_friend = nullptr;
CVar::Handle g_duration = nullptr;

uint64_t g_shown = 0;   // the object the tooltip was set for
bool g_fading = false;  // its fade is still to come
uint32_t g_shownAt = 0; // when it was set

void *Tooltip() { return Object::ReadGlobal<void *>(Offsets::VAR_GAMETOOLTIP); }

bool StillOurs(void *tooltip) {
    return Read<uint64_t>(tooltip, Offsets::OFF_TOOLTIP_UNIT_GUID_LO) == g_shown ||
           Read<uint64_t>(tooltip, Offsets::OFF_TOOLTIP_GAMEOBJECT_GUID_LO) == g_shown;
}

// GameTooltipTextLeft1:SetTextColor(GameTooltip_UnitColor(token)), the
// statement FrameXML runs for the mouseover tooltip, under the engine's
// script error handler.
void ColorName(const char *token) {
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    const int top = Game::Lua::GetTop(L);
    const int errIdx = Game::Lua::PushErrorHandler(L);
    Game::Lua::GetGlobal(L, "GameTooltipTextLeft1");
    const int line = Game::Lua::GetTop(L);
    if (Game::Lua::Type(L, line) == Game::Lua::TYPE_TABLE) {
        Game::Lua::GetField(L, line, "SetTextColor");
        Game::Lua::PushValue(L, line);
        Game::Lua::GetGlobal(L, "GameTooltip_UnitColor");
        if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_FUNCTION) {
            Game::Lua::PushString(L, token);
            if (Game::Lua::PCall(L, 1, 3, errIdx) == 0)
                Game::Lua::PCall(L, 4, 0, errIdx);
        }
    }
    Game::Lua::SetTop(L, top);
}

void Show(void *tooltip, uint64_t guid) {
    void *unit = Object::ByGuid(guid, Offsets::OBJ_FLAGS_UNIT);
    void *gameObject = unit != nullptr ? nullptr : Object::ByGuid(guid, Offsets::OBJ_FLAGS_GAMEOBJECT);
    if (unit == nullptr && gameObject == nullptr)
        return;
    if (gameObject != nullptr &&
        Object::Virtual<Floating_t>(gameObject, Offsets::OFF_CGOBJECT_VTBL_FLOATING_TOOLTIP)(gameObject) != 0)
        reinterpret_cast<SetOwner_t>(Offsets::FUN_TOOLTIP_SET_OWNER)(
            tooltip, Object::ReadGlobal<void *>(Offsets::VAR_UI_SIMPLE_PARENT), Offsets::TOOLTIP_ANCHOR_CURSOR, 0.0f,
            0.0f);
    else
        reinterpret_cast<SetDefaultAnchor_t>(Offsets::FUN_TOOLTIP_SET_DEFAULT_ANCHOR)(tooltip);
    if (unit == nullptr) {
        reinterpret_cast<SetObject_t>(Offsets::FUN_GAMETOOLTIP_BUILD_GAMEOBJECT)(tooltip, &guid);
        return;
    }
    const uint64_t none = 0;
    reinterpret_cast<SetUnit_t>(Offsets::FUN_TOOLTIP_SET_UNIT)(tooltip, &guid, 1, &none, 0);
    if (const char *token = reinterpret_cast<TokenOf_t>(Offsets::FUN_SCRIPT_GET_TOKEN_FROM_GUID)(&guid))
        ColorName(token);
}

// GameTooltip:<method>() through Lua, under the engine's script error
// handler: the same C call as the engine's, and an addon that wraps the
// method sees it.
void CallMethod(const char *method) {
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    const int top = Game::Lua::GetTop(L);
    const int errIdx = Game::Lua::PushErrorHandler(L);
    Game::Lua::GetGlobal(L, "GameTooltip");
    const int tooltip = Game::Lua::GetTop(L);
    if (Game::Lua::Type(L, tooltip) == Game::Lua::TYPE_TABLE) {
        Game::Lua::GetField(L, tooltip, method);
        if (Game::Lua::Type(L, -1) == Game::Lua::TYPE_FUNCTION) {
            Game::Lua::PushValue(L, tooltip);
            Game::Lua::PCall(L, 1, 0, errIdx);
        }
    }
    Game::Lua::SetTop(L, top);
}

void Forget() {
    g_shown = 0;
    g_fading = false;
}

void OnFrameTick() {
    void *tooltip = Tooltip();
    if (tooltip == nullptr || g_duration == nullptr || !Object::InWorld() ||
        Object::ReadGlobal<uint64_t>(Offsets::VAR_MOUSEOVER_GUID) != 0) {
        Forget();
        return;
    }
    const struct {
        CVar::Handle cvar;
        uint64_t guid;
    } sources[] = {
        {g_interact, SoftInteract::Get()},
        {g_locked, Reason::Selection()},
        {g_enemy, SoftUnit::Get(SoftUnit::Side::Enemy)},
        {g_friend, SoftUnit::Get(SoftUnit::Side::Friend)},
    };
    const uint32_t now = Time::Clock::NowMs();
    for (const auto &source : sources) {
        if (CVar::Int(source.cvar) == 0 || source.guid == 0)
            continue;
        if (source.guid != g_shown) {
            g_shown = source.guid;
            g_shownAt = now;
            g_fading = true;
            Show(tooltip, source.guid);
            return;
        }
        const int duration = CVar::Int(g_duration);
        if (!g_fading || duration <= 0 || static_cast<int32_t>(now - (g_shownAt + static_cast<uint32_t>(duration))) < 0)
            return;
        g_fading = false;
        if (StillOurs(tooltip))
            CallMethod("FadeOut");
        return;
    }
    if (g_shown != 0 && StillOurs(tooltip))
        CallMethod("Hide");
    Forget();
}

const Tick::FrameTick::AutoSubscribe _tick{&OnFrameTick};

void Register() {
    g_interact = CVar::Register("SoftTargetTooltipInteract", "", "0");
    g_locked = CVar::Register("SoftTargetTooltipLocked", "", "0");
    g_enemy = CVar::Register("SoftTargetTooltipEnemy", "", "0");
    g_friend = CVar::Register("SoftTargetTooltipFriend", "", "0");
    g_duration = CVar::Register("SoftTargetTooltipDurationMs", "", "2000");
}

const Game::ModuleAutoRegister _autoreg{&Register};

} // namespace

} // namespace Target::SoftTargetTooltip

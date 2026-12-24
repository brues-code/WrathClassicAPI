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

// `inherit="prepend"` / `inherit="append"` on a <Scripts> handler element, as
// 3.80 has it (its script element loader, FUN_1405BE610): the element adds to
// the handler its templates set instead of replacing it.
//
//   <Button inherits="TruncatedTooltipScriptTemplate">
//     <Scripts>
//       <OnEnter inherit="prepend">self.Highlight:Show();</OnEnter>
//
// `prepend` runs the inherited handler first, then the element's; `append`
// runs the element's first. When the element has no handler of its own the
// inherited one stays. ClassicAPI's src/xml/ScriptInherit.cpp is the 1.12 port.
//
// The client's loader treats the element like any other: the node's handler
// replaces the template's (CSimpleFrame::LoadXML_Scripts unrefs the old one).
// A frame loads its templates' nodes inside its own node's load, through the
// same hooked loader and on the same frame, so:
//
//   before the node    Open notes each script whose last element in the node
//                      has `inherit` (the last element wins, as in the client)
//   after a template   Capture takes a ref on the frame's current handler for
//                      each noted script (the last template's wins)
//   after the node     Close joins each noted script's handler, now the
//                      node's own, with the captured one in a C closure that
//                      calls both with the arguments it gets, and puts it in
//                      the script's slot
//
// A template's own `inherit` elements are joined when that template's node
// closes, so a chain of templates builds up in order. The inherited handler is
// the slot's extrinsic one: an intrinsic type's handlers stay its own
// (Frame::ScriptBindings).

#include "xml/ScriptInherit.h"

#include "Game.h"
#include "frame/ScriptBindings.h"
#include "xml/Node.h"
#include "xml/ScriptSlot.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace Xml::ScriptInherit {

namespace {

constexpr int kNoRef = -2; // LUA_NOREF

enum class Mode { None, Prepend, Append };

Mode ModeOf(const void *element) {
    const char *v = Attr(element, "inherit");
    if (v == nullptr)
        return Mode::None;
    if (_stricmp(v, "prepend") == 0)
        return Mode::Prepend;
    if (_stricmp(v, "append") == 0)
        return Mode::Append;
    return Mode::None;
}

struct Noted {
    std::string script;
    Mode mode;
    int ref; // the inherited handler, or kNoRef
};

// A node whose noted scripts wait for its templates' handlers.
struct Entry {
    void *frame;
    const void *node;
    std::vector<Noted> scripts;
};

std::vector<Entry> g_open;

void Release(void *L, Noted &n) {
    if (n.ref != kNoRef)
        Game::Lua::Unref(L, Game::Lua::REGISTRY_INDEX, n.ref);
    n.ref = kNoRef;
}

// The joined handler: upvalue 1, then upvalue 2, each with every argument.
int __cdecl Chain(void *L) {
    const int n = Game::Lua::GetTop(L);
    Game::Lua::CheckStack(L, n + 1);
    for (int i = 1; i <= 2; ++i) {
        Game::Lua::PushValue(L, Game::Lua::UpvalueIndex(i));
        for (int a = 1; a <= n; ++a)
            Game::Lua::PushValue(L, a);
        Game::Lua::Call(L, n, 0);
    }
    return 0;
}

} // namespace

void Open(void *frame, const void *node) {
    const void *scripts = Child(node, "Scripts");
    if (scripts == nullptr)
        return;
    Entry e{frame, node, {}};
    for (const void *el = FirstChild(scripts); el != nullptr; el = NextSibling(el)) {
        const char *script = Tag(el);
        if (script == nullptr)
            continue;
        Noted *found = nullptr;
        for (Noted &n : e.scripts)
            if (_stricmp(n.script.c_str(), script) == 0)
                found = &n;
        if (found != nullptr)
            found->mode = ModeOf(el);
        else
            e.scripts.push_back({script, ModeOf(el), kNoRef});
    }
    e.scripts.erase(std::remove_if(e.scripts.begin(), e.scripts.end(),
                                   [](const Noted &n) { return n.mode == Mode::None; }),
                    e.scripts.end());
    if (!e.scripts.empty())
        g_open.push_back(std::move(e));
}

void Capture(void *frame) {
    void *L = Game::Lua::State();
    if (g_open.empty() || g_open.back().frame != frame || L == nullptr)
        return;
    for (Noted &n : g_open.back().scripts) {
        Release(L, n);
        ScriptSlot::ScriptIx *slot = ScriptSlot::Of(frame, n.script.c_str());
        const int handler = slot != nullptr ? Frame::ScriptBindings::ExtrinsicRef(slot) : 0;
        if (handler <= 0)
            continue;
        Game::Lua::RawGetI(L, Game::Lua::REGISTRY_INDEX, handler);
        n.ref = Game::Lua::Ref(L, Game::Lua::REGISTRY_INDEX);
    }
}

void Close(void *frame, const void *node) {
    if (g_open.empty() || g_open.back().frame != frame || g_open.back().node != node)
        return;
    Entry e = std::move(g_open.back());
    g_open.pop_back();
    void *L = Game::Lua::State();
    if (L == nullptr)
        return;
    for (Noted &n : e.scripts) {
        ScriptSlot::ScriptIx *slot = ScriptSlot::Of(frame, n.script.c_str());
        if (slot == nullptr || n.ref == kNoRef) {
            Release(L, n);
            continue; // the client has reported an unknown script; nothing to join
        }
        if (slot->luaRef <= 0) {
            slot->luaRef = n.ref; // the element has no handler: the inherited one stays
            n.ref = kNoRef;
        } else {
            const int own = slot->luaRef;
            const int first = n.mode == Mode::Prepend ? n.ref : own;
            const int second = n.mode == Mode::Prepend ? own : n.ref;
            Game::Lua::RawGetI(L, Game::Lua::REGISTRY_INDEX, first);
            Game::Lua::RawGetI(L, Game::Lua::REGISTRY_INDEX, second);
            Game::Lua::PushCClosure(L, &Chain, 2);
            slot->luaRef = Game::Lua::Ref(L, Game::Lua::REGISTRY_INDEX);
            Game::Lua::Unref(L, Game::Lua::REGISTRY_INDEX, own);
            Release(L, n);
        }
        slot->taint = nullptr;
    }
}

} // namespace Xml::ScriptInherit

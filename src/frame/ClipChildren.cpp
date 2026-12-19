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

// `frame:SetClipsChildren(clipsChildren)` / `frame:DoesClipChildren()`, as
// 3.80 has them, and the XML frame attribute `clipChildren`. Ported from
// ClassicAPI's frame/ClipChildren.cpp.
//
// A frame that clips its children draws its own regions and every frame under
// it only inside its own hit rect, and the mouse reaches them only there.
// Retail keeps the clipped frames in their own strata and levels (a talent
// button's glow draws at the button's level - 1, under its parent), so the
// clip applies per level, not by drawing the subtree in one piece the way the
// ScrollFrame draws its scroll child.
//
// Each level draws from five layer batches that all of the level's frames
// fill (CFrameStrataNode::BuildBatches). While any frame clips, the build is
// wrapped: the frames under a clipping frame are marked as being scrolled for
// the engine's pass, so it leaves them out, and when the engine finishes a
// layer's batch they fill batches of their own instead, one per level batch
// and nearest clipping frame. The level batch gets one callback per such
// batch, so the clipped regions draw right after the level's own regions of
// that layer, inside the clip rect. Everything a frame's render queues (a
// ScrollFrame's scroll child, a cooldown's swipe) lands in the clipped batch,
// so it is clipped too, and a ScrollFrame's draw intersects with the
// narrowed viewport, so nested clips hold. The frames draw with the mark
// cleared, so the notifications their regions raise reach the level.
//
// The callback draws as the ScrollFrame's does (RenderScrollChild 0x0096B610):
// it saves the transforms, intersects the clip rect with the current
// viewport, sets the screen projection over it, narrows the viewport to it,
// draws the batch and restores. The clip rect is the hit rect of the nearest
// clipping frame intersected with each clipping frame's above it.
//
// A clipping frame under a scroll child is drawn by the ScrollFrame's draw,
// frame by frame (FUN_SIMPLEFRAME_RENDER_SELF): its draw, children included,
// runs inside its own hit rect the same way.
//
// The mouse hit test (FUN_FRAME_TEST_HIT_RECT) gets the same rects: a point
// outside the hit rect of the frame, if it clips, or of any clipping ancestor
// misses. 3.80 counts every edge as inside.
//
// Turning the clip on or off marks every layer of the frame and of each frame
// under it changed, so the next build sorts their regions again. Reparenting a
// shown frame hides and shows it, which rebuilds its levels already.

#include "Game.h"
#include "Offsets.h"
#include "frame/Lifetime.h"
#include "frame/Methods.h"
#include "storm/List.h"
#include "ui/FrameObject.h"
#include "xml/FrameLoad.h"
#include "xml/Node.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

namespace Frame::ClipChildren {

namespace {

// CRect, DDC.
struct Rect {
    float minY, minX, maxY, maxX;
};

template <typename T> T &At(const void *object, uintptr_t offset) {
    return *reinterpret_cast<T *>(reinterpret_cast<uintptr_t>(object) + offset);
}

uint32_t &Flags(const void *frame) { return At<uint32_t>(frame, Offsets::OFF_FRAME_FLAGS); }
bool Clips(const void *frame) { return (Flags(frame) & Offsets::FRAME_FLAG_CLIPS_CHILDREN) != 0; }
bool Scrolled(const void *frame) { return (Flags(frame) & Offsets::FRAME_FLAG_BEING_SCROLLED) != 0; }
void *Parent(const void *frame) { return At<void *>(frame, Offsets::OFF_FRAME_PARENT); }
bool RectValid(const void *frame) {
    return (At<uint32_t>(frame, Offsets::OFF_FRAME_LAYOUT_FLAGS) & Offsets::LAYOUT_RECT_VALID) != 0;
}
const Rect &HitRect(const void *frame) { return At<Rect>(frame, Offsets::OFF_FRAME_HIT_RECT); }

// Frames with the flag; nothing to do while 0.
int g_clipping = 0;

// The frame itself when it clips, else its nearest clipping ancestor.
void *NearestRoot(void *frame) {
    for (void *p = frame; p != nullptr; p = Parent(p))
        if (Clips(p))
            return p;
    return nullptr;
}

// The clip rect for frames under `root`: its hit rect intersected with each
// clipping frame's above it. False when one has no valid rect.
bool ClipRect(const void *root, Rect &rect) {
    bool first = true;
    for (const void *p = root; p != nullptr; p = Parent(p)) {
        if (!Clips(p))
            continue;
        if (!RectValid(p))
            return false;
        const Rect &hit = HitRect(p);
        if (first) {
            rect = hit;
            first = false;
            continue;
        }
        if (rect.minX < hit.minX)
            rect.minX = hit.minX;
        if (rect.minY < hit.minY)
            rect.minY = hit.minY;
        if (hit.maxX < rect.maxX)
            rect.maxX = hit.maxX;
        if (hit.maxY < rect.maxY)
            rect.maxY = hit.maxY;
    }
    return !first;
}

bool Inside(const void *frame, const float *point) {
    for (const void *p = frame; p != nullptr; p = Parent(p)) {
        if (!Clips(p))
            continue;
        const Rect &rect = HitRect(p);
        if (point[0] < rect.minX || rect.maxX < point[0] || point[1] < rect.minY || rect.maxY < point[1])
            return false;
    }
    return true;
}

// ---- drawing inside a rect ----------------------------------------------------------------

using Draw_t = void (*)(void *arg);

// RenderScrollChild's body with `rect` for the ScrollFrame's hit rect and
// `draw(arg)` for its scroll child's draw.
void DrawInside(Rect rect, Draw_t draw, void *arg) {
    using Viewport_t = void(__cdecl *)(float *, float *, float *, float *, float *, float *);
    using SetViewport_t = void(__cdecl *)(float, float, float, float, float, float);
    using Convert_t = void(__cdecl *)(float, float, float *, float *);
    using ScreenProjection_t = void(__cdecl *)(const Rect *, const float *, float, int);
    using SetMatrix_t = void(__cdecl *)(const float *);

    void *device = At<void *>(nullptr, Offsets::VAR_GX_DEVICE);
    float projection[16];
    float view[16];
    std::memcpy(projection, &At<float>(device, Offsets::OFF_GX_DEVICE_PROJECTION), sizeof projection);
    const uint32_t level = At<uint32_t>(device, Offsets::OFF_GX_DEVICE_VIEW_LEVEL);
    std::memcpy(view, &At<float>(device, Offsets::OFF_GX_DEVICE_VIEW_STACK + level * sizeof view), sizeof view);

    float minX, maxX, minY, maxY, minZ, maxZ;
    reinterpret_cast<Viewport_t>(Offsets::FUN_GX_XFORM_VIEWPORT)(&minX, &maxX, &minY, &maxY, &minZ, &maxZ);
    const auto ndcToDdc = reinterpret_cast<Convert_t>(Offsets::FUN_NDC_TO_DDC);
    const auto ddcToNdc = reinterpret_cast<Convert_t>(Offsets::FUN_DDC_TO_NDC);
    float left = 0.0f, bottom = 0.0f, right = 0.0f, top = 0.0f;
    ndcToDdc(minX, minY, &left, &bottom);
    ndcToDdc(maxX, maxY, &right, &top);
    if (left > rect.minX)
        rect.minX = left;
    if (right < rect.maxX)
        rect.maxX = right;
    if (bottom > rect.minY)
        rect.minY = bottom;
    if (top < rect.maxY)
        rect.maxY = top;
    if (!(rect.minX < rect.maxX && rect.minY < rect.maxY))
        return;

    const float offset[2] = {0.0f, 0.0f};
    reinterpret_cast<ScreenProjection_t>(Offsets::FUN_CAMERA_SETUP_SCREEN_PROJECTION)(&rect, offset, 0.0f, 0);
    ddcToNdc(rect.minX, rect.minY, &rect.minX, &rect.minY);
    ddcToNdc(rect.maxX, rect.maxY, &rect.maxX, &rect.maxY);
    if (rect.minX < 0.0f) {
        rect.maxX -= rect.minX;
        rect.minX = 0.0f;
    }
    if (rect.maxX > 1.0f) {
        rect.minX -= rect.maxX - 1.0f;
        rect.maxX = 1.0f;
    }
    if (rect.minY < 0.0f) {
        rect.maxY -= rect.minY;
        rect.minY = 0.0f;
    }
    if (rect.maxY > 1.0f) {
        rect.minY -= rect.maxY - 1.0f;
        rect.maxY = 1.0f;
    }
    const auto setViewport = reinterpret_cast<SetViewport_t>(Offsets::FUN_GX_XFORM_SET_VIEWPORT);
    if (rect.minX < rect.maxX && rect.minY < rect.maxY) {
        setViewport(rect.minX, rect.maxX, rect.minY, rect.maxY, 0.0f, 1.0f);
        draw(arg);
    }
    reinterpret_cast<SetMatrix_t>(Offsets::FUN_GX_XFORM_SET_PROJECTION)(projection);
    reinterpret_cast<SetMatrix_t>(Offsets::FUN_GX_XFORM_SET_VIEW)(view);
    setViewport(minX, maxX, minY, maxY, minZ, maxZ);
}

// ---- the clipped batches ------------------------------------------------------------------

using BatchOp_t = void(__fastcall *)(void *batch, void *edx);
using Callback_t = void(__cdecl *)(void *param);
using QueueCallback_t = void(__fastcall *)(void *batch, void *edx, Callback_t fn, void *param);
using EmitLayer_t = void(__fastcall *)(void *frame, void *edx, void *batch, uint32_t layer);

void BatchOp(uintptr_t fn, void *batch) { reinterpret_cast<BatchOp_t>(fn)(batch, nullptr); }

// One level batch's regions under one clipping frame.
struct Record {
    alignas(4) uint8_t batch[Offsets::RENDER_BATCH_SIZE];
    void *clipRoot;
    bool live;
    unsigned pass; // the build that last queued it
};

using Key = std::pair<const void *, const void *>; // level batch, clipping frame
std::map<Key, Record *> g_records;
// Records whose clipping frame is gone. A level batch may hold their callback
// until its next rebuild, which makes it a no-op; they are freed when the next
// UI loads, after every level has been rebuilt.
std::vector<Record *> g_dead;

// The build in progress: the level and the frames under a clipping frame the
// engine's pass leaves out.
void *g_buildNode = nullptr;
std::vector<void *> g_buildFrames;
unsigned g_pass = 0;

void __cdecl DrawClipped(void *param) {
    auto *r = static_cast<Record *>(param);
    Rect rect;
    if (!r->live || !ClipRect(r->clipRoot, rect))
        return;
    DrawInside(rect, [](void *batch) { reinterpret_cast<Callback_t>(Offsets::FUN_RENDER_BATCH_DRAW)(batch); },
               r->batch);
}

Record *RecordFor(void *levelBatch, void *clipRoot) {
    Record *&r = g_records[Key(levelBatch, clipRoot)];
    if (r == nullptr) {
        r = new Record{};
        r->clipRoot = clipRoot;
        r->live = true;
        BatchOp(Offsets::FUN_RENDERBATCH_CONSTRUCT, r->batch);
    }
    return r;
}

void MarkScrolled(bool on) {
    for (void *f : g_buildFrames) {
        if (on)
            Flags(f) |= Offsets::FRAME_FLAG_BEING_SCROLLED;
        else
            Flags(f) &= ~static_cast<uint32_t>(Offsets::FRAME_FLAG_BEING_SCROLLED);
    }
}

// The engine is finishing `levelBatch`, layer `layer` of the level being
// built: the frames it left out fill their clipped batches, each hooked onto
// the level batch once.
void EmitClipped(void *levelBatch, uint32_t layer) {
    MarkScrolled(false);
    std::vector<Record *> used;
    for (void *frame : g_buildFrames) {
        Record *r = RecordFor(levelBatch, NearestRoot(frame));
        if (r->pass != g_pass) {
            r->pass = g_pass;
            BatchOp(Offsets::FUN_RENDERBATCH_CLEAR, r->batch);
            reinterpret_cast<QueueCallback_t>(Offsets::FUN_RENDERBATCH_QUEUE_CALLBACK)(levelBatch, nullptr,
                                                                                    &DrawClipped, r);
            used.push_back(r);
        }
        const void *vtable = At<const void *>(frame, 0);
        At<EmitLayer_t>(vtable, Offsets::VTBL_FRAME_ON_FRAME_RENDER)(frame, nullptr, r->batch, layer);
    }
    for (Record *r : used)
        BatchOp(Offsets::FUN_RENDERBATCH_FINISH, r->batch);
    MarkScrolled(true);
}

BatchOp_t g_origFinish = nullptr;

void __fastcall Finish_h(void *batch, void *edx) {
    if (g_buildNode != nullptr) {
        const auto first = reinterpret_cast<uintptr_t>(g_buildNode) + Offsets::OFF_STRATA_NODE_BATCHES;
        const auto at = reinterpret_cast<uintptr_t>(batch);
        if (at >= first && at < first + Offsets::FRAME_DRAW_LAYER_COUNT * Offsets::RENDER_BATCH_SIZE &&
            (at - first) % Offsets::RENDER_BATCH_SIZE == 0)
            EmitClipped(batch, static_cast<uint32_t>((at - first) / Offsets::RENDER_BATCH_SIZE));
    }
    g_origFinish(batch, edx);
}

const Game::HookAutoRegister _finishHook{Offsets::FUN_RENDERBATCH_FINISH, reinterpret_cast<void *>(&Finish_h),
                                         reinterpret_cast<void **>(&g_origFinish)};

using BuildBatches_t = int(__fastcall *)(void *node, void *edx);
BuildBatches_t g_origBuild = nullptr;

int __fastcall BuildBatches_h(void *node, void *edx) {
    if (g_clipping == 0 || At<uint32_t>(node, Offsets::OFF_STRATA_NODE_BATCH_DIRTY) == 0)
        return g_origBuild(node, edx);
    g_buildFrames.clear();
    const int32_t linkOffset = At<int32_t>(node, Offsets::OFF_STRATA_NODE_FRAMES_LINK);
    for (uintptr_t f = At<uintptr_t>(node, Offsets::OFF_STRATA_NODE_FRAMES_HEAD); Storm::IsNode(f);
         f = At<uintptr_t>(reinterpret_cast<void *>(f + linkOffset), 4)) {
        void *frame = reinterpret_cast<void *>(f);
        if (!Scrolled(frame) && NearestRoot(frame) != nullptr)
            g_buildFrames.push_back(frame);
    }
    if (g_buildFrames.empty())
        return g_origBuild(node, edx);
    MarkScrolled(true);
    g_buildNode = node;
    ++g_pass;
    const int result = g_origBuild(node, edx);
    g_buildNode = nullptr;
    MarkScrolled(false);
    g_buildFrames.clear();
    return result;
}

const Game::HookAutoRegister _buildHook{Offsets::FUN_STRATA_NODE_BUILD_BATCHES,
                                        reinterpret_cast<void *>(&BuildBatches_h),
                                        reinterpret_cast<void **>(&g_origBuild)};

// A clipping frame the ScrollFrame draws: its draw, children included, inside
// its own hit rect.
using RenderSelf_t = void(__fastcall *)(void *frame, void *edx);
RenderSelf_t g_origRenderSelf = nullptr;

void __fastcall RenderSelf_h(void *frame, void *edx) {
    if (g_clipping == 0 || !Clips(frame)) {
        g_origRenderSelf(frame, edx);
        return;
    }
    if (RectValid(frame))
        DrawInside(HitRect(frame), [](void *f) { g_origRenderSelf(f, nullptr); }, frame);
}

const Game::HookAutoRegister _renderSelfHook{Offsets::FUN_SIMPLEFRAME_RENDER_SELF,
                                             reinterpret_cast<void *>(&RenderSelf_h),
                                             reinterpret_cast<void **>(&g_origRenderSelf)};

// ---- the mouse ----------------------------------------------------------------------------

using TestHitRect_t = int(__fastcall *)(void *frame, void *edx, const float *point);
TestHitRect_t g_origTestHitRect = nullptr;

int __fastcall TestHitRect_h(void *frame, void *edx, const float *point) {
    const int hit = g_origTestHitRect(frame, edx, point);
    return hit != 0 && g_clipping != 0 && !Inside(frame, point) ? 0 : hit;
}

const Game::HookAutoRegister _hitHook{Offsets::FUN_FRAME_TEST_HIT_RECT, reinterpret_cast<void *>(&TestHitRect_h),
                                      reinterpret_cast<void **>(&g_origTestHitRect)};

// ---- the flag -----------------------------------------------------------------------------

// Marks every layer of `frame` and of each frame under it changed.
void MarkSubtree(void *frame) {
    using Notify_t = void(__fastcall *)(void *frame, void *edx, uint32_t layer);
    for (uint32_t layer = 0; layer < Offsets::FRAME_DRAW_LAYER_COUNT; ++layer)
        reinterpret_cast<Notify_t>(Offsets::FUN_SIMPLEFRAME_NOTIFY_DRAW_LAYER_CHANGED)(frame, nullptr, layer);
    for (uintptr_t n = At<uintptr_t>(frame, Offsets::OFF_FRAME_CHILDREN_HEAD); Storm::IsNode(n);
         n = At<uintptr_t>(reinterpret_cast<void *>(n), Offsets::OFF_FRAME_CHILD_NODE_NEXT))
        MarkSubtree(At<void *>(reinterpret_cast<void *>(n), Offsets::OFF_FRAME_CHILD_NODE_FRAME));
}

void Set(void *frame, bool on) {
    if (Clips(frame) == on)
        return;
    if (on)
        Flags(frame) |= Offsets::FRAME_FLAG_CLIPS_CHILDREN;
    else
        Flags(frame) &= ~static_cast<uint32_t>(Offsets::FRAME_FLAG_CLIPS_CHILDREN);
    g_clipping += on ? 1 : -1;
    MarkSubtree(frame);
}

void OnFrameDestroyed(void *frame) {
    if (Clips(frame))
        --g_clipping;
    for (auto it = g_records.begin(); it != g_records.end();) {
        Record *r = it->second;
        if (r->clipRoot != frame) {
            ++it;
            continue;
        }
        r->live = false;
        BatchOp(Offsets::FUN_RENDERBATCH_CLEAR, r->batch);
        g_dead.push_back(r);
        it = g_records.erase(it);
    }
}

const Frame::Lifetime::OnDestroyed _destroyed{&OnFrameDestroyed};

void OnFrameNode(void *frame, const void *node, void * /*status*/) {
    const char *value = Xml::Attr(node, "clipChildren");
    if (value == nullptr || *value == '\0')
        return;
    using StringToBool_t = int(__cdecl *)(const char *);
    Set(frame, reinterpret_cast<StringToBool_t>(Offsets::FUN_STRING_TO_BOOL)(value) != 0);
}

const Xml::FrameLoad::AutoSubscribe _xml{&OnFrameNode};

void *Self(void *L) {
    return UI::FrameObject::ResolveSelf(L, UI::FrameObject::TypeId(Offsets::VAR_SIMPLEFRAME_OBJECT_TYPE));
}

int __cdecl Script_SetClipsChildren(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    if (Game::Lua::Type(L, 2) <= Game::Lua::TYPE_NIL) {
        Game::Lua::Error(L, "Usage: self:SetClipsChildren(clipsChildren)");
        return 0;
    }
    Set(frame, Game::Lua::ToBoolean(L, 2) != 0);
    return 0;
}

int __cdecl Script_DoesClipChildren(void *L) {
    void *frame = Self(L);
    if (frame == nullptr)
        return 0;
    Game::Lua::PushBool(L, Clips(frame));
    return 1;
}

const Frame::Methods::Entry kMethods[] = {
    {"SetClipsChildren", &Script_SetClipsChildren},
    {"DoesClipChildren", &Script_DoesClipChildren},
};

const Frame::Methods::AutoRegister _methods{kMethods, 2};

// A new UI: every level the dead records' callbacks were in has been rebuilt.
void FreeDead() {
    using Destructor_t = void(__fastcall *)(void *batch, void *edx, uint32_t flags);
    for (Record *r : g_dead) {
        const void *vtable = At<const void *>(r->batch, 0);
        At<Destructor_t>(vtable, 0)(r->batch, nullptr, 0);
        delete r;
    }
    g_dead.clear();
}

const Game::ModuleAutoRegister _autoreg{&FreeDead};

} // namespace

} // namespace Frame::ClipChildren

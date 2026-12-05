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

// Retail-like `/reload`: pick up new addon folders and new files without
// restarting the client. Ported from ClassicAPI's `src/addons/Rescan.cpp`,
// re-derived for 3.3.5 offsets/ABIs. Three engine limitations block this on a
// stock client, each fixed with the engine's own machinery:
//
//   1. FILE VISIBILITY. Every relative-path read resolves through a loose-file
//      index (see Offsets.h, "Loose-file index"); a file created after the
//      index was built — a new addon's TOC, a new .lua in an existing addon —
//      is invisible, and a deleted one still resolves to a path that no longer
//      opens. 3.80.2 refills its index from `Interface/AddOns/` at every
//      registry rebuild, never the rest of the install. We rebuild just the
//      `Interface\AddOns\` part: under the index lock, erase every key with
//      that prefix (the engine's own per-node erase), then walk
//      `Interface\AddOns\` below each of the build's three roots, in the
//      build's order, with the build's own callback — so the keys, paths and
//      first-root-wins collisions are exactly what a full build gives, and
//      the rest of the index (the whole install's art, sound and data) is
//      left alone. Before the first build there is nothing to refresh: the first
//      lookup builds everything. New files in EXISTING addons then need
//      nothing more — the per-addon loader re-reads the TOC each load pass,
//      so once visible they load.
//
//      Every walk of that tree also takes 3.80.2's folder rules: no folder
//      whose name starts with a dot (`.git`), and none 17 or more levels below
//      `Interface\AddOns\` (the addon folders are level 1). The walk callback
//      is hooked for that, so the engine's own full builds follow them too.
//
//   2. REGISTRY MEMBERSHIP. The addon registry is built once at login; new
//      folders are never walked. We replay the login scan's disk walk verbatim
//      (`FUN_ADDON_SCAN_DISK_DIRS` with the engine's own per-directory
//      callback, which feeds the dedup-safe TOC parser), so new folders
//      register as normal entries — then mirror the two registry structures
//      the scan's other passes fill: the reverse-LoadWith lists and the flat
//      `GetNumAddOns` display array.
//
//   3. METADATA IMMUTABILITY. The parser's dedup guard makes a registered
//      entry's `##` metadata read-once. The engine's own complete per-entry
//      destructor (`FUN_ADDON_ENTRY_DESTROY` — frees every owned allocation and
//      self-unlinks from both the list and the hash) makes evict + re-register
//      safe: destroy the entry so the dedup guard MISSES, re-feed the name to
//      the parser, and it rebuilds from the edited TOC. Gated on an actual `##`
//      change (hash of the TOC's `##` lines only — file-reference edits load
//      natively and never trigger the evict path). A TOC that no longer reads
//      (folder deleted) evicts without re-registering.
//
// Runs from `ModuleAutoRegister` — WrathClassicAPI's in-game bootstrap
// (`UIBindings::Initialize`), which fires BEFORE FrameXML.toc / addons load on
// both login and every /reload. The engine then loads new entries natively.
// The window is also what makes eviction safe: the unload pass already ran
// (SavedVariables written from the OLD entry, loaded bytes cleared) and the
// load pass hasn't — nothing holds entry state.
//
// It also runs on every glue entry (`GlueEntryAutoRegister`), so a return to
// character select shows the addons on disk, as 3.80.2 rebuilds its registry
// at every glue Resume as well as at every world UI init. 3.3.5 builds its
// registry only at account login (LoginServerStatus -> InitializeAddOns), so
// a glue entry before any login finds no registry and the gate in `Run`
// skips it. On a return from the world, ClientDestroyGame has already run
// the unload pass before CGlueMgr::Resume, so the eviction window holds.
//
// Excluded from the evict path: `!!!WrathClassicAPI` (embedded; `Addons::
// Embedded` owns its entry) and `## Secure:` / SMSG-managed entries (the parser
// cannot restore packet-delivered state).
//
// NOTE the surgical discipline (ClassicAPI's hard-won lesson): never run the
// login-only teardown+rescan (`FUN_ADDON_INIT`) mid-/reload — it corrupts the
// registry. This module never runs bulk teardown; the only entry mutation
// beyond what a login scan produces is the per-entry evict above, which is (a)
// the engine's own complete destructor, (b) always preceded by the
// reverse-LoadWith scrub (the one reference the dtor can't clean), and (c)
// always followed by the same fix-ups a new registration gets.

#include "Game.h"
#include "Offsets.h"
#include "addons/EngineIO.h"
#include "addons/Registry.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Addons::Rescan {

namespace {

// ── Engine entry points (3.3.5 ABIs; see Offsets.h) ──
using ScanDiskDirs_t = int(__cdecl *)(const char *basePath, const void *pattern,
                                      void *callback, void *userParam,
                                      int includeHidden);
using EntryDestroy_t = void(__stdcall *)(void *entry);
using HashLookup_t = uint8_t *(__thiscall *)(void *nameHash, const char *name);
using DescGrow_t = void(__thiscall *)(void *desc, uint32_t newCap);
using QuantumCalc_t = uint32_t(__thiscall *)(void *desc, uint32_t needed);
using Qsort_t = void(__cdecl *)(void *base, uint32_t num, uint32_t width,
                                void *compare);
using ScanDirCb_t = bool(__cdecl *)(const uint8_t *parms);
using ProcessDirFast_t = bool(__cdecl *)(const char *dir, void *cookie,
                                         void *callback,
                                         bool treatSymlinksAsFiles);
using IsDirectory_t = bool(__cdecl *)(const char *path);
using MakeBackslashPath_t = void(__cdecl *)(const char *src, char *dst,
                                            uint32_t dstSize);
using ForceTrailingSeparator_t = void(__cdecl *)(char *buf, uint32_t size,
                                                 char sep);
using HashErase_t = void(__thiscall *)(void *map, void *retIter, void *cont,
                                       void *node);

// The engine's ubiquitous growable-array descriptor.
struct Desc {
    uint32_t cap;
    uint32_t count;
    uint32_t *data;
    uint32_t quantum;
};

// `FUN_TOC_PARSER` takes its `const char *name` in EAX (see Embedded.cpp).
void CallTocParser(const char *name) {
    const uint32_t fn = Offsets::FUN_TOC_PARSER;
    __asm {
        mov eax, name
        call fn
    }
}

// Append one dword to a descriptor, mirroring the engine's inline
// grow-and-append: round the needed cap up to the quantum — computed by the
// engine's own quantum calc when the desc has none — grow via the site's grow
// instantiation (which reallocs `data` and writes `cap`), then append.
void DescAppend(Desc *desc, uint32_t value, DescGrow_t grow) {
    uint32_t needed = desc->count + 1;
    if (desc->cap < needed) {
        uint32_t quantum = desc->quantum;
        if (quantum == 0) {
            auto calc =
                reinterpret_cast<QuantumCalc_t>(Offsets::FUN_DESC_QUANTUM_CALC);
            quantum = calc(desc, needed);
        }
        if (quantum != 0 && needed % quantum != 0)
            needed += quantum - needed % quantum;
        grow(desc, needed);
    }
    desc->data[desc->count++] = value;
}

// By-name registry lookup via the engine's own hash resolver. Unlike 1.12,
// 3.3.5's `FUN_ADDON_HASH_LOOKUP` returns the entry base directly (no desc
// offset to subtract).
uintptr_t ResolveEntryByName(const char *name) {
    auto lookup = reinterpret_cast<HashLookup_t>(Offsets::FUN_ADDON_HASH_LOOKUP);
    return reinterpret_cast<uintptr_t>(
        lookup(reinterpret_cast<void *>(Offsets::VAR_ADDON_NAME_HASH), name));
}

// ── Step 1: refresh the Interface\AddOns part of the loose-file index ──

constexpr char kAddOnsPrefix[] = "Interface\\AddOns\\";
constexpr size_t kAddOnsPrefixLength = sizeof(kAddOnsPrefix) - 1;
constexpr int kMaxAddOnsDepth = 17; // 3.80.2 recurses while depth < 0x11

// The cookie the index walk callback reads (see Offsets.h).
struct ScanDirCookie {
    uint32_t unused; // 1, as the engine's walks set it
    const char *root;
    uint32_t rootLength;
    const char *prefix;
};

// Index keys and walk prefixes are relative to a walk root, '\'-separated.
bool HasAddOnsPrefix(const char *relative) {
    return _strnicmp(relative, kAddOnsPrefix, kAddOnsPrefixLength) == 0;
}

// 3.80.2's folder rules, for the folder `name` inside `prefix` (the walk's
// relative path to its parent, with a trailing '\').
bool IsSkippedAddOnsFolder(const char *prefix, const char *name) {
    if (!HasAddOnsPrefix(prefix))
        return false;
    int depth = 1;
    for (const char *c = prefix + kAddOnsPrefixLength; *c != '\0'; ++c)
        if (*c == '\\')
            ++depth;
    return name[0] == '.' || depth >= kMaxAddOnsDepth;
}

// The index walk callback. A skipped folder returns true (keep walking its
// parent) without entering it, as the engine does for ".svn".
ScanDirCb_t ScanDirCb_o = nullptr;

bool __cdecl ScanDirCb_h(const uint8_t *parms) {
    if (parms[Offsets::OFF_PROCESS_DIR_PARMS_IS_DIR] != 0) {
        const auto *cookie = *reinterpret_cast<const ScanDirCookie *const *>(
            parms + Offsets::OFF_PROCESS_DIR_PARMS_COOKIE);
        const char *name = *reinterpret_cast<const char *const *>(
            parms + Offsets::OFF_PROCESS_DIR_PARMS_FILENAME);
        if (IsSkippedAddOnsFolder(cookie->prefix, name))
            return true;
    }
    return ScanDirCb_o(parms);
}

const Game::HookAutoRegister _scanDirHook{
    Offsets::FUN_SFILE_SCAN_DIR_CB, reinterpret_cast<void *>(&ScanDirCb_h),
    reinterpret_cast<void **>(&ScanDirCb_o)};

bool IsDirectory(const char *path) {
    return reinterpret_cast<IsDirectory_t>(Offsets::FUN_FILE_IS_DIRECTORY)(path);
}

// A VC8 std::string's text.
const char *StdStringText(uintptr_t str) {
    const uint32_t capacity = *reinterpret_cast<const uint32_t *>(
        str + Offsets::OFF_STD_STRING_CAPACITY);
    const uintptr_t buf = str + Offsets::OFF_STD_STRING_BUF;
    return capacity < 16 ? reinterpret_cast<const char *>(buf)
                         : *reinterpret_cast<const char *const *>(buf);
}

// Erase every index entry whose key is below Interface\AddOns\, through the
// map's own erase. Reads `next` before each erase, which frees the node.
void EraseAddOnsKeys() {
    auto erase = reinterpret_cast<HashErase_t>(Offsets::FUN_SFILE_HASH_ERASE);
    auto *map = reinterpret_cast<void *>(Offsets::VAR_SFILE_HASH);
    auto *list = reinterpret_cast<void *>(Offsets::VAR_SFILE_HASH_LIST);
    const uintptr_t head = *reinterpret_cast<const uintptr_t *>(
        static_cast<uintptr_t>(Offsets::VAR_SFILE_HASH_LIST_HEAD));
    uintptr_t node = *reinterpret_cast<const uintptr_t *>(head);
    while (node != head) {
        const uintptr_t next = *reinterpret_cast<const uintptr_t *>(node);
        if (HasAddOnsPrefix(StdStringText(node + Offsets::OFF_SFILE_HASH_NODE_KEY))) {
            uint32_t ret[2]; // the returned iterator, unused
            erase(map, ret, list, reinterpret_cast<void *>(node));
        }
        node = next;
    }
}

// Walk `<root>\Interface\AddOns\` into the index with the build's callback and
// a cookie for `root`, so each file gets the key and path the build's walk of
// `root` gives it. `root` is normalized as the build normalizes it.
void WalkAddOnsBelow(const char *rootPath) {
    char root[512];
    reinterpret_cast<MakeBackslashPath_t>(Offsets::FUN_STRING_MAKE_BACKSLASH_PATH)(
        rootPath, root, sizeof(root));
    reinterpret_cast<ForceTrailingSeparator_t>(
        Offsets::FUN_STRING_FORCE_TRAILING_SEPARATOR)(root, sizeof(root), '\\');

    char dir[512];
    std::snprintf(dir, sizeof(dir), "%s%s", root, kAddOnsPrefix);
    if (!IsDirectory(dir))
        return;
    ScanDirCookie cookie{1, root, static_cast<uint32_t>(std::strlen(root)),
                         kAddOnsPrefix};
    reinterpret_cast<ProcessDirFast_t>(Offsets::FUN_FILE_PROCESS_DIR_FAST)(
        dir, &cookie, reinterpret_cast<void *>(Offsets::FUN_SFILE_SCAN_DIR_CB),
        false);
}

// Rebuild the index's Interface\AddOns\ entries from disk: erase them, then
// walk that folder below the build's three roots in the build's order
// (BuildFileSystemHash), so first-root-wins collisions resolve as in a full
// build. Under the index lock, like every index access, so the async loader
// threads never see it half-done. Before the first build (or after the
// engine's own clear) there is nothing to refresh.
void RefreshAddOnsIndex() {
    auto *lock = reinterpret_cast<CRITICAL_SECTION *>(
        static_cast<uintptr_t>(Offsets::VAR_SFILE_HASH_LOCK));
    EnterCriticalSection(lock);
    if (*reinterpret_cast<const uint8_t *>(
            static_cast<uintptr_t>(Offsets::VAR_SFILE_HASH_BUILT)) != 0) {
        EraseAddOnsKeys();

        const char *base =
            reinterpret_cast<const char *>(Offsets::VAR_SFILE_HASHED_BASE_PATH);
        const char *root =
            IsDirectory(base)
                ? base
                : reinterpret_cast<const char *>(Offsets::VAR_SFILE_CURRENT_DIR);
        if (IsDirectory(root))
            WalkAddOnsBelow(root);

        char data[512];
        std::snprintf(data, sizeof(data), "%s%s", root,
                      reinterpret_cast<const char *>(Offsets::VAR_SFILE_DATA_PATH));
        if (IsDirectory(data))
            WalkAddOnsBelow(data);

        const char *localeData =
            reinterpret_cast<const char *>(Offsets::VAR_SFILE_DATA_PATH2);
        if (localeData[0] != '\0' && IsDirectory(localeData))
            WalkAddOnsBelow(localeData);
    }
    LeaveCriticalSection(lock);
}

// ── Step 1.5: `##` metadata refresh (evict + re-register on change) ──

// The embedded addon's name — its entry is owned by `Addons::Embedded` (head
// re-link + filter byte) and never refreshed here.
constexpr const char *kEmbeddedAddon = "!!!WrathClassicAPI";

// name → FNV-1a hash of the addon's `##` lines, as last parsed. Per-process on
// purpose: the registry persists across /reload, and a stale hash after a full
// re-login scan only causes one harmless re-parse of already-current metadata.
std::unordered_map<std::string, uint32_t> g_metaHash;

// Read `<name>`'s base TOC exactly as the parser does — through the (hooked)
// FUN_FILE_READ. Caller frees `*buf` via Storm.
bool ReadToc(const char *name, void **buf, size_t *size) {
    char path[260];
    std::snprintf(path, sizeof(path), "Interface\\AddOns\\%s\\%s.toc", name, name);
    auto read = reinterpret_cast<Addons::EngineIO::FileReadFn>(
        static_cast<uintptr_t>(Offsets::FUN_FILE_READ));
    *buf = nullptr;
    *size = 0;
    return read(0, path, buf, size, 1, 1, 0) != 0 && *buf != nullptr;
}

// FNV-1a over the TOC's `##` lines only. File-reference lines are excluded on
// purpose — the load pass re-reads those every /reload anyway. Line terminators
// are excluded (CRLF↔LF is not a metadata change); a per-line separator keeps
// adjacent lines from concatenating. The BOM skip mirrors the parser.
uint32_t HashTocMetadata(const char *buf, size_t size) {
    uint32_t h = 2166136261u;
    size_t i = 0;
    if (size >= 3 && static_cast<uint8_t>(buf[0]) == 0xEF &&
        static_cast<uint8_t>(buf[1]) == 0xBB &&
        static_cast<uint8_t>(buf[2]) == 0xBF)
        i = 3;
    while (i < size) {
        size_t end = i;
        while (end < size && buf[end] != '\n')
            ++end;
        size_t stop = end;
        while (stop > i && buf[stop - 1] == '\r')
            --stop;
        if (stop - i >= 2 && buf[i] == '#' && buf[i + 1] == '#') {
            for (size_t k = i; k < stop; ++k) {
                h ^= static_cast<uint8_t>(buf[k]);
                h *= 16777619u;
            }
            h ^= '\n';
            h *= 16777619u;
        }
        i = end + 1;
    }
    return h;
}

// True when the entry never takes the evict path: the embedded addon and
// SMSG-managed secure entries.
bool IsRefreshExempt(uintptr_t entry, const char *name) {
    return name == nullptr || std::strcmp(name, kEmbeddedAddon) == 0 ||
           *reinterpret_cast<const uint8_t *>(
               entry + Offsets::OFF_ADDON_ENTRY_SECURE) != 0;
}

// Read + hash `<name>`'s `##` lines. False when the TOC doesn't read.
bool TryHashToc(const char *name, uint32_t *outHash) {
    void *buf = nullptr;
    size_t size = 0;
    if (!ReadToc(name, &buf, &size))
        return false;
    *outHash = HashTocMetadata(static_cast<const char *>(buf), size);
    reinterpret_cast<Addons::EngineIO::SMemFreeFn>(
        static_cast<uintptr_t>(Offsets::FUN_STORM_SMEM_FREE))(buf, __FILE__,
                                                              __LINE__, 0);
    return true;
}

// Remove every pointer to `victim` from the OTHER entries' reverse-LoadWith
// lists — the one reference the destructor cannot clean. Without this, the
// loader's post-ADDON_LOADED loop dereferences freed memory.
void ScrubReverseLoadWith(uintptr_t victim) {
    ForEachEntry([victim](uintptr_t entry) {
        if (entry == victim)
            return;
        auto *desc = reinterpret_cast<Desc *>(
            entry + Offsets::OFF_ADDON_REVLOADWITH_DESC);
        uint32_t w = 0;
        for (uint32_t r = 0; r < desc->count; ++r)
            if (desc->data[r] != static_cast<uint32_t>(victim))
                desc->data[w++] = desc->data[r];
        desc->count = w;
    });
}

// The refresh pass. Walks the registry comparing each entry's current `##` hash
// against the last-parsed one; on change (or an unreadable TOC — deleted
// folder), evicts via the engine's destructor and, for changes, re-feeds the
// name to the parser. Victims are collected during the walk and processed after
// — the destructor unlinks the entry the iterator stands on. Returns true when
// anything was evicted.
bool RefreshChangedMetadata(std::vector<uintptr_t> &refreshed) {
    struct Victim {
        std::string name;
        uint32_t newHash;
        bool reRegister; // false: TOC unreadable — evict only
    };
    std::vector<Victim> victims;
    ForEachEntry([&victims](uintptr_t entry) {
        const char *name = *reinterpret_cast<const char *const *>(
            entry + Offsets::OFF_ADDON_ENTRY_NAME_PTR);
        if (IsRefreshExempt(entry, name))
            return;
        uint32_t h = 0;
        if (!TryHashToc(name, &h)) {
            victims.push_back({name, 0, false});
            return;
        }
        auto it = g_metaHash.find(name);
        if (it == g_metaHash.end())
            g_metaHash.emplace(name, h); // first sighting — seed only
        else if (it->second != h)
            victims.push_back({name, h, true});
    });

    bool anyEvicted = false;
    auto destroy =
        reinterpret_cast<EntryDestroy_t>(Offsets::FUN_ADDON_ENTRY_DESTROY);
    for (const Victim &v : victims) {
        const uintptr_t entry = ResolveEntryByName(v.name.c_str());
        if (entry == 0)
            continue;
        ScrubReverseLoadWith(entry);
        destroy(reinterpret_cast<void *>(entry));
        anyEvicted = true;
        if (!v.reRegister) {
            g_metaHash.erase(v.name);
            continue;
        }
        CallTocParser(v.name.c_str());
        const uintptr_t fresh = ResolveEntryByName(v.name.c_str());
        if (fresh != 0) {
            refreshed.push_back(fresh);
            g_metaHash[v.name] = v.newHash;
        } else {
            // Evicted but the parse didn't restore it (TOC became unreadable
            // between hash and parse) — treat as deleted.
            g_metaHash.erase(v.name);
        }
    }
    return anyEvicted;
}

// ── Step 2: registry rescan + mirrored fix-ups ────────────────────────

// The scan tail loop's reverse-LoadWith build, restricted to pairs involving a
// newly registered entry (login already linked old→old pairs; a pair is missing
// exactly when one side is new).
void FixupReverseLoadWith(const std::vector<uintptr_t> &added) {
    auto isNew = [&added](uintptr_t e) {
        return std::find(added.begin(), added.end(), e) != added.end();
    };
    auto grow =
        reinterpret_cast<DescGrow_t>(Offsets::FUN_ADDON_REVLOADWITH_GROW);
    ForEachEntry([&](uintptr_t entry) {
        const bool entryIsNew = isNew(entry);
        const uint32_t count = *reinterpret_cast<const uint32_t *>(
            entry + Offsets::OFF_ADDON_LOADWITH_COUNT);
        auto names = *reinterpret_cast<const char *const *const *>(
            entry + Offsets::OFF_ADDON_LOADWITH_ARRAY);
        for (uint32_t i = 0; i < count; ++i) {
            const uintptr_t target = ResolveEntryByName(names[i]);
            if (target == 0 || (!entryIsNew && !isNew(target)))
                continue;
            DescAppend(reinterpret_cast<Desc *>(
                           target + Offsets::OFF_ADDON_REVLOADWITH_DESC),
                       static_cast<uint32_t>(entry), grow);
        }
    });
}

// Rebuild the `GetNumAddOns`/`GetAddOnInfo(i)` name-pointer array from the
// linked list, skipping filtered entries (keeps `!!!WrathClassicAPI` hidden),
// then sort with the engine's own comparator to restore alphabetical order.
void RebuildDisplayArray() {
    auto desc = reinterpret_cast<Desc *>(
        static_cast<uintptr_t>(Offsets::VAR_ADDON_ARRAY_CAP));
    auto grow = reinterpret_cast<DescGrow_t>(Offsets::FUN_ADDON_ARRAY_GROW);
    desc->count = 0;
    ForEachEntry([&](uintptr_t entry) {
        if (*reinterpret_cast<const uint8_t *>(
                entry + Offsets::OFF_ADDON_ENTRY_FILTER_OUT) != 0)
            return;
        DescAppend(desc,
                   *reinterpret_cast<const uint32_t *>(
                       entry + Offsets::OFF_ADDON_ENTRY_NAME_PTR),
                   grow);
    });
    auto qsort = reinterpret_cast<Qsort_t>(Offsets::FUN_CRT_QSORT);
    qsort(desc->data, desc->count, 4,
          reinterpret_cast<void *>(Offsets::FUN_ADDON_NAME_COMPARE));
}

void Run() {
    // Registry populated (login scan ran) — always true by the first in-world
    // bootstrap, but it is the state the steps below mutate, so gate explicitly.
    if (*reinterpret_cast<const uint8_t *>(
            static_cast<uintptr_t>(Offsets::VAR_ADDON_INITIALIZED)) == 0)
        return;

    RefreshAddOnsIndex();

    // Metadata refresh runs BEFORE the snapshot: a re-registered entry is alive
    // by snapshot time, so it lands in `before` and can never double-count in
    // `added`.
    std::vector<uintptr_t> refreshed;
    const bool evicted = RefreshChangedMetadata(refreshed);

    std::vector<uintptr_t> before;
    ForEachEntry([&before](uintptr_t entry) { before.push_back(entry); });

    // Replay login scan walk verbatim: engine walker + engine callback + engine
    // parser. The parser's dedup guard makes this a hash lookup per already-
    // registered addon; new folders register as complete, normal entries.
    auto scan =
        reinterpret_cast<ScanDiskDirs_t>(Offsets::FUN_ADDON_SCAN_DISK_DIRS);
    scan(reinterpret_cast<const char *>(Offsets::VAR_ADDON_PATH_PREFIX),
         reinterpret_cast<const void *>(Offsets::VAR_ADDON_SCAN_PATTERN),
         reinterpret_cast<void *>(Offsets::FUN_ADDON_DISK_DIR_CB),
         /*userParam=*/nullptr, /*includeHidden=*/0);

    std::vector<uintptr_t> added;
    ForEachEntry([&](uintptr_t entry) {
        if (std::find(before.begin(), before.end(), entry) == before.end())
            added.push_back(entry);
    });

    // Seed the metadata map for entries this reload registered, so the next
    // reload diffs a `##` edit against what was actually parsed.
    for (uintptr_t entry : added) {
        const char *name = *reinterpret_cast<const char *const *>(
            entry + Offsets::OFF_ADDON_ENTRY_NAME_PTR);
        uint32_t h = 0;
        if (!IsRefreshExempt(entry, name) && TryHashToc(name, &h))
            g_metaHash[name] = h;
    }

    if (added.empty() && refreshed.empty() && !evicted)
        return;

    // Refreshed entries need the same link fix-ups a new folder gets.
    std::vector<uintptr_t> linked = added;
    linked.insert(linked.end(), refreshed.begin(), refreshed.end());
    if (!linked.empty())
        FixupReverseLoadWith(linked);

    // After any eviction the display array still holds a freed name pointer.
    RebuildDisplayArray();
}

const Game::ModuleAutoRegister _autoreg{&Run};
const Game::GlueEntryAutoRegister _glueEntry{&Run};

} // namespace

} // namespace Addons::Rescan

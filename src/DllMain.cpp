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

// LichLoader front-end. LichCore.dll loads this DLL into Wow.exe and calls its
// `Load` export, which installs every hook. This file backs the core's
// Game::IHookHost with MinHook; all engine hooks and Lua registrations live in
// the loader-agnostic core (Bootstrap.cpp + the feature modules).

#include "Game.h"
#include "MinHook.h"

#include <windows.h>

// ---------------------------------------------------------------------------
// MinHook-backed IHookHost.
//
// The core records its hooks (Bootstrap.cpp's lifecycle hooks + every feature
// module's HookAutoRegister) and installs them through Game::IHookHost, never
// referencing a hook engine directly. This front-end supplies the MinHook
// implementation: each Install create + queue-enables the detour; Commit applies
// the whole queued batch in a single thread-freeze (MH_ApplyQueued).
//
// Keeping the batch in one freeze matters on machines whose security stack
// intercepts SuspendThread per call.
// ---------------------------------------------------------------------------
namespace {
struct MinHookHost final : Game::IHookHost {
    bool Install(uintptr_t target, void *detour, void **original) override {
        auto *t = reinterpret_cast<LPVOID>(target);
        if (MH_CreateHook(t, detour, original) != MH_OK)
            return false;
        // Queue only — Commit()'s single MH_ApplyQueued applies the whole batch.
        return MH_QueueEnableHook(t) == MH_OK;
    }
    bool Commit() { return MH_ApplyQueued() == MH_OK; }
};
MinHookHost g_host;
bool g_mhInitialized = false; // MH_Initialize succeeded (gates detach teardown)
} // namespace

// ---------------------------------------------------------------------------
// Hook install — in `Load`, never in DllMain.
//
// DllMain runs under the Windows loader lock, and MH_ApplyQueued freezes every
// process thread (CreateToolhelp32Snapshot + SuspendThread/GetThreadContext),
// which MinHook documents as unsafe under the lock. So DllMain installs nothing.
//
// LichCore calls `Load` once, on the game's main thread, from its detour on
// `InitializeGlobal` (0x004067F0): after every lichloader.txt DLL is mapped,
// outside the loader lock, in lichloader.txt order. That is before the engine,
// FrameScript and the glue screens exist, so every lifecycle hook — including
// the glue one inside CGlueMgr::Resume — is live before its first call.
// ---------------------------------------------------------------------------

// Returns 0 on success; LichCore reports any non-zero result to the user.
// Exported undecorated as "Load" via src/WrathClassicAPI.def.
extern "C" DWORD __cdecl Load() {
    if (MH_Initialize() != MH_OK)
        return 1;
    g_mhInitialized = true;

    // Core lifecycle hooks + the closure-pointer gate write (Bootstrap.cpp),
    // then the feature hooks declared via `Game::HookAutoRegister`. Create +
    // queue only.
    if (!Game::InstallCoreHooks(g_host) || !Game::RunHookRegistrations(g_host))
        return 1;

    // One thread-freeze that activates every queued hook at once.
    return g_host.Commit() ? 0 : 1;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
    } else if (reason == DLL_PROCESS_DETACH) {
        if (g_mhInitialized)
            MH_Uninitialize();
    }
    return TRUE;
}

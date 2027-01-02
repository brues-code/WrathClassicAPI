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

#pragma once

// All addresses derived against `C:\WoW\WoW 3.3.5\Wow.exe` via the Ghidra
// MCP server. Offsets happen to align with the ChromieCraft 3.3.5a
// extraction documented in `docs/BlizzardScriptAPI_3.3.5.md` because both
// derive from the same Blizzard build — but re-derived here as a check.
enum Offsets {
    // Engine's "valid Lua-C function pointer" range.
    // `FUN_0086B5A0` (the check itself) compares each closure's
    // function pointer against `[DAT_00D415B8, DAT_00D415BC)` — if it
    // falls outside, the engine errors with "Invalid function pointer: %p"
    // and crashes via Fatal Condition (ERROR #134). DLL-resident
    // closures are well outside `Wow.exe`'s `.text` range, so the
    // check must be neutered before any of our Script_* functions
    // are dispatched.
    //
    // Two ways to disable it. We use the data-write approach because
    // it doesn't install a hook — that lets us coexist with other DLLs
    // that also disable the check, without racing on hook installation
    // at the same function entry.
    VAR_VALID_FUNCPTR_LO = 0x00D415B8,
    VAR_VALID_FUNCPTR_HI = 0x00D415BC,

    // FrameScript event-table populator. Cdecl `(const char **list,
    // int count)`. Resizes the engine's output Event* array
    // `DAT_00D3F7D8` to `count` and fills it from `list`, allocating
    // hash-table entries for any names not already registered. Calling
    // this AGAIN with a list that includes the existing entries plus
    // our customs is non-destructive: existing IDs are preserved
    // because the engine looks each name up in its hash table first
    // (`FUN_004BC410`) and reuses the existing Event* entry.
    //
    // Stores name pointers by reference — does NOT copy. Names must
    // outlive the engine (string literals are fine).
    //
    // Used (called, not hooked) by `Event::Custom::RegisterReservedEvents`
    // to append our custom event names to the engine's table after
    // the engine has populated it.
    //
    // NOT used as the bootstrap hook target: the engine calls
    // FillEvents from BOTH `CGlueMgr` (login-screen Lua state, ~41
    // events) and in-game `GameUIInit` (in-game Lua state, ~722
    // events). Registering on the glue call puts our `Script_*`
    // closures into a state that's destroyed at world entry. See
    // `FUN_UIBINDINGS_INIT` below for the in-game-only hook target.
    FUN_FRAMESCRIPT_FILL_EVENTS = 0x0081B5F0,

    // UIBindings::Initialize. Called once, unconditionally, from
    // in-game `GameUIInit` (FUN_0052A980) at offset 0x0052AB32 —
    // and from nowhere else. The full GameUIInit sequence is
    // `FUN_00819BB0` (Lua state init) → `FUN_005120E0` (register all
    // engine Lua C functions) → `FUN_0081B5F0` (FrameScript_FillEvents
    // for the in-game state) → `FUN_0051D9B0` (CVars_Initialize) →
    // THIS → ... → `FUN_00814340` (load FrameXML.toc which loads
    // addons).
    //
    // Hooked POST as the `ModuleAutoRegister` bootstrap target.
    // It's the cleanest single-call signal that the in-game init
    // is mid-flight: both module prerequisites are satisfied
    // (engine globals registered AND in-game event table populated)
    // and FrameXML.toc / addons haven't loaded yet — so our globals
    // are visible to addon main chunks. Also avoids the
    // glue-vs-in-game state ambiguity of hooking FillEvents (which
    // fires for both) and avoids competing with other DLLs'
    // detours on hot Lua-init paths.
    //
    // Fires on login AND every /reload: GameUIInit is
    // CGGameUI::InitializeFrameXML, which the /reload path in
    // CGGameUI::Idle runs right after CGGameUI::Shutdown (and so after
    // UnloadAddOns has written the SavedVariables).
    FUN_UIBINDINGS_INIT = 0x005620F0,

    // CCharacterCreation::Initialize — resets the character-creation globals.
    // `void __cdecl(void)`. Its only caller is CGlueMgr::Resume (0x004DA5F0),
    // the login-screen (glue) setup: CGlueMgr::Initialize calls Resume once at
    // boot, ClientDestroyGame on every return from the world, Idle on a glue UI
    // reload, and the disconnect handler when glue was suspended.
    //
    // Resume, in order: FrameScript_Flush (destroys the Lua state and creates a
    // new, empty one), the engine's glue script-function registrations,
    // FrameScript_CreateEvents with the 41-entry glue event list,
    // CCharacterSelection::Initialize, this function, then the load of
    // Interface\GlueXML\GlueXML.toc and GLUE_EVENT_FRAMES_LOADED.
    //
    // Hooked POST as the glue sibling of `FUN_UIBINDINGS_INIT`: the new glue
    // Lua state has the engine's functions and events, and GlueXML has not
    // loaded yet. The detour fires `RunGlueModuleRegistrations()`, then
    // `RunGlueEntryCallbacks()`.
    FUN_CHARACTER_CREATION_INITIALIZE = 0x004E1C20,

    // ---- Character list (character select) --------------------------------
    //
    // CCharacterSelection::UpdateCharacterList — `void __cdecl(void)`. Runs
    // when a character list arrives: clears the roster, copies the
    // connection's CHARACTER_INFO array into it in array order
    // (ClientConnection::EnumerateCharacters, 0x006B1560), then selects
    // `lastCharacterIndex` (clamped to 0) and fires CHARACTER_LIST_UPDATE.
    // Only caller: 0x004DAB40 (the glue idle's character-list poll).
    FUN_CHARACTER_SELECTION_UPDATE_LIST = 0x004E4610,

    // ClientServices::Connection() — `ClientConnection * __cdecl(void)`.
    FUN_CLIENT_SERVICES_CONNECTION = 0x006B0970,
    // ClientServices::s_currentConnection, which Connection() returns (it
    // raises a fatal error when null; read this where it can be).
    VAR_CLIENT_CURRENT_CONNECTION = 0x00C79CF4,
    // ClientConnection::m_quitAfterLogout (uint8): a /quit is logging out.
    // HandleLogoutComplete (0x006B2180) tears the world down for the
    // character screen (ClientDestroyGame(1, 1, 0)), then quits on it.
    OFF_CLIENT_CONNECTION_QUIT_AFTER_LOGOUT = 0x2F58,
    // ClientDestroyGame — `void __cdecl(int charSelect, int resumeGlue, int
    // worldLogin)`: the world teardown, CGGameUI::Shutdown (PLAYER_LOGOUT)
    // among it. resumeGlue is 0 only from the engine's destroy (the client
    // closes); logout complete passes (1, 1, 0), a disconnect (0, 1, 0), a
    // failed character login (1, 1, 1).
    FUN_CLIENT_DESTROY_GAME = 0x00406510,
    // The connection's character list (TSGrowableArray<CHARACTER_INFO>), as
    // EnumerateCharacters reads it.
    OFF_CLIENT_CONNECTION_CHAR_COUNT = 0x2F10,
    OFF_CLIENT_CONNECTION_CHARS = 0x2F14,

    // CHARACTER_INFO: the SMSG_CHAR_ENUM record, plain data (no pointers).
    CHARACTER_INFO_SIZE = 0x188,
    OFF_CHARACTER_INFO_GUID = 0x0, // uint64

    // CCharacterSelection::s_characterList, the roster the glue Lua indices
    // (GetCharacterInfo, SelectCharacter, DeleteCharacter) address:
    // TSGrowableArray<CharacterSelectionDisplay>, each element starting with
    // its CHARACTER_INFO. Read by CGlueMgr::EnterWorld (0x004D9BD0).
    VAR_CHAR_SELECT_LIST_COUNT = 0x00B6B23C,
    VAR_CHAR_SELECT_LIST_DATA = 0x00B6B240,
    CHAR_SELECT_DISPLAY_SIZE = 0x198,

    // ClientServices::SetCharacterInfo — `void __cdecl(const CHARACTER_INFO *)`,
    // copies the record of the character entering the world. Only caller:
    // CGlueMgr::EnterWorld, right after it writes `lastCharacterIndex`.
    FUN_CLIENT_SERVICES_SET_CHARACTER_INFO = 0x006B1020,

    // ---- Account login (login screen) ---------------------------------------
    //
    // CGlueMgr::LoginServerLogin — `void __cdecl(const char *account,
    // char *password)`. What DefaultServerLogin calls (0x004DC260, its only
    // caller). Returns without starting when the TOS/EULA/scan guards fail or a
    // login is already running, and with an error dialog when either string is
    // empty. Otherwise copies the account into VAR_GLUE_ACCOUNT_NAME (`||` read
    // as `|`, at most 1279 bytes, SStrUpper), calls ClientServices::Logon and
    // zero-fills `password` up to its strlen.
    FUN_GLUE_LOGIN_SERVER_LOGIN = 0x004D8A30,
    VAR_GLUE_ACCOUNT_NAME = 0x00B6AA40, // CGlueMgr::m_accountName, char[1280]

    // StartAccountLogin — `void __cdecl(void)`, CGlueMgr.cpp static. Only
    // caller: CGlueMgr::Idle (0x004DAB40), on the main thread, when it sees
    // CGlueMgr::m_authenticated — the latch SetLoginStateAndResult
    // (0x004DA4B0) sets for LOGIN_STATE_AUTHENTICATED, after the server's SRP
    // proof verified. Starts the connection to the realm server.
    FUN_GLUE_START_ACCOUNT_LOGIN = 0x004D8BA0,

    // SStrUpper — `void __stdcall(char *text)`, in place.
    FUN_SSTR_UPPER = 0x0076F6C0,

    // SRP6_Client::BeginAuthentication — `int __thiscall(SRP6_Client *,
    // const char *account, const char *password)`, RET 8; 0 on success. Called
    // once per Grunt logon (Grunt::ClientLink::LogonNewSession, 0x008CD7E0,
    // which may run off the main thread) with the upper-cased, undecorated
    // account and the upper-cased password. Stores SHA1(account ":" password)
    // at OFF_SRP6_CLIENT_CREDENTIALS_HASH; nothing after it reads the
    // password, only that hash (CalculateProof's x = SHA1(salt, hash)).
    // Battle.net logons (an account with '@') never call it.
    FUN_SRP6_CLIENT_BEGIN_AUTHENTICATION = 0x009A8300,
    OFF_SRP6_CLIENT_CREDENTIALS_HASH = 0x70, // uint8[20]
    SRP6_CREDENTIALS_HASH_SIZE = 20,

    // ---- CSimpleEditBox -----------------------------------------------------
    //
    // VAR_EDITBOX_OBJECT_TYPE — CSimpleEditBox::s_objectType, lazily
    // ++VAR_SCRIPTOBJECT_TYPE_COUNTER (as at 0x00975310).
    // FUN_EDITBOX_SET_TEXT — `void __thiscall(CSimpleEditBox *, const char
    // *text, const char *taint)`, RET 8: replaces the text (DeleteSubstring +
    // Insert) and runs OnTextSet; does nothing when the text is unchanged.
    // The text is a char buffer of OFF_EDITBOX_TEXT_CAPACITY bytes holding
    // OFF_EDITBOX_TEXT_LENGTH bytes, with one uint32 character class per byte
    // at OFF_EDITBOX_TEXT_INFO. A password box draws a separate '*' string.
    VAR_EDITBOX_OBJECT_TYPE = 0x00DCE470,
    FUN_EDITBOX_SET_TEXT = 0x00966580,
    OFF_EDITBOX_TEXT = 0x2B4,          // char *
    OFF_EDITBOX_TEXT_INFO = 0x2B8,     // uint32 *
    OFF_EDITBOX_TEXT_LENGTH = 0x2C0,   // int32
    OFF_EDITBOX_TEXT_CAPACITY = 0x2CC, // uint32

    // The event-name → Event* output array maintained by
    // FrameScript_FillEvents. `vFireEvent` indexes by integer event
    // ID into this array. Reading [base + id*4] gives the Event*
    // entry; the name is at +0x14 inside the entry.
    VAR_EVENT_LIST_PTR = 0x00D3F7D8,
    VAR_EVENT_LIST_COUNT = 0x00D3F7D4,
    OFF_EVENT_ENTRY_NAME_IN_ENTRY = 0x14,

    // `void __cdecl vFireEvent(int eventID, const char *fmt, va_list args)`
    // The varargs version of FrameScript::FireEvent. Format string is
    // `%d`/`%u`/`%f`/`%s` tokens, one per payload value, no separators
    // or literals. Calling with `eventID < 0` is a no-op (the engine
    // bounds-checks against the event list count).
    FUN_VFIRE_EVENT = 0x0081AC90,
    // FrameScript_SignalEvent — `void __cdecl(uint index, lua_State *L, int
    // argCount)`: runs every listener's OnEvent with the top argCount values
    // (event name, arg1, …), which it leaves on the stack. FUN_VFIRE_EVENT is
    // its varargs front: with a listener, ++lua_taintexpected and, unless
    // lua_taintedclosure, lua_tainted = null; push the name and the values;
    // this; pop them; give lua_tainted back (same condition); then
    // --lua_taintexpected, not below 0. VAR_LUA_TAINTED is lua_tainted.
    FUN_FRAMESCRIPT_SIGNAL_EVENT = 0x0081AA00,
    VAR_LUA_TAINT_EXPECTED = 0x00D413A0,
    VAR_LUA_TAINTED_CLOSURE = 0x00D413A4,

    // Engine event IDs (slots in the event-name array at 0x00C24EB0, filled
    // by FUN_00608880), for Event::SignalHook observers. Every fire of these
    // reaches FUN_VFIRE_EVENT: directly (FrameScript_SignalEvent 0x0081B530),
    // through the per-frame deferred queue (FUN_00615020 → FUN_00614760), or
    // per unit token through FUN_SCRIPT_SEND_UNIT_SIGNAL.
    //   - PARTY_MEMBERS_CHANGED: the end of every SMSG_GROUP_LIST
    //     (FUN_006D8870) and the leave/disband paths, queued deferred.
    //   - RAID_ROSTER_UPDATE: the raid roster rebuilds (0x00572D74 …).
    //   - UNIT_<POWER> = UNIT_MANA + powerType and UNIT_MAX<POWER> =
    //     UNIT_MAXMANA + powerType, powerType 0..6 (mana, rage, focus, energy,
    //     happiness, runes, runic power); runes (5) has no event, so its two
    //     slots stay empty. Fired from the unit field watchers
    //     (FUN_0060C240), the group-member stats dispatcher (FUN_006CF740)
    //     and FUN_00740570, all through FUN_SCRIPT_SEND_UNIT_SIGNAL.
    //   - PLAYER_LOGIN / PLAYER_ENTERING_WORLD: CGGameUI::EnterWorld, directly.
    //   - The player's inventory slots, directly. InventoryUpdate (0x006DEDD0),
    //     the handler of slots 0..22 and 39..73, fires PLAYER_EQUIPMENT_CHANGED
    //     for the equipment (0..18) and PLAYERBANKSLOTS_CHANGED for the bank
    //     and bank-bag slots (39..73). BAG_UPDATE (FUN_BAG_ITEM_TO_BAG,
    //     FUN_BAG_SLOT_DIFF) fires for the bag (19..22), backpack (23..38) and
    //     bank-bag slots and for a bag's contents, not for the other two.
    //   - UNIT_LEVEL, SPELLS_CHANGED, SKILL_LINES_CHANGED, UPDATE_FACTION:
    //     each slot's name written by FUN_00608880 (0x00608A10, 0x00608E51,
    //     0x00608E83, 0x00609301).
    //   - PLAYER_REGEN_DISABLED / _ENABLED: CGGameUI::SetRegenEnabled
    //     (0x00524600) when the player's UNIT_FLAG_IN_COMBAT flips, and at world
    //     entry / exit while that flag is set; directly.
    //   - LEARNED_SPELL_IN_TAB(tab): CGSpellBook::AddKnownSpell
    //     (FUN_SPELLBOOK_ADD_KNOWN_SPELL) when it gives a notified spell a
    //     spellbook slot; directly.
    //   - UPDATE_FLOATING_CHAT_WINDOWS: right after the interface scale is
    //     applied to UIParent (CGGameUI::SetUIScale 0x00513240,
    //     CGGameUI::ScaleToScreenSize 0x0051FB80), its only fires; directly.
    EVENT_PARTY_MEMBERS_CHANGED = 0xB5,
    EVENT_PLAYER_LOGIN = 0xFD,
    // PLAYER_LOGOUT's only fire is CGGameUI::Shutdown, before it saves
    // anything: from the world teardown (FUN_CLIENT_DESTROY_GAME, through
    // CGGameUI::ShutdownGame 0x00529160) and from a /reload (CGGameUI's idle).
    EVENT_PLAYER_LOGOUT = 0xFE,

    // CGGameUI::UpdateComboPoints — `void __cdecl(const uint64 *target,
    // uint points)`, from SMSG_UPDATE_COMBO_POINTS only: stores the target in
    // VAR_COMBO_TARGET_GUID and the points, then fires UNIT_COMBO_POINTS for
    // the player. The server sends the target with every change, the
    // clearing one too, so the target changes only when the first point lands
    // on a new unit. CGGameUI's initialize zeroes it.
    FUN_GAMEUI_UPDATE_COMBO_POINTS = 0x00519780,
    VAR_COMBO_TARGET_GUID = 0x00BD08A8,
    EVENT_PLAYER_ENTERING_WORLD = 0xFF,
    EVENT_RAID_ROSTER_UPDATE = 0x1B3,
    EVENT_UNIT_MANA = 0x13,
    EVENT_UNIT_MAXMANA = 0x1B,
    UNIT_POWER_TYPE_COUNT = 7,
    EVENT_BAG_UPDATE = 0x13A,
    EVENT_PLAYER_EQUIPMENT_CHANGED = 0x27A,
    EVENT_PLAYERBANKSLOTS_CHANGED = 0x152,
    EVENT_UNIT_LEVEL = 0x30,
    EVENT_SPELLS_CHANGED = 0xF2,
    EVENT_SKILL_LINES_CHANGED = 0xF7,
    EVENT_UPDATE_FACTION = 0x16A,
    EVENT_PLAYER_REGEN_DISABLED = 0x98,
    EVENT_PLAYER_REGEN_ENABLED = 0x99,
    EVENT_LEARNED_SPELL_IN_TAB = 0x1C0,
    EVENT_UPDATE_FLOATING_CHAT_WINDOWS = 0x211,

    // CGSpellBook::AddKnownSpell — `void __cdecl(int spellID, BOOL notify,
    // int replaceSpellID)`: adds a spell to the player's spellbook; with
    // notify it fires LEARNED_SPELL_IN_TAB for a spell it gave a slot.
    FUN_SPELLBOOK_ADD_KNOWN_SPELL = 0x00542030,

    // CGGameUI::HandleDisplaySizeChanged — `int __cdecl(const CSizeEvent *)`:
    // the window-resize handler. With useUiScale it applies uiScale
    // (SetUIScale); else it fits the scale to the new size (ScaleToScreenSize)
    // and then fires DISPLAY_SIZE_CHANGED.
    FUN_GAMEUI_HANDLE_DISPLAY_SIZE_CHANGED = 0x005240E0,

    // CGUnit_C::OnFlagChanged — `void __thiscall(unit, uint oldFlags)`: the
    // UNIT_FIELD_FLAGS watcher (every unit, on a change). When
    // UNIT_FLAG_NOT_SELECTABLE sets, it drops the unit as the target
    // (CGGameUI::BreakTarget).
    FUN_UNIT_ON_FLAG_CHANGED = 0x0073C330,
    // Script_SendUniqueSignal — `void __cdecl(const uint64 *guid, int eventID)`:
    // queues (guid, eventID) once however often it is queued; the frame's
    // deferred dispatch (0x00614760) fires it through
    // FUN_SCRIPT_SEND_UNIT_SIGNAL, with the tokens the unit has then.
    FUN_SCRIPT_SEND_UNIQUE_UNIT_SIGNAL = 0x006143F0,

    // The unit's mount model: CGUnit_C::m_mountDisplayId, the mount display ID
    // it shows (0 unmounted). Three functions change it:
    //   - CGUnit_C::OnMountDisplayChanged, `void __thiscall(unit, int
    //     displayID)`: from the UNIT_FIELD_MOUNTDISPLAYID watcher and the
    //     mount-spell paths; returns at once for the same ID.
    //   - CGUnit_C::Dismount, `void __thiscall(unit)`: the player's own
    //     dismount (it sends CMSG_CANCEL_MOUNT_AURA), which sets it to 0.
    //   - Packet_SMSG_DISMOUNT, `BOOL __cdecl(void *, int msgID, uint time,
    //     CDataStore *)`: sets the named unit's to 0.
    OFF_UNIT_MOUNT_DISPLAY_ID = 0x9C0,
    FUN_UNIT_ON_MOUNT_DISPLAY_CHANGED = 0x00740450,
    FUN_UNIT_DISMOUNT = 0x007412E0,
    FUN_PACKET_SMSG_DISMOUNT = 0x00741A40,

    // The PvP timer. CGPlayer_C::SetPvpCooldownTimestamp — `void
    // __thiscall(player, uint oldPlayerFlags)`, from the PLAYER_FLAGS watcher
    // (CGPlayer_C::TogglePlayerFlag, every player) when a PvP bit changes:
    // with PLAYER_FLAG_PVP_DESIRED it clears the timer; else, unless
    // PLAYER_FLAG_PVP_TIMER was set before and still is, it restarts it
    // (now + 300000 ms). CGPlayer_C::PostInitActivePlayer — `void
    // __thiscall(player)`, when the player object is created (login): after
    // CGGameUI::EnterWorld, the same, inline, for the player.
    FUN_PLAYER_SET_PVP_COOLDOWN_TIMESTAMP = 0x006DE750,
    FUN_PLAYER_POST_INIT_ACTIVE_PLAYER = 0x006E7F50,

    // The interaction target (VAR_INTERACT_TARGET_GUID): the NPC, player or
    // object whose window is open. Every window's opener calls
    // CGGameUI::SetInteractTarget, `void __cdecl(const uint64 *guid)`, before
    // it fires its open event. That first ends the current target (through
    // ClearInteractTarget, even for the same GUID), then stores the new one.
    // CGGameUI::CloseInteraction, `void __cdecl()`, is the one place the
    // target is cleared: it zeroes it, then closes the window whose GUID it
    // was. Its callers are ClearInteractTarget (0x00518D50: a window's own
    // closer, the walk-away check, a dying NPC, SetInteractTarget) and the
    // leave-world handler (0x00528C30).
    FUN_GAMEUI_SET_INTERACT_TARGET = 0x0051FCE0,
    FUN_GAMEUI_CLOSE_INTERACTION = 0x00512E60,
    // CGBattlefieldInfo::m_battlemaster: 0 while a battleground list opened
    // without an NPC is shown.
    VAR_BATTLEMASTER_GUID = 0x00BEA568,
    // The window open events, all fired right after the opener's
    // SetInteractTarget (BATTLEFIELDS_SHOW also without one, for a list with
    // no battlemaster; PET_STABLE_SHOW again on each stable list).
    EVENT_ITEM_TEXT_BEGIN = 276,
    EVENT_GOSSIP_SHOW = 280,
    EVENT_QUEST_GREETING = 285,
    EVENT_QUEST_DETAIL = 286,
    EVENT_QUEST_PROGRESS = 287,
    EVENT_QUEST_COMPLETE = 288,
    // The quest frame's close (CGQuestInfo::QuestGiverFinished 0x0058CA70,
    // ClearState 0x0058B720) clears its NPC, ends the interaction target,
    // then fires QUEST_FINISHED.
    EVENT_QUEST_FINISHED = 289,
    EVENT_TAXIMAP_OPENED = 291,
    EVENT_TRAINER_SHOW = 294,
    EVENT_MERCHANT_SHOW = 302,
    EVENT_TRADE_SHOW = 305,
    EVENT_BANKFRAME_OPENED = 339,
    EVENT_OPEN_TABARD_FRAME = 364,
    EVENT_GUILD_REGISTRAR_SHOW = 367,
    EVENT_MAIL_SHOW = 402,
    EVENT_BATTLEFIELDS_SHOW = 411,
    EVENT_AUCTION_HOUSE_SHOW = 415,
    EVENT_PET_STABLE_SHOW = 431,
    EVENT_PETITION_VENDOR_SHOW = 481,
    EVENT_GUILDBANKFRAME_OPENED = 536,

    // Inspect. CGCharacterInfo::m_inspectTarget: the GUID NotifyInspect asked
    // for (CGCharacterInfo::SetInspectTarget); ClearInspectPlayer zeroes it.
    // Packet_SMSG_INSPECT_TALENT — `int __cdecl(void *, int msgID, uint time,
    // CDataStore *)`: the server's answer to NotifyInspect (talents, then the
    // equipped items). For the inspect target only, it stores the talents,
    // fires INSPECT_TALENT_READY (its only fire), then stores the items.
    VAR_INSPECT_TARGET_GUID = 0x00C24220,
    FUN_PACKET_SMSG_INSPECT_TALENT = 0x006CE0C0,
    EVENT_INSPECT_TALENT_READY = 556,

    // Item-data cache. The engine's `DBCache<ItemStats_C>::GetRecord`
    // — `__thiscall(this, itemID, *guid, callback, param, unique)`.
    // With `callback == nullptr`, returns the cached record or NULL
    // (hash-table lookup only). With a non-null callback and no entry
    // yet, creates the entry and sends `CMSG_ITEM_QUERY_SINGLE`; on an
    // existing unloaded entry it only adds the callback (`unique` skips
    // a callback+param pair already attached), so an entry whose query
    // was lost is never asked for again. The response handler
    // (FUN_0067CBD0) runs every attached callback — `success = 1` with
    // the record filled, or `0` for the server's "no such item" reply,
    // after which the entry is deleted.
    //
    // The cache throttles itself: built with 512 queries per minute, it
    // sends at most 256 per 30 s window and holds the rest in its own
    // queue for the idle pump to send.
    FUN_DBCACHE_ITEMSTATS_GET_RECORD = 0x0067CA30,
    VAR_ITEMDB_CACHE = 0x00C5D828,
    OPCODE_CMSG_ITEM_QUERY_SINGLE = 0x56, // payload: uint32 itemID

    // Outgoing packets. `CDataStore` is the engine's 0x18-byte packet
    // buffer (vtable, data, base, alloc, size, read). Build one with the
    // constructor, `Put` each uint32, `Finalize`, hand it to
    // `ClientServices::Send2`, then destroy it.
    FUN_CDATASTORE_CTOR = 0x00401050,     // __thiscall(this)
    FUN_CDATASTORE_PUT_U32 = 0x0047B0A0,  // __thiscall(this, uint32) -> this
    FUN_CDATASTORE_PUT_U8 = 0x0047AFE0,   // __thiscall(this, uint8) -> this
    FUN_CDATASTORE_PUT_U64 = 0x0047B100,  // __thiscall(this, uint64) -> this
    FUN_CDATASTORE_FINALIZE = 0x00401130, // __thiscall(this)
    FUN_CDATASTORE_DTOR = 0x00403880,     // __thiscall(this)
    CDATASTORE_SIZE = 0x18,
    // `__cdecl(CDataStore *)`: sends on the current world connection.
    FUN_CLIENT_SERVICES_SEND2 = 0x006B0B50,

    // `Script_GetItemInfo` — Lua `GetItemInfo(itemID|"name"|"itemlink")`.
    // Hooked for transparent cache warmup: pre-resolve arg to itemID,
    // call DBCache::GetRecord with the implicit callback, then run
    // the original. The original still returns nil for cache misses
    // (vanilla behavior) but the query is now in flight, so subsequent
    // calls return valid data and GET_ITEM_INFO_RECEIVED fires when
    // the response arrives.
    FUN_SCRIPT_GET_ITEM_INFO = 0x00516C60,

    // Engine's item-arg string -> itemID resolver — the path GetItemInfo(name),
    // GetItemFamily, etc. take for a string arg. `__cdecl(const char *s) -> u32`:
    // if `s` contains "item:" it parses the link's itemID; otherwise it looks
    // `s` up as an item NAME in the item cache's name index (DAT_00CA1168) and
    // returns that record's itemID, or 0 when the name isn't cached. Does NOT
    // handle a bare numeric string or an item GUID (callers cover those).
    FUN_ITEM_STRING_TO_ID = 0x00709DE0,

    // Item-stats cache record field offsets. Verified inside
    // `Script_GetItemInfo` (FUN_00516C60): the record pointer
    // `puVar4` is the result of `FUN_0067CA30` (DBCache::GetRecord),
    // and the function reads:
    //   puVar4[1]   = +0x04   class
    //   puVar4[2]   = +0x08   subclass
    //   puVar4[4]   = +0x10   ItemDisplayInfo ID (icon)
    //   puVar4[5]   = +0x14   quality
    //   puVar4[9]   = +0x24   vendor sell price
    //   puVar4[10]  = +0x28   inventoryType (InvType enum, index
    //                         into VAR_INVTYPE_STRING_TABLE)
    //   puVar4[13]  = +0x34   itemLevel
    //   puVar4[14]  = +0x38   minLevel
    //   puVar4[23]  = +0x5C   stackCount
    //   puVar4[125] = +0x1F4  base name (single `const char *`,
    //                         verified at FUN_00706D70's
    //                         `puVar2[0x7d]` read).
    OFF_ITEMSTATS_CLASS = 0x04,
    OFF_ITEMSTATS_SUBCLASS = 0x08,
    OFF_ITEMSTATS_DISPLAY_INFO_ID = 0x10,
    OFF_ITEMSTATS_QUALITY = 0x14,
    // `ItemProto.Flags` — the static per-item-type flag word (NOT
    // per-instance). Verified in the tooltip builder at FUN_006277F0
    // around 0x00627EAB: `TEST [stats_record + 0x18], 0x8000000`
    // gates the "Binds to Account" tooltip line. The full word
    // mirrors TrinityCore's `ITEM_FLAG_*` enum — we only need the
    // ACCOUNT_BOUND bit so far.
    OFF_ITEMSTATS_FLAGS = 0x18,
    ITEM_PROTO_FLAG_ACCOUNT_BOUND = 0x08000000,
    // `GetItemOnUseSpell(itemID) -> spellID` — engine helper that
    // walks the item-stats cache record's 5 spell slots and returns
    // the first `spellID` whose trigger is `0` (on-use). Same
    // primary path the engine's stock `Script_GetItemSpell` takes
    // for items not currently held as instances. We use it to
    // implement `C_Item.GetItemSpell` (which returns the modern
    // `(name, spellID)` shape rather than 3.3.5's
    // `(name, rank)`) and to detect hearthstone-equivalents by
    // matching the returned spellID against `HEARTHSTONE_SPELL_ID`.
    //
    // Verified at FUN_00706B90: pulls the stats record from
    // `VAR_ITEMDB_CACHE`, scans `record[0x40..0x44]` (spellIDs)
    // against `record[0x45..0x49]` (trigger types), returns the
    // first non-zero spellID whose trigger is 0. Returns 0 for
    // uncached items, non-existent items, or items with no
    // on-use spell.
    FUN_ITEM_GET_ONUSE_SPELL = 0x00706B90,

    OFF_ITEMSTATS_INVENTORY_TYPE = 0x28,
    OFF_ITEMSTATS_ITEM_LEVEL = 0x34,
    OFF_ITEMSTATS_STACK_COUNT = 0x5C,
    OFF_ITEMSTATS_NAME = 0x1F4,
    // Vendor sell price (copper) and required level — the remaining fields the
    // full C_Item.GetItemInfo tuple needs. Both verified positionally in
    // Script_GetItemInfo (FUN_00516C60): sellPrice = puVar4[9] (+0x24),
    // requiredLevel = puVar4[0xE] (+0x38).
    OFF_ITEMSTATS_SELL_PRICE = 0x24,
    OFF_ITEMSTATS_REQUIRED_LEVEL = 0x38,
    // Bind type, flavor description, and item-set ID. Verified in the tooltip
    // builder (FUN_006277F0) and cross-checked in the item-text search
    // (FUN_005DC110):
    //   +0x178  bonding (0 = none, 1 = BoP, 2 = BoE, 3 = BoU, 4 = Quest) — the
    //           switch feeding the ITEM_BIND_ON_* tooltip strings.
    //   +0x17C  description (char*, immediately after bonding — matches the
    //           SMSG_ITEM_QUERY wire order; `local_14[0x5f]` in FUN_005DC110).
    //   +0x1A8  itemSet ID — the tooltip builder (0x0062B984) reads it and
    //           looks it up in ItemSet.dbc for the ITEM_SET_NAME section; 0 for
    //           items in no set. (+0x1DC is the gem-properties ID.)
    OFF_ITEMSTATS_BONDING = 0x178,
    OFF_ITEMSTATS_DESCRIPTION = 0x17C,
    OFF_ITEMSTATS_ITEM_SET = 0x1A8,
    // Item use/equip requirement fields — a contiguous wire-order block in the
    // record running invType(0x28) → allowableClass → allowableRace →
    // itemLevel(0x34) → requiredLevel(0x38) → requiredSkill → requiredSkillRank →
    // requiredSpell → requiredHonorRank → requiredCityRank → requiredReputation-
    // Faction → requiredReputationRank → maxCount → stackable(0x5C). The four
    // known anchors (invType/itemLevel/requiredLevel/stackable) bracket the block
    // exactly, pinning the rest. Consumed by C_PlayerInfo.CanUseItem.
    OFF_ITEMSTATS_ALLOWABLE_CLASS = 0x2C,
    OFF_ITEMSTATS_ALLOWABLE_RACE = 0x30,
    OFF_ITEMSTATS_REQUIRED_SKILL = 0x3C,
    OFF_ITEMSTATS_REQUIRED_SKILL_RANK = 0x40,
    OFF_ITEMSTATS_REQUIRED_SPELL = 0x44,
    OFF_ITEMSTATS_REQUIRED_FACTION = 0x50,
    OFF_ITEMSTATS_REQUIRED_FACTION_RANK = 0x54,

    // Weapon/armor proficiency bitmask table for CanUseItem, indexed by item
    // class; each entry is the allowed-subclass bitmask (0 = the class has no
    // proficiency concept, e.g. consumables → unrestricted). Written by the
    // SMSG_SET_PROFICIENCY handler (FUN_006cdeb0: `table[class] = mask`, logging
    // "Proficiency in item class %d set to %08x"). This is the plate-on-a-Mage
    // gate: `mask & (1 << subClass)`.
    VAR_PROFICIENCY_TABLE = 0x00C9D4F0,

    // Skill helpers for the CanUseItem RequiredSkill gate, both
    // `__thiscall(player, arg)` — lifted from Script_GetSkillLineInfo
    // (FUN_005cde20):
    //   FUN_SKILL_LINE_TO_SLOT(player, skillLineID) -> skill slot, -1 if the
    //     player doesn't have the line (walks player info +0x1008, skill records
    //     at +0x7A0, stride 0xC, skillLineID at +0).
    //   FUN_SKILL_RANK_BY_SLOT(player, slot)        -> current skill rank.
    FUN_SKILL_LINE_TO_SLOT = 0x006DC1C0,
    FUN_SKILL_RANK_BY_SLOT = 0x0051A250,

    // UNIT_FIELD_LEVEL within the unit descriptor (player/unit level). Verified
    // in the item link formatter (FUN_0061e290 reads `*(desc + 0xC0)` for the
    // link's level field) and Script_GetSkillLineInfo's descriptor reads.
    OFF_UNIT_FIELD_LEVEL = 0xC0,

    // Client-side Item.dbc store (distinct from the server-populated item-stats
    // cache above). A WowClientDB<CItemRec> static object loaded from
    // `DBFilesClient\Item.dbc` by FUN_00644190; every item shipped with the 3.3.5
    // client is resident here with NO server query, so it's the truly-instant
    // source for GetItemInfoInstant. Store fields (verified in the row-index
    // builder FUN_0065C760): maxID @+0x0C, minID @+0x10, and the id->record index
    // array @+0x20 (indexed by `id - minID`, entries null for gaps). GetRow(id) =
    // `id in [minID, maxID] ? index[id - minID] : null` — the inline WowClientDB
    // pattern. Server-custom items beyond the client's Item.dbc are absent here
    // (fall back to the item-stats cache for those).
    VAR_ITEMDBC_STORE = 0x00AD3D4C,
    OFF_ITEMDBC_STORE_MAX_ID = 0x0C,
    OFF_ITEMDBC_STORE_MIN_ID = 0x10,
    OFF_ITEMDBC_STORE_INDEX = 0x20,
    // Item.dbc record columns (8 uint32, 0x20-byte row): ID @+0x00, ClassID
    // @+0x04, SubclassID @+0x08, DisplayInfoID @+0x14, InventoryType @+0x18.
    OFF_ITEMDBC_CLASS = 0x04,
    OFF_ITEMDBC_SUBCLASS = 0x08,
    OFF_ITEMDBC_DISPLAY_INFO_ID = 0x14,
    OFF_ITEMDBC_INVENTORY_TYPE = 0x18,

    // `CGItem::IsSoulbound` — `__thiscall(CGItem) -> bool`. Returns
    // true iff the per-instance soulbound flag is set OR any
    // attached enchantment carries the "bind-on-apply" flag.
    // Verified at the tooltip-builder's bind-label gate
    // (FUN_006277F0, 0x00627E80): the engine calls this then
    // skips the bind label entirely on a false return.
    //
    // Important: this returns false for heirlooms — they're not
    // *soulbound*, they're *account-bound*. Modern `IsBound`
    // returns true for both, so we OR this with a separate
    // `ITEM_FLAG_ACCOUNT_BOUND` proto-flag probe.
    FUN_ITEM_IS_SOULBOUND = 0x00708520,

    // ItemClass.dbc — sparse `[min, max]`-bounded array. The engine
    // stores records via a min-offset translation:
    //   if (id < min || id > max) bail
    //   else record = records[id - min]
    //   name string at record + 0x0C
    // Verified inside `Script_GetItemInfo` at the
    // `pbVar5 = *(byte **)(iVar1 + 0xc)` slot. The name slot is a
    // single `const char *` (engine pre-resolves the locale at DBC
    // load time on this build).
    VAR_ITEMCLASS_MAX = 0x00AD3DA0,
    VAR_ITEMCLASS_MIN = 0x00AD3DA4,
    VAR_ITEMCLASS_RECORDS_BASE = 0x00AD3DB4,
    OFF_ITEMCLASS_NAME = 0x0C,

    // ItemSubClass.dbc — flat records array, scanned linearly because
    // the table is keyed on `(classID, subClassID)` (no direct index).
    // From `Script_GetItemInfo`'s second loop body:
    //   stride = 0x34 (13 dwords; loop increments `+= 0xd`)
    //   record[+0x00] = classID
    //   record[+0x04] = subClassID
    //   record[+0x10] = flags; 0x200 marks the subclasses the auction house
    //                   splits by inventory type (Armor's Miscellaneous,
    //                   Cloth, Leather, Mail and Plate in ItemSubClass.dbc)
    //   record[+0x28] = displayName (fallback when verbose is empty)
    //   record[+0x2C] = verboseName (preferred if non-empty)
    // Both name fields are single `const char *` like ItemClass —
    // engine pre-resolves locale.
    VAR_ITEMSUBCLASS_COUNT = 0x00AD3F4C,
    VAR_ITEMSUBCLASS_RECORDS = 0x00AD3F60,
    OFF_ITEMSUBCLASS_STRIDE = 0x34,
    OFF_ITEMSUBCLASS_CLASS_ID = 0x00,
    OFF_ITEMSUBCLASS_SUBCLASS_ID = 0x04,
    OFF_ITEMSUBCLASS_FLAGS = 0x10,
    ITEMSUBCLASS_FLAG_USES_INVENTORY_TYPE = 0x200,
    OFF_ITEMSUBCLASS_NAME = 0x28,
    OFF_ITEMSUBCLASS_VERBOSE_NAME = 0x2C,

    // Inventory-type string table — array of `const char *` indexed
    // directly by the `OFF_ITEMSTATS_INVENTORY_TYPE` enum value.
    // Entries are strings like "INVTYPE_HEAD", "INVTYPE_WEAPONMAINHAND",
    // "INVTYPE_2HWEAPON". Verified at `Script_GetItemInfo`'s
    // `(&PTR_DAT_00ac7fd8)[puVar4[10]]` — bare table indexing, no
    // bounds check by the engine. Max valid index is 28 (INVTYPE_RANGEDRIGHT);
    // we guard against junk values defensively.
    VAR_INVTYPE_STRING_TABLE = 0x00AC7FD8,
    INVTYPE_TABLE_MAX_INDEX = 28,

    // `FUN_0070A910(displayInfoID) -> const char *` — engine helper
    // that resolves an `ItemDisplayInfo.dbc` row to its icon basename
    // (e.g. "INV_Sword_04"). Returns "INV_Misc_QuestionMark" as the
    // fallback for missing rows / empty icon slots. The caller is
    // responsible for prepending the standard "Interface\\Icons\\"
    // path prefix (the engine's `Script_GetItemInfo` does this via
    // a snprintf at the call site).
    FUN_ICON_BASENAME_BY_DISPLAY_ID = 0x0070A910,

    // `FUN_00706D70(char *out, int outSize, uint itemID, int suffixID)` — the
    // engine's item-name builder. Writes the item's display name into `out`:
    // the plain name for suffixID 0, or the random-suffix/property name
    // ("… of the Bear") for a non-zero suffixID (positive → ItemRandomProperties,
    // negative → ItemRandomSuffix), formatted through ITEM_SUFFIX_TEMPLATE.
    // Clean __cdecl with all args explicit — unlike the link formatter, safe to
    // call directly. Same helper the native GetItemInfo uses for its name.
    FUN_ITEM_BUILD_NAME_FROM_ID = 0x00706D70,

    // `Game::ResolveUnitToken("player"|"target"|"partyN"|...)` →
    // CGUnit_C *. Plain `__cdecl(const char *token)` — verified at
    // `Script_GetInventoryItemID` (FUN_005EA3E0) which pushes the
    // token on the stack: `PUSH EDX; CALL 0x0060c1f0`. Returns the
    // canonical unit pointer the inventory routines expect
    // (different from the global at 0x00B41414, which is something
    // else despite holding the local-player GUID).
    FUN_RESOLVE_UNIT_TOKEN = 0x0060C1F0,

    // CGObject world-position virtual, shared by every unit (and the
    // player). `float * __thiscall GetPosition(float out[3])` — writes the
    // world position into `out` and returns a float* to it (or to an internal
    // cached field; the caller copies from the returned pointer). vtable slot
    // at byte offset 0x2C. Derived from Script_CheckInteractDistance
    // (FUN_0051B240): it resolves player + unit, calls
    // `obj->vtable[0x2C](&buf)` on each, and sums the three squared component
    // deltas. (The 1.12 sibling uses slot 0x14; the WotLK vtable is wider.)
    OFF_CGOBJECT_VTBL_GET_POSITION = 0x2C,
    // The next CGObject_C virtuals (CGUnit_C vtable 0x00A326C8): GetRawPosition
    // `float * __thiscall(float out[3])` at 0x30 (CGUnit_C 0x006E6F10, the
    // movement's own position: in the transport's space while the unit rides
    // one) and GetTransportGUID `uint64 __thiscall()` at 0x40 (CGUnit_C
    // 0x006E6F70; 0 when on no transport).
    OFF_CGOBJECT_VTBL_GET_RAW_POSITION = 0x30,
    OFF_CGOBJECT_VTBL_GET_TRANSPORT_GUID = 0x40,

    // Currently-loaded Map.dbc id (continent / instance) — what modern
    // `UnitPosition` reports as its `mapID`/`instanceID` return. Every unit the
    // client can see shares the player's instance, so this one global serves any
    // resolvable unit. Derived from `Script_GetInstanceInfo` (FUN_0051A8C0):
    // `DAT_00bd088c` is the id it bounds-checks and indexes Map.dbc with
    // (`*(Map.dbc.indexTable + (DAT_00bd088c - min)*4)`).
    VAR_CURRENT_MAP_ID = 0x00BD088C,

    // Map.dbc client store — same `[min, max]`-bounded index-table shape as
    // ChrClasses (g_mapDB at 0x00AD4160). Verified in CGRaidInfo::IsPVPRaid
    // (0x00572F50): `VAR_CURRENT_MAP_ID in [min, max]`, record = `*(index +
    // (id - min)*4)`, and InstanceType is `*(rec+0x08)` (3 battleground,
    // 4 arena).
    VAR_MAP_DBC_MAX_INDEX = 0x00AD416C,
    VAR_MAP_DBC_MIN_INDEX = 0x00AD4170,
    VAR_MAP_DBC_INDEX_TABLE = 0x00AD4180,
    OFF_MAP_INSTANCE_TYPE = 0x08,
    MAP_INSTANCE_TYPE_BATTLEGROUND = 3,
    MAP_INSTANCE_TYPE_ARENA = 4,

    // --- Console variables (src/cvar/) ---
    //
    // CVar object layout (TSHashObject<CVar, HASHKEY_STRI> base, key string
    // at +0x10 via the hash key): flags at +0x1C, and each RCString keeps its
    // `const char *m_str` 8 bytes in, so the live value string is at +0x28,
    // the default at +0x40 and the latched (applies-after-restart) value at
    // +0x58. The engine's own readers (Script_GetCVar, IterateForArchive)
    // read exactly these. The name (the hash key's string) is at +0x14, the
    // pointer IterateForArchive hands its callback. Every value string
    // (RCString::Copy, 0x0047CF80) is interned in an append-only pool with a
    // case-sensitive compare, so a value pointer is never freed and changes
    // exactly when the text does.
    OFF_CVAR_NAME = 0x14,
    OFF_CVAR_FLAGS = 0x1C,
    OFF_CVAR_VALUE_STR = 0x28,
    OFF_CVAR_DEFAULT_STR = 0x40,
    // Flags, as Script_SetCVar / Script_GetCVarInfo test them.
    CVAR_FLAG_LATCHED = 0x2,     // Set stores into the latched value only
    CVAR_FLAG_READ_ONLY = 0x4,
    CVAR_FLAG_PROTECTED = 0x8,   // SetCVar needs protected actions allowed
    CVAR_FLAG_ACCOUNT = 0x10,    // saved with the account's server-stored config
    CVAR_FLAG_CHARACTER = 0x20,  // saved with the character's
    CVAR_FLAG_HIDDEN = 0x40,     // every Lua getter treats it as missing
    CVAR_FLAG_NOT_SAVED = 0x80,  // Lua-registered: CVar::IterateForArchive never writes it
    CVAR_FLAG_LOCKED_FROM_USER = 0x100, // CONSOLE_READ_ONLY: SetCVar refuses it too
    // `CVar *__cdecl CVar::LookupRegistered(const char *name)` — the lookup
    // every Lua cvar function makes; null for a name Lua can't see.
    FUN_CVAR_LOOKUP_REGISTERED = 0x00767460,
    // `bool __thiscall CVar::Set(const char *value, bool setValue, bool
    // setReset, bool setDefault, bool setNeedsSave)`: runs the change
    // callback, then stores; setNeedsSave marks the config for writing.
    FUN_CVAR_SET = 0x007668C0,
    // s_registeredCVars.m_fulllist, every cvar record: the link offset (int)
    // and the first node; a node's next is at
    // node + linkOffset + 4, and Storm::IsNode ends the walk. As
    // IterateForArchive walks it.
    VAR_CVAR_LIST_LINK_OFFSET = 0x00CA1A00,
    VAR_CVAR_LIST_HEAD = 0x00CA1A08,
    // `int __cdecl CVar::IterateForArchive(uint32 category, uint32
    // excludeFlags, callback, void *arg)` — the one walk behind every cvar
    // write-out (Config.wtf and the account/character configs); it reads
    // latched, else value, else default, and skips a value equal to the
    // default.
    FUN_CVAR_ITERATE_FOR_ARCHIVE = 0x00767030,
    // CVarArrayWrapper — the engine's bit array stored in a cvar string
    // (version byte 2, then 6 bits per character offset from '@'); used by
    // lfdSelectedDungeons / lfdCollapsedHeaders. The wrapper is {CVar *,
    // uint8 defaultValue}; its inlined constructor runs UpdateFromVersion
    // when the first byte isn't 2.
    FUN_CVAR_ARRAY_GET = 0x00766860,     // bool __thiscall(wrapper, uint32 index)
    FUN_CVAR_ARRAY_SET = 0x00766CA0,     // bool __thiscall(wrapper, uint32 index, bool)
    FUN_CVAR_ARRAY_UPGRADE = 0x00766B20, // void __thiscall(wrapper, int version)
    CVAR_ARRAY_VERSION = 2,
    // `int __cdecl StringToBOOL(const char *)` — the coercion GetCVarBool uses.
    FUN_STRING_TO_BOOL = 0x008154E0,
    // `bool CVar::m_initialized`, set once the cvar system has started.
    VAR_CVAR_INITIALIZED = 0x00CA19F9,
    // `CSimpleTop *CSimpleTop::s_instance`; `int m_allowProtectedActions` at
    // +0x124C is what Script_SetCVar checks for a protected cvar.
    VAR_SIMPLE_TOP = 0x00B499A8,
    // CSimpleTop::m_mousePosition, NDC (float x, y). The in-game
    // GetCursorPosition (0x00510A10) pushes it through NDCToDDC (x * the DDC
    // width scale, y * the height scale) and DDCToNDCWidth (/ the width
    // scale) times aspect compensation * 1024 (VAR_DDC_WIDTH_SCALE,
    // VAR_DDC_HEIGHT_SCALE, VAR_ASPECT_COMPENSATION).
    OFF_SIMPLE_TOP_MOUSE_POSITION = 0x1224,
    VAR_DDC_HEIGHT_SCALE = 0x00AC0CB8,
    OFF_SIMPLE_TOP_ALLOW_PROTECTED = 0x124C,
    // The engine's in-game RegisterCVar, registered again as C_CVar.RegisterCVar.
    FUN_SCRIPT_REGISTER_CVAR = 0x0050FF30,

    // --- Group membership (src/group/Info.cpp) ---
    //
    // The client holds two groups. The CURRENT group is what GetNumPartyMembers
    // / GetNumRaidMembers report: inside a battleground or arena that's the
    // battleground's group. The REAL group (GetRealNumPartyMembers /
    // GetRealNumRaidMembers) is your own group: SMSG_GROUP_LIST updates it only
    // for a non-battleground group, and SMSG_REAL_GROUP_UPDATE keeps it current
    // while you're in a battleground.
    VAR_PARTY_MEMBER_GUIDS = 0x00BD1948,    // CGPartyInfo::m_members, 4 GUIDs
    PARTY_MEMBER_SLOTS = 4,
    VAR_PARTY_REAL_NUM_MEMBERS = 0x00BD1998, // CGPartyInfo::m_realNumMembers
    VAR_RAID_NUM_MEMBERS = 0x00BEB608,       // CGRaidInfo::m_numMembers
    VAR_RAID_REAL_NUM_MEMBERS = 0x00BEB60C,  // CGRaidInfo::m_realNumMembers

    // --- Reputation / factions ---------------------------------------------
    // Derived from Script_GetFactionInfo (FUN_005D1150 → worker FUN_005D0DA0),
    // Script_SetWatchedFactionIndex (FUN_005D1420), and Script_GetWatchedFactionInfo
    // (FUN_005D1240). 3.3.5 exposes clean __cdecl(factionID) helpers for the
    // per-faction reads, so the module calls those rather than re-deriving the
    // rep-slot flag logic.
    //
    // Displayed-list resolver (index → factionID), inline in the engine:
    //   entry = (*(void***)VAR_FACTION_DISPLAY_LIST)[idx0];
    //   factionID = *(int*)(entry + OFF_FACTION_DISPLAY_ENTRY_ID);
    // idx0 is the 0-based display index, valid when 0 <= idx0 <= *VAR_FACTION_VISIBLE_MAX_INDEX.
    VAR_FACTION_DISPLAY_LIST = 0x00C23488,      // ptr to array of display-entry ptrs
    VAR_FACTION_DISPLAY_COUNT = 0x00C23478,     // live count of display entries
    VAR_FACTION_VISIBLE_MAX_INDEX = 0x00C23474, // max valid 0-based display index
    OFF_FACTION_DISPLAY_ENTRY_ID = 0x04,        // factionID field within a display entry

    // Faction.dbc client store: record = (*(void***)INDEX_TABLE)[factionID - *MIN_INDEX],
    // valid when *MIN_INDEX <= factionID <= *MAX_INDEX. Names/descriptions are
    // single (already-localized) char* pointers, not locale arrays.
    VAR_FACTION_DBC_MIN_INDEX = 0x00AD3870,
    VAR_FACTION_DBC_MAX_INDEX = 0x00AD386C,
    VAR_FACTION_DBC_INDEX_TABLE = 0x00AD3880,   // ptr to array of record ptrs
    OFF_FACTION_REP_LIST_INDEX = 0x04,          // record: rep-slot index (int)
    OFF_FACTION_NAME = 0x5C,                    // record: name (char*)
    OFF_FACTION_DESCRIPTION = 0x60,             // record: description (char*)

    // Displayed-list category headers. HEADER_LIST is the array itself (not a
    // ptr) of `FactionHeader *`, each holding its factionID at +0x00 (0 for
    // the "Other" row, -1 for "Inactive"); COLLAPSED_BITMASK bit i SET =
    // header i expanded, CLEAR = collapsed. Verified in GetFactionInfoHelper
    // (FUN_005D0DA0).
    VAR_FACTION_HEADER_LIST = 0x00C23370,       // FactionHeader *[64]
    OFF_FACTION_HEADER_ID = 0x00,
    VAR_FACTION_HEADER_COUNT = 0x00C23470,
    VAR_FACTION_COLLAPSED_BITMASK = 0x00AD0AE4,
    // `const char *__cdecl FrameScript_GetText(const char *name, int count,
    // int gender)` — a localized global string ("FACTION_OTHER", ...);
    // GetFactionInfoHelper passes (name, -1, 0).
    FUN_FRAMESCRIPT_GET_TEXT = 0x00819D40,
    MAX_FACTION_HEADERS = 64,

    // Player reputation slots, indexed by the record's rep-list index (0..127).
    VAR_PLAYER_REP_SLOTS = 0x00C22B70,
    REP_SLOT_STRIDE = 0x10,
    OFF_REP_SLOT_FACTION_ID = 0x00,
    OFF_REP_SLOT_FLAGS = 0x04,
    OFF_REP_SLOT_BASE_STANDING = 0x08,
    OFF_REP_SLOT_DELTA_STANDING = 0x0C,
    MAX_REP_SLOTS = 128,

    // Reaction thresholds indexed by band 0..7 (returned by GET_REACTION_BAND).
    VAR_REACTION_MIN_TABLE = 0x00A2D2FC,
    VAR_REACTION_MAX_TABLE = 0x00A2D300,

    // CGPlayer reputation info sub-struct. `*(void**)(player + OFF_CGPLAYER_INFO)`
    // is the info struct; the watched rep-list index lives at +WATCHED_REP_LIST_ID.
    OFF_CGPLAYER_INFO = 0x1008,
    // Glyphs (src/glyph/Info.cpp), as Script_GetGlyphSocketInfo (0x005B7260),
    // GlyphMatchesSocket (0x005B7410) and GetGlyphLink (0x005B7740) read them:
    //   - the player info's six socket GlyphSlot IDs (PLAYER_FIELD_GLYPH_SLOTS_1)
    //     at +OFF_PLAYER_INFO_GLYPH_SLOTS;
    //   - TalentInfoGetScriptGroupIndex `int __cdecl(L, int arg)` (the
    //     talentGroup argument, the active group when none), then
    //     TalentInfoGetTalentGroup `CGTalentGroup_C *__cdecl(int group, 0, 0)`,
    //     whose GetGlyph `int __thiscall(group, int socket)` is the socket's
    //     GlyphProperties ID;
    //   - GlyphProperties.dbc {id, spellID, type (GlyphSlot type: 0 major, 1
    //     minor), spellIconID} and GlyphSlot.dbc {id, type, tooltip order}, in
    //     DBC::Record stores;
    //   - CGTooltip::GetGlyphLink `const char *__cdecl(int slotID, int
    //     glyphID)`: "<glyph link color>|Hglyph:slot:glyph|h[<the glyph
    //     spell's name>]|h|r", "" when either row is missing.
    // A spell applies glyph N with an effect SPELL_EFFECT_APPLY_GLYPH whose misc
    // value (Spell.dbc record +OFF_SPELL_EFFECT_MISC_VALUE, per effect) is N.
    FUN_SCRIPT_GET_GLYPH_SOCKET_INFO = 0x005B7260,
    OFF_PLAYER_INFO_GLYPH_SLOTS = 0x1230,
    NUM_GLYPH_SOCKETS = 6,
    FUN_TALENT_SCRIPT_GROUP_INDEX = 0x005C57D0,
    FUN_TALENT_GET_GROUP = 0x005C6080,
    FUN_TALENT_GROUP_GET_GLYPH = 0x005C5770,
    VAR_GLYPHPROPERTIES_DBC_MIN_INDEX = 0x00AD39D8,
    VAR_GLYPHPROPERTIES_DBC_MAX_INDEX = 0x00AD39D4,
    VAR_GLYPHPROPERTIES_DBC_INDEX_TABLE = 0x00AD39E8,
    OFF_GLYPHPROPERTIES_SPELL = 0x4,
    OFF_GLYPHPROPERTIES_TYPE = 0x8,
    VAR_GLYPHSLOT_DBC_MIN_INDEX = 0x00AD39FC,
    VAR_GLYPHSLOT_DBC_MAX_INDEX = 0x00AD39F8,
    VAR_GLYPHSLOT_DBC_INDEX_TABLE = 0x00AD3A0C,
    OFF_GLYPHSLOT_TYPE = 0x4,
    FUN_TOOLTIP_GET_GLYPH_LINK = 0x0061E650,
    SPELL_EFFECT_APPLY_GLYPH = 74,
    OFF_SPELL_EFFECT_MISC_VALUE = 0x1B8,
    OFF_CGPLAYER_INFO_WATCHED_REP_LIST_ID = 0x10E8,

    // Engine helpers — all __cdecl(int factionID) except HEADER_HAS_REP, which
    // takes the Faction.dbc record pointer. Bool results are in the low byte.
    FUN_REPUTATION_GET_REACTION_BAND = 0x005D0600, // -> band 0..7
    FUN_REPUTATION_GET_STANDING = 0x005D05B0,       // -> total standing (base + delta)
    FUN_REPUTATION_GET_AT_WAR = 0x005D04B0,         // -> bool (rep-slot flag bit 1)
    FUN_REPUTATION_GET_PEACE_FORCED = 0x005D0500,   // -> bool (rep-slot flag bit 4)
    FUN_REPUTATION_IS_WATCHED = 0x005D0C70,         // -> bool
    FUN_REPUTATION_IS_CHILD = 0x005D06E0,           // -> bool
    FUN_REPUTATION_HEADER_HAS_REP = 0x005D0CE0,     // (record ptr) -> bool
    FUN_PLAYER_SET_WATCHED_FACTION = 0x005D0BA0,    // set watched by id; 0 clears

    // Per-rep-change notify — the "+X reputation" dispatcher, called from the
    // SMSG_SET_FACTION_STANDING handler (FUN_005D20A0) only when a faction's
    // standing actually changed and is visible; NOT from the bulk login rebuild.
    // The hook chokepoint for FACTION_STANDING_CHANGED.
    // void __cdecl(int factionID, int delta, int isGeneric, float rate)
    FUN_REPUTATION_FIRE_NOTIFY = 0x0050B8C0,

    // `ObjectMgr::HexString2Guid(const char *s) -> uint64_t` —
    // parses `"0xHHHHHHHHLLLLLLLL"` (or bare 16-hex-char form) to a
    // 64-bit GUID. Returns via EDX:EAX (standard cdecl 64-bit
    // return). Returns 0 for empty / malformed input — the loop
    // breaks on the first non-hex char.
    //
    // Decompile verified: skips the optional `0x` prefix, loops up
    // to 16 hex chars accumulating into a 64-bit value, returns
    // CONCAT44(high, low).
    FUN_HEXSTRING_TO_GUID = 0x0074D120,

    // `ObjectMgr::Get(uint32_t guid_lo, uint32_t guid_hi, int flags) -> Object *` —
    // looks up an object by GUID in the local ObjectMgr (read from
    // the thread-local storage slot, so always usable from the
    // main thread). The `flags` arg is a TYPEMASK bitfield; the
    // returned object is returned only if `obj.entry.type & flags`
    // is non-zero, else nullptr.
    //
    // Used internally by the engine for unit-token resolution
    // (`Script_UnitClass` passes flags = 8 = TYPEMASK_UNIT). The
    // TYPEMASK encoding is the standard `1 << TYPEID` from
    // 3.3.5-era trinitycore — see comment on `OBJ_FLAGS_ITEM`.
    FUN_OBJECT_RESOLVE_BY_GUID = 0x004D4DB0,

    // TYPEMASK bits for `FUN_OBJECT_RESOLVE_BY_GUID`'s flags arg.
    // Standard 3.3.5 encoding (`1 << TYPEID`):
    //   TYPEMASK_OBJECT        = 0x01
    //   TYPEMASK_ITEM          = 0x02
    //   TYPEMASK_CONTAINER     = 0x04
    //   TYPEMASK_UNIT          = 0x08
    //   TYPEMASK_PLAYER        = 0x10
    //   TYPEMASK_GAMEOBJECT    = 0x20
    //   ...
    // `OBJ_FLAGS_ITEM` is `TYPEMASK_ITEM | TYPEMASK_CONTAINER` so
    // both ordinary items and bags resolve through the same path —
    // bags are TYPEID_CONTAINER but every `C_Item.*` accessor that
    // takes an `itemLocation` should still work on them.
    OBJ_FLAGS_ITEM = 0x02 | 0x04,
    // TYPEMASK_CONTAINER — a bag only, as 3.3.5's bag scripts resolve one.
    OBJ_FLAGS_CONTAINER = 0x04,
    // TYPEMASK_UNIT — resolves a GUID to its in-world CGUnit (player or creature)
    // only, or null. Used by UnitNameFromGUID.
    OBJ_FLAGS_UNIT = 0x08,
    // TYPEMASK_GAMEOBJECT — resolves a GUID to its in-world CGGameObject_C only.
    OBJ_FLAGS_GAMEOBJECT = 0x20,
    // TYPEMASK_CORPSE — a player's corpse, or bones.
    OBJ_FLAGS_CORPSE = 0x80,

    // CGCorpse_C::m_corpse — the corpse's updatefields (CGCorpseData), in the
    // slot a unit keeps OFF_UNIT_DESCRIPTOR: the owner's GUID at +0x00, flags at
    // +0x6C. CORPSE_FLAG_BONES marks bones, which the engine never treats as a
    // player's corpse (CGCorpse_C::CanHighlight 0x00706590 reads
    // `[[corpse+0xD0]+0x6C] & 1`).
    OFF_CORPSE_DATA = 0xD0,
    OFF_CORPSE_FIELD_OWNER = 0x00,
    OFF_CORPSE_FIELD_FLAGS = 0x6C,
    CORPSE_FLAG_BONES = 0x1,

    // ClntObjMgrEnumVisibleObjects — `int __cdecl(int (__cdecl *cb)(uint64
    // guid, void *ctx), void *ctx)`. Calls `cb` for each visible object until
    // it returns 0. It reads the current ObjectMgr without a null check, so
    // call it only in the world.
    FUN_CLNT_OBJ_MGR_ENUM_VISIBLE_OBJECTS = 0x004D4B30,

    // UnitNameFromGUID (src/unit/NameFromGUID.cpp). Two name sources, mirroring
    // the engine's own Script_UnitName (FUN_0060E740):
    //   * in-world CGUnit -> FUN_004FD0E0(unit, &realmOut, 1) -> name (any player
    //     or creature you can see). `__thiscall`; realmOut receives the realm
    //     string pointer (null for creatures).
    //   * player name cache -> FUN_0067D770, a `__thiscall` DBCache::GetRecord on
    //     the cache object at VAR_PLAYER_NAME_CACHE (DBCache<NameCache, uint64_t>):
    //     `ECX = cache; (guidLo, guidHi, const WOWGUID *guid, callback, param,
    //     bool unique)`, non-null return = the record. A null callback keeps it
    //     a pure lookup; with one, a miss sends CMSG_NAME_QUERY (see
    //     src/cache/Cache.cpp). Same store/record that backs
    //     GetPlayerInfoByGUID, so it covers cached players (group, chat, combat)
    //     whether or not they're in view. Record holds the name inline at +0x00
    //     and the realm inline at +0x34.
    //
    //     The cache throttles itself: built with 256 queries per minute, it
    //     sends at most 128 per 30 s window and holds the rest in its own queue.
    //     Its query is the opcode and the GUID, no requester GUID
    //     (sendRequester = false).
    FUN_UNIT_NAME_FROM_OBJECT = 0x004FD0E0,
    VAR_PLAYER_NAME_CACHE = 0x00C5D938,
    FUN_PLAYER_NAME_CACHE_GET = 0x0067D770,
    OPCODE_CMSG_NAME_QUERY = 0x50, // payload: uint64 guid
    // Script_GetPlayerInfoByGUID — `int __cdecl(L)`. Reads the name cache with
    // no callback (it asks the server only for an arena commentator), so an
    // uncached player returns nothing.
    FUN_SCRIPT_GET_PLAYER_INFO_BY_GUID = 0x00613F90,
    OFF_PLAYER_NAME_REC_NAME = 0x00,
    OFF_PLAYER_NAME_REC_REALM = 0x34,

    // CGObject::m_obj — the object's own updatefields (CGObjectData), whose
    // first field is the object's GUID (OBJECT_FIELD_GUID).
    OFF_OBJECT_DATA = 0x08,
    OFF_OBJECT_DATA_GUID = 0x00,

    // CGUnit descriptor (updatefields buffer) pointer offset.
    // Verified inside the engine's own `Script_UnitClassBase`
    // (FUN_00610040): reads class byte as
    // `*(byte *)(*(int *)(unit + 0xD0) + 0x45)` — two derefs.
    OFF_UNIT_DESCRIPTOR = 0xD0,

    // Class byte position inside the descriptor block. This is the
    // class field of `UNIT_FIELD_BYTES_0` (byte 1 of that uint32):
    // descriptor index 0x11 (17), so 17 * 4 + 1 = 0x45. Layout:
    //   byte 0 = race, byte 1 = class, byte 2 = gender, byte 3 = power.
    OFF_UNIT_DESCRIPTOR_CLASS_BYTE = 0x45,

    // Race byte — byte 0 of the SAME UNIT_FIELD_BYTES_0 dword
    // (descriptor index 0x11, 17 * 4 + 0 = 0x44). Verified in
    // `Script_UnitRace` (FUN_0060FD40, "Usage: UnitRace(\"unit\")"):
    // reads `*(byte *)(*(int *)(unit + 0xD0) + 0x44)` for non-player
    // units — the exact sibling of the class read at +0x45.
    OFF_UNIT_DESCRIPTOR_RACE_BYTE = 0x44,

    // UNIT_FIELD_HEALTH / UNIT_FIELD_MAXHEALTH within the unit descriptor
    // (`unit + OFF_UNIT_DESCRIPTOR`). Both uint32, stored at face value (no
    // display divisor). Verified in Script_UnitHealthMax (FUN_0060EC60 reads
    // maxhealth at `*(*(unit+0xD0) + 0x68)`) and the health getter FUN_0071C2C0
    // that Script_UnitHealth calls (`*(*(unit+0xD0) + 0x48)` in the normal case).
    OFF_UNIT_FIELD_HEALTH = 0x48,
    OFF_UNIT_FIELD_MAXHEALTH = 0x68,

    // UNIT_FIELD_POWER1..7 / MAXPOWER1..7 in the same descriptor: POWER[t] at
    // +0x4C + t*4, MAXPOWER[t] at +0x6C + t*4 (t = 0..6 = mana, rage, focus,
    // energy, happiness, runes, runic power). The unit's ACTIVE power type is
    // byte 3 of UNIT_FIELD_BYTES_0 (+0x47). Verified in Script_UnitPower /
    // Script_UnitPowerMax (FUN_0060ED40 / FUN_0060EF40) and the power getter
    // FUN_0071C2E0 (`*(*(unit+0xD0) + 0x4C + t*4)`).
    OFF_UNIT_DESCRIPTOR_POWER_TYPE = 0x47,
    OFF_UNIT_FIELD_POWER_BASE = 0x4C,    // POWER[t]    = base + t*4
    OFF_UNIT_FIELD_MAXPOWER_BASE = 0x6C, // MAXPOWER[t] = base + t*4

    // The getters UnitHealth / UnitPower read current values through: with the
    // predictedHealth / predictedPower CVar on (its int value at +0x30 of the
    // CVar object at 0x00BD0A04 / 0x00BD0A08) they return the client's
    // predicted value (CGUnit_C::m_predictedHealth at unit+0xFB0,
    // m_predictedPower[t] at unit+0xFB4 + t*4), else the descriptor field
    // above. Health: __fastcall(unit). Power: __thiscall(unit, type), and type
    // -2 reads health.
    FUN_UNIT_GET_HEALTH = 0x0071C2C0,
    FUN_UNIT_GET_POWER = 0x0071C2E0,

    // Power display-divisor table (uint32[], indexed by power type). Rage and
    // runic power are stored x10, so UnitPower divides the raw field by this
    // before returning. `FUN_007FDE00(t)` is just `t < 0 ? 1 : table[t]`.
    VAR_POWER_DISPLAY_DIVISOR_TABLE = 0x00AF5220,

    // UNIT_CREATED_BY_SPELL — the spellID of the spell that summoned this
    // unit (totem-drop spell for a totem, summon spell for a pet/guardian/
    // wild summon), 0 for anything not spell-summoned. A broadcast descriptor
    // field, readable for any unit in range. Verified in the unit-title
    // builder (FUN_0061E830, the "%s's Pet/Guardian/…" formatter): it copies
    // the Spell.dbc record for `*(desc + 0x12C)`, scans for Effect == 0x1C
    // (SPELL_EFFECT_SUMMON), and maps EffectMiscValueB through
    // SummonProperties.dbc to pick the UNITNAME_SUMMON_TITLE%d string. The
    // same function anchors the owner-GUID pair the title names: CHARMEDBY
    // at desc+0x18, falling back to CREATEDBY at desc+0x28.
    OFF_UNIT_FIELD_CREATED_BY_SPELL = 0x12C,
    // UNIT_FIELD_CHARMEDBY / UNIT_FIELD_CREATEDBY GUIDs (lo, hi), relative to
    // the descriptor like the field above. CGUnit::GetCharmerOrCreatorGuid
    // (0x004F5F20) returns CHARMEDBY when it is nonzero, else CREATEDBY.
    OFF_UNIT_FIELD_CHARMED_BY = 0x18,
    OFF_UNIT_FIELD_CREATED_BY = 0x28,

    // Group-roster fallback for a party/raid member outside the client's
    // object-sync range (no live object to read a descriptor from). The
    // token -> GUID -> party -> raid resolution is wrapped by Unit::ResolveMember
    // (unit/Resolve.h) — the same fallthrough Script_UnitHealth / UnitHealthMax
    // take when their object lookup misses. All __cdecl internal primitives, no
    // Lua surface:
    //   token -> GUID:  FUN_0060ABF0(const char *token, uint32 out[2], char flag)
    //                   (flag 0; writes {lo, hi}, returns bool success)
    //   member by GUID: FUN_00513C30(const uint32 guid[2]) -> record* | null
    //                   (party, then raid, then arena: the CGPartyMemberState)
    //   pet by GUID:    FUN_00513CB0(const uint32 guid[2]) -> record* | null
    //                   (the same three, by the member's pet: the CGPartyPetState;
    //                   the "raid" offsets below are this record's)
    // Record fields are per-stat; the health fields (uint32) are party health
    // @+0x0C, max @+0x10; raid health @+0x5C, max @+0x60. The power fields (both
    // u16, and the roster caches only the member's ACTIVE power type) are party
    // type @+0x0A / current @+0x14 / max @+0x16; raid type @+0x58 / current
    // @+0x64 / max @+0x66. All from Script_UnitPower / Script_UnitPowerMax.
    FUN_TOKEN_TO_GUID = 0x0060ABF0,
    FUN_PARTY_ROSTER_BY_GUID = 0x00513C30,
    FUN_RAID_ROSTER_BY_GUID = 0x00513CB0,
    OFF_PARTY_MEMBER_HEALTH = 0x0C,
    OFF_PARTY_MEMBER_MAXHEALTH = 0x10,
    OFF_RAID_MEMBER_HEALTH = 0x5C,
    OFF_RAID_MEMBER_MAXHEALTH = 0x60,
    OFF_PARTY_MEMBER_POWER_TYPE = 0x0A,
    OFF_PARTY_MEMBER_POWER = 0x14,
    OFF_PARTY_MEMBER_MAXPOWER = 0x16,
    OFF_RAID_MEMBER_POWER_TYPE = 0x58,
    OFF_RAID_MEMBER_POWER = 0x64,
    OFF_RAID_MEMBER_MAXPOWER = 0x66,
    // CGPartyMemberState, the record FUN_PARTY_ROSTER_BY_GUID returns: flags
    // (u16; MEMBER_FLAG_CONNECTED = 0x1, and 0x20, a server bit the minimap's
    // party/raid blips skip a member for), the AreaTable zone, and the X/Y
    // world position (int16, whole yards) SMSG_PARTY_MEMBER_STATS sends. No Z.
    // The minimap also skips a member whose zone is on another continent.
    OFF_PARTY_MEMBER_FLAGS = 0x08,
    PARTY_MEMBER_FLAG_CONNECTED = 0x01,
    // Where the online bit changes:
    //   - Packet_HandlePartyMemberStats — `int __cdecl(void *, int msgID, uint
    //     time, CDataStore *)`, SMSG_PARTY_MEMBER_STATS and its _FULL form:
    //     stores the new record, then passes the old and new ones to
    //     CGPlayer_C::DispatchPartyMemberStatsChanges — `void __cdecl(const
    //     uint64 *guid, uint changes, const record *old, const record *new)`,
    //     which raises the unit events (also called by two record refreshes,
    //     0x006E15A0 and 0x0072A950).
    //   - Packet_SMSG_GROUP_LIST — `int __cdecl(void *, int msgID, uint time,
    //     CDataStore *)`: each party member's record through
    //     CGPartyInfo::AddMember, each raid member's in CGRaidInfo::UpdateRoster
    //     (which fires RAID_ROSTER_UPDATE), all with no unit event.
    FUN_PACKET_PARTY_MEMBER_STATS = 0x006CF9B0,
    FUN_DISPATCH_PARTY_MEMBER_STATS_CHANGES = 0x006CF740,
    FUN_PACKET_SMSG_GROUP_LIST = 0x006D8870,
    SMSG_PARTY_MEMBER_STATS = 0x07E,
    PARTY_MEMBER_FLAG_NO_POSITION = 0x20,
    OFF_PARTY_MEMBER_ZONE_ID = 0x1A,
    OFF_PARTY_MEMBER_POS_X = 0x1C,
    OFF_PARTY_MEMBER_POS_Y = 0x1E,

    // Local player class byte global. Populated by the engine during
    // login session setup — well before the unit descriptor at
    // `unit + OFF_UNIT_DESCRIPTOR` is ready. Both `Script_UnitClass`
    // (FUN_0060FEC0) and `Script_UnitClassBase` (FUN_00610040) take
    // a fast path for the `"player"` token that reads this byte
    // directly via `FUN_006B1080` (one-line accessor: returns
    // `*(byte *)VAR_LOCAL_PLAYER_CLASS_BYTE`). Use this path for
    // `"player"` to avoid the at-login race where the descriptor
    // hasn't been populated yet.
    VAR_LOCAL_PLAYER_CLASS_BYTE = 0x00C79E89,

    // Local player race byte global — byte 0 of the login-session
    // UNIT_FIELD_BYTES_0 (race @ 0x00C79E88, class @ +1 = 0xC79E89,
    // gender @ +2 = 0xC79E8A). `Script_UnitRace`'s "player" fast path
    // reads it via `FUN_006B1070` (returns `*(byte *)0x00C79E88`), the
    // race sibling of the class accessor `FUN_006B1080`. Same at-login-
    // race rationale as the class byte — valid before the unit
    // descriptor is populated.
    VAR_LOCAL_PLAYER_RACE_BYTE = 0x00C79E88,

    // ChrRaces.dbc client store — `[min, max]`-bounded index table, same
    // struct layout as the Faction.dbc store above (max, min = max+4,
    // index-table = min+0x10). record = (*(void***)INDEX_TABLE)[raceID - *MIN],
    // valid when *MIN <= raceID <= *MAX. Verified in `Script_UnitRace`
    // (FUN_0060FD40): `iVar7 = *(int*)(DAT_00ad3448 + (raceID - DAT_00ad3438)*4)`.
    VAR_CHRRACES_DBC_MAX_INDEX = 0x00AD3434,
    VAR_CHRRACES_DBC_MIN_INDEX = 0x00AD3438,
    VAR_CHRRACES_DBC_INDEX_TABLE = 0x00AD3448, // ptr to array of record ptrs
    // Filename (clientFileString) column — a single locale-independent char*
    // ("Human", "NightElf", "Scourge", …), distinct from the localized Name.
    // `Script_UnitRace` returns it as its second value: `*(char**)(record+0x2C)`.
    OFF_CHRRACES_CLIENT_FILE_STRING = 0x2C,
    // Script_UnitFactionGroup's (0x0060D0A0) "player" path: the race's
    // faction template (ChrRaces +0x08), the template's faction-group mask
    // (FactionTemplate.dbc +0x0C), then the first FactionGroup.dbc row (a
    // plain array: count, records of 0x10) whose mask bit is set and whose
    // name is not empty. Its internal name is "Alliance" or "Horde".
    OFF_CHRRACES_FACTION_TEMPLATE = 0x08,
    VAR_FACTIONTEMPLATE_DBC_MAX_INDEX = 0x00AD3890,
    VAR_FACTIONTEMPLATE_DBC_MIN_INDEX = 0x00AD3894,
    VAR_FACTIONTEMPLATE_DBC_INDEX_TABLE = 0x00AD38A4,
    OFF_FACTIONTEMPLATE_FACTION_GROUP = 0x0C,
    VAR_FACTIONGROUP_DBC_COUNT = 0x00AD3844,
    VAR_FACTIONGROUP_DBC_RECORDS = 0x00AD3858,
    FACTIONGROUP_RECORD_SIZE = 0x10,
    OFF_FACTIONGROUP_MASK_ID = 0x04,
    OFF_FACTIONGROUP_INTERNAL_NAME = 0x08,
    OFF_FACTIONGROUP_NAME = 0x0C,

    // Per-player inventory manager. Offset INTO the CGPlayer
    // returned by ResolveUnitToken("player"), pointing to the
    // CInventoryMgr the engine uses for slot lookups. Found by
    // matching the `(void*)((int)player + 0x18F0)` arg the engine
    // passes to `GetItemBySlot` in `Script_GetInventoryItemID`.
    OFF_PLAYER_INVENTORY_MANAGER = 0x18F0,

    // CGPlayer_C::m_equipBypassSkills (a TSGrowableArray<int32_t> at +0x18BC):
    // its count. The learn-spell processor adds a spell whose Effect[0] is
    // SPELL_EFFECT_TITAN_GRIP (155), Titan's Grip (46917), and the
    // remove-spell processor drops it; CGItem_C::CanGoInSlot lets a
    // two-hander into the off hand through it. HasEquipBypassSkill
    // (0x006D49C0) reads the count at +0x18C0 and the data at +0x18C4.
    OFF_PLAYER_EQUIP_BYPASS_SKILL_COUNT = 0x18C0,

    // CGPlayer_C::CanUseItem — `BOOL __thiscall(this = player, const
    // ItemStats_C *record, int32_t *error)`: the item's required level,
    // class, race, proficiency, skill, spell, honor rank and reputation are
    // met. Its callers test EAX (0x006DFAC6).
    FUN_PLAYER_CAN_USE_ITEM = 0x006DC3F0,

    // `CInventoryMgr::GetItemBySlot(this, int slot0Based)` →
    // CGItem*. `__thiscall(ECX = invMgr, slot)`. Takes a *linearized
    // 0-based* slot. Engine paths all decrement Lua's 1-based slot
    // arg before calling.
    FUN_ITEMMGR_GET_ITEM_BY_SLOT = 0x00754390,

    // Atomic server-side item swap — the packet builder behind every
    // drag-and-drop between two inventory slots. Signature:
    //   `void __thiscall(CGPlayer *player,
    //                    u32 srcItemLo,      u32 srcItemHi,
    //                    u32 srcContainerLo, u32 srcContainerHi, u32 srcLinearSlot,
    //                    u32 dstContainerLo, u32 dstContainerHi, u32 dstLinearSlot,
    //                    int flag)`
    // Found via `Script_PickupContainerItem` (FUN_005D7FF0), which calls
    // it with the cursor item's (guid, container, slot) as the source and
    // the clicked bag slot as the destination. Picks its own opcode from
    // the two container GUIDs: both sides on the player →
    // CMSG_SWAP_INV_ITEM (0x10D, payload `dstSlot, srcSlot`), otherwise
    // CMSG_SWAP_ITEM (0x10C, payload `dstBagIndex, dstSlot, srcBagIndex,
    // srcSlot`) with the bag-index bytes resolved from those GUIDs.
    //
    // The two item-GUID args are passed by the engine's own callers but
    // never read in the body; we pass the real source item GUID anyway to
    // stay faithful to the observed call shape.
    //
    // CAUTION: the function's first act is `if (srcLinearSlot > 0xFF ||
    // dstLinearSlot > 0xFF) int3` — an out-of-range linear slot is a hard
    // crash, not a rejection. Callers must bound both slots first (which
    // `Item::Swap` does, against the owning container's slot count).
    FUN_INVENTORY_SWAP = 0x006DF890,

    // Atomic server-side "split `count` off this stack and place it there" —
    // the sibling of FUN_INVENTORY_SWAP, same arg shape with the flag slot
    // replaced by the count:
    //   `void __thiscall(CGPlayer *player,
    //                    u32 srcItemLo,      u32 srcItemHi,
    //                    u32 srcContainerLo, u32 srcContainerHi, u32 srcLinearSlot,
    //                    u32 dstContainerLo, u32 dstContainerHi, u32 dstLinearSlot,
    //                    int count)`
    // Found at the same `Script_PickupContainerItem` call site, taken instead
    // of the swap when the cursor carries a split amount. Builds
    // CMSG_SPLIT_ITEM (0x10E): `srcBagIndex, srcSlot, dstBagIndex, dstSlot`
    // as bytes, then the count — as a full DWORD, unlike 1.12's single byte,
    // so WotLK stack sizes above 255 (ammo, to 1000) split correctly.
    //
    // CAUTION: traps (int3) on `srcLinearSlot > 0xFF`, `dstLinearSlot > 0xFF`
    // OR `count <= 0` — a zero count is a crash here, not a no-op. Bound all
    // three before calling.
    FUN_INVENTORY_SPLIT = 0x006DB9D0,

    // CGItem field block — the item's synced values, reached through the
    // pointer at `item + OFF_ITEM_FIELD_BLOCK`. Distinct from a CGUnit's
    // `OFF_UNIT_DESCRIPTOR` accessor at +0xD0: an item carries both, and this
    // is the one holding raw field values.
    //
    // Verified twice in `Script_GetContainerItemInfo` (FUN_005D7A90), whose
    // second return — the stack count — is
    // `*(int *)(*(int *)(item + 0xD4) + 0x20)`; and in the cursor-split math
    // inside `Script_PickupContainerItem`, which computes a destination
    // stack's free room as `maxStack - *(int *)(*(int *)(item + 0xD4) + 0x20)`.
    OFF_ITEM_FIELD_BLOCK = 0xD4,
    OFF_ITEM_FIELD_STACK_COUNT = 0x20,
    // ITEM_FIELD_FLAGS (bit 3 = wrapped), ITEM_FIELD_PROPERTY_SEED and
    // ITEM_FIELD_RANDOM_PROPERTIES_ID, relative to the field block. The link
    // builder `CGTooltip::GetItemHyperlinkString` (FUN_0061E3A0) tests
    // `flags >> 3 & 1` and `CGItem_C::BuildItemName`'s caller reads the
    // random-properties ID only when the item isn't wrapped.
    OFF_ITEM_FIELD_FLAGS = 0x3C,
    ITEM_FIELD_FLAG_WRAPPED = 0x8,
    OFF_ITEM_FIELD_PROPERTY_SEED = 0xD0,
    OFF_ITEM_FIELD_RANDOM_PROPERTIES_ID = 0xD4,
    // ITEM_FIELD_DURABILITY / ITEM_FIELD_MAXDURABILITY. Script_GetContainerItemDurability
    // (0x005D7EF0) reads both as 0 for a wrapped item and answers nothing when
    // the maximum is 0.
    OFF_ITEM_FIELD_DURABILITY = 0xD8,
    OFF_ITEM_FIELD_MAX_DURABILITY = 0xDC,

    // CGItem_C::m_itemFlags — client-side state. Bit 0 (ITEM_CLIENT_LOCKED) is
    // the "locked by a pending move/trade/mail" flag stock
    // `GetContainerItemInfo` returns as `locked`.
    OFF_ITEM_CLIENT_FLAGS = 0x394,
    ITEM_CLIENT_FLAG_LOCKED = 0x1,

    // Script_GetContainerItemInfo (0x005D7A90)'s `readable` and `lootable`.
    // Readable: the item's own test, the CGItem_C virtual at +0xDC (`int
    // __thiscall(this, 0)`), or ITEM_FIELD_FLAGS bit 9. Lootable: bit 2 of the
    // flags its CGItemData (item + OFF_ITEM_DATA) answers from its virtual at
    // +0 (`uint32_t __thiscall(this, 0)`), the call
    // FUN_ITEM_DATA_GET_ENCHANTMENT_ID makes too.
    VTBL_ITEM_IS_READABLE = 0xDC,
    ITEM_FIELD_FLAG_READABLE = 0x200,
    VTBL_ITEM_DATA_FLAGS = 0,
    ITEM_DATA_FLAG_LOOTABLE = 0x4,
    // `const char *__thiscall(CGItem_C *)`: the item's icon name, from its
    // Item.dbc display through FUN_ICON_BASENAME_BY_DISPLAY_ID.
    FUN_ITEM_ICON_NAME = 0x0070AA00,
    // `const char *__cdecl(int id)`: StringLookups.dbc's path `id`; 3 is
    // "Interface\Icons", the directory Script_GetContainerItemInfo puts in
    // front of the icon name.
    FUN_STRING_LOOKUP = 0x00634910,
    STRING_LOOKUP_ICONS = 3,
    // Script_GetContainerItemQuestInfo (0x005D9400): a quest item is one with
    // bonding 4; the quest it starts is at +0x18C; isActive is
    // `int __cdecl(int questID)`, 1 when that quest is in the quest log.
    OFF_ITEMSTATS_START_QUEST = 0x18C,
    ITEM_BONDING_QUEST = 4,
    FUN_QUEST_LOG_HAS_QUEST = 0x005E11D0,
    // CGItem_C::GetSpellCharges — `int __thiscall(this)`: the charges the item
    // has left. With FUN_ITEM_GET_USABLE_SPELL_CHARGES above 0 and none left,
    // Script_GetContainerItemCooldown (0x005D7D90) reports no cooldown.
    FUN_ITEM_GET_SPELL_CHARGES = 0x00707DC0,
    // Spell_C_GetItemCooldown — `bool __cdecl(CGItem_C *item, int *duration,
    // uint *start, uint *enable)`, in ms — and the same by itemID.
    // Script_GetItemCooldown (0x00510FC0) asks the first for an equipped item
    // with an on-use enchant (FUN_ITEM_FIND_USE_ENCHANT), the second otherwise.
    FUN_SPELL_GET_ITEM_COOLDOWN = 0x008090C0,
    FUN_SPELL_GET_ITEM_ID_COOLDOWN = 0x00809030,

    // What the C_Item item queries read (src/item/Traits.cpp, Gem.cpp,
    // Uniqueness.cpp, Set.cpp), from ItemStats_C in the order the
    // SMSG_ITEM_QUERY_SINGLE_RESPONSE parser fills it; +0x1EC verified at
    // Script_GetItemUniqueness (0x00516FBB).
    OFF_ITEMSTATS_SPELL_CHARGES = 0x128,         // int[5]; < 0 = the item goes
    OFF_ITEMSTATS_BAG_FAMILY = 0x1B8,
    OFF_ITEMSTATS_SOCKET_COLOR = 0x1C0,          // uint[3]; 0 = no socket
    OFF_ITEMSTATS_ITEM_LIMIT_CATEGORY = 0x1EC,
    ITEM_FLAG_UNIQUE_EQUIPPABLE = 0x80000,       // in OFF_ITEMSTATS_FLAGS
    ITEM_SPELL_TRIGGER_ON_USE = 0,
    ITEM_SPELL_TRIGGER_LEARN_SPELL = 6,
    ITEM_SPELL_SLOTS = 5,
    INVTYPE_AMMO = 24,
    INVTYPE_THROWN = 25,
    MAX_ITEM_SOCKETS = 3,
    // ItemLimitCategory.dbc (WowClientDB 0x00AD3E48): name, quantity.
    VAR_ITEMLIMITCATEGORY_DBC_MAX_INDEX = 0x00AD3E54,
    VAR_ITEMLIMITCATEGORY_DBC_MIN_INDEX = 0x00AD3E58,
    VAR_ITEMLIMITCATEGORY_DBC_INDEX_TABLE = 0x00AD3E68,
    OFF_ITEMLIMITCATEGORY_NAME = 0x04,
    OFF_ITEMLIMITCATEGORY_QUANTITY = 0x08,
    // ItemSet.dbc (WowClientDB 0x00AD3EFC), as the tooltip builder reads it.
    VAR_ITEMSET_DBC_MAX_INDEX = 0x00AD3F08,
    VAR_ITEMSET_DBC_MIN_INDEX = 0x00AD3F0C,
    VAR_ITEMSET_DBC_INDEX_TABLE = 0x00AD3F1C,
    OFF_ITEMSET_NAME = 0x04,
    // SpellItemEnchantment.dbc columns (the store is VAR_SPELLITEMENCHANTMENT_*):
    // three effect types, their minimum amounts, and the gem that applies it.
    OFF_SPELLITEMENCHANTMENT_EFFECT = 0x08,
    OFF_SPELLITEMENCHANTMENT_EFFECT_POINTS_MIN = 0x14,
    OFF_SPELLITEMENCHANTMENT_SRC_ITEM_ID = 0x44,
    ITEM_ENCHANTMENT_EFFECTS = 3,
    ITEM_ENCHANTMENT_TYPE_PRISMATIC_SOCKET = 8,
    // CGItemData (a held item + 0xD0)::GetEnchantmentId — `int __thiscall(slot)`:
    // the enchant in slot `slot` (2..4 are the sockets), 0 when the item's
    // data flags hide its enchants. Script_GetItemGem calls it.
    OFF_ITEM_DATA = 0xD0,
    FUN_ITEM_DATA_GET_ENCHANTMENT_ID = 0x00518B30,
    ITEM_ENCHANTMENT_SLOT_SOCKET_1 = 2,
    // CGBag_C::GetItemIdByName — `CGItem_C *__thiscall(bag, const char *name,
    // WOWGUID *container, uint32_t *slot, int)`: the first carried item named
    // `name`; the bag is the player + OFF_PLAYER_INVENTORY_MANAGER.
    // Script_GetItemGem calls it with 0.
    FUN_BAG_FIND_ITEM_BY_NAME = 0x00754B90,
    // The engine's GetItemSpell (0x00510EF0, itemID in ESI) behind
    // IsHelpfulItem, IsHarmfulItem and ItemHasRange, as its two calls:
    // CGActionBar::FindUseEnchantItemPtr — `CGItem_C *__cdecl(int itemID)`, an
    // equipped item of that ID with an on-use enchant — then that item's
    // CGItem_C::GetEnchantmentSpell — `int __thiscall(item, 0)`; with no such
    // item, FUN_ITEM_GET_ONUSE_SPELL. Its argument is a spell effect: the
    // item's first spell with that effect (any for 0), else its enchantment's.
    FUN_ITEM_FIND_USE_ENCHANT = 0x005A86B0,
    FUN_ITEM_GET_ENCHANTMENT_SPELL = 0x00707C60,
    // CGTooltip::GetItemQualityColor — `const CImVector *__cdecl(uint quality)`
    // (BGRA bytes) — and GetItemQualityColorString — `const char *__cdecl(uint
    // quality)`, "|cffRRGGBB". Both index 8 entries (0..7) and treat any other
    // quality as 1.
    FUN_ITEM_QUALITY_COLOR = 0x0061A510,
    FUN_ITEM_QUALITY_COLOR_STRING = 0x0061A530,
    ITEM_QUALITY_ENGINE_COUNT = 8,

    // What the C_Item player-state queries call (src/item/Count.cpp,
    // Equipped.cpp, Usable.cpp), as 3.3.5's own Script_GetItemCount
    // (0x0051C2E0), Script_IsUsableItem (0x0051C450), Script_IsEquippedItem
    // (0x0051C690), Script_IsEquippedItemType (0x0051C740), Script_IsCurrentItem
    // (0x005110D0) and Script_IsItemInRange (0x0051C9C0) call them. The bag
    // functions are __thiscall on the player's CGBag_C (player +
    // OFF_PLAYER_INVENTORY_MANAGER).
    //   CGBag_C::GetItemTypeCount(int itemID, uint flags) -> int
    //   CGBag_C::GetItemTypeCharges(int itemID, uint flags) -> int
    //   CGBag_C::FindItemOfType(int itemID, uint flags) -> CGItem_C *
    //   CGBag_C::FindItem(callback, void *param, WOWGUID *container,
    //                     uint *slot, uint flags) -> CGItem_C *
    FUN_BAG_GET_ITEM_TYPE_COUNT = 0x00754D00,
    FUN_BAG_GET_ITEM_TYPE_CHARGES = 0x00754D50,
    FUN_BAG_FIND_ITEM_OF_TYPE = 0x00754A20,
    FUN_BAG_FIND_ITEM = 0x007546F0,
    BAG_SEARCH_EQUIPMENT = 0x1,
    BAG_SEARCH_BANK = 0x8,
    BAG_SEARCH_CHARGES = 0x80,
    // FindItem callbacks Script_IsEquippedItemType passes: an item that fits
    // inventory type *param, and an item whose class or subclass name is the
    // string param.
    FUN_BAG_MATCH_INVENTORY_TYPE = 0x005176F0,
    FUN_BAG_MATCH_CLASS_NAME = 0x00517740,
    // CGItem_C::GetUsableSpellCharges — `int __thiscall(item)`;
    // CGItem_C::NumBaseCharges — `int __cdecl(int itemID)`;
    // CGItem_C::GetSpellCooldownInfo — `void __thiscall(item, uint *cooldown,
    // uint *categoryCooldown, uint *category)`; CGItem_C::GetCooldowns — `void
    // __cdecl(int itemID, uint *cooldown, uint *categoryCooldown, uint
    // *category)`.
    FUN_ITEM_GET_USABLE_SPELL_CHARGES = 0x00706F40,
    FUN_ITEM_NUM_BASE_CHARGES = 0x00706BF0,
    FUN_ITEM_GET_SPELL_COOLDOWN_INFO = 0x00707E90,
    FUN_ITEM_GET_COOLDOWNS = 0x00706C50,
    // ItemStats flag: the item ignores the arena's ban on long-cooldown and
    // charge-limited items.
    ITEM_FLAG_IGNORE_DEFAULT_ARENA_RESTRICTIONS = 0x200000,
    ITEM_ARENA_MAX_COOLDOWN_MS = 900000,
    // Spell_C_GetSpellReagentUses — `int __cdecl(int spellID)`: how many casts
    // the carried reagents allow, 0 when the spell takes none.
    // Spell_C_NeedsCooldownEvent — `int __cdecl(int itemID)`: the item's
    // cooldown waits on an event (and its data is requested).
    // Spell_C_IsUsableAction — `bool __cdecl(CGUnit_C *, const SpellRec *,
    // const WOWGUID &target, const ItemStats_C *item, bool ignoreControl)`.
    // Spell_C_HaveSpellPower — `bool __cdecl(CGUnit_C *, const SpellRec *)`.
    // Spell_C_IsCurrentItem — `bool __cdecl(int itemID)`: a pending cast came
    // from that item. IsItemInRange also calls FUN_SPELL_RANGE_CHECK_SELECTED.
    FUN_SPELL_REAGENT_USES = 0x00801770,
    FUN_SPELL_NEEDS_COOLDOWN_EVENT = 0x0080AC10,
    FUN_SPELL_IS_USABLE_ACTION = 0x0080B5D0,
    FUN_SPELL_HAVE_SPELL_POWER = 0x008017E0,
    FUN_SPELL_IS_CURRENT_ITEM = 0x00805FC0,
    // SStrCmpI / SStrCmpUTF8I — `int __stdcall(const char *, const char *,
    // uint maxChars)`, 0 for equal ignoring case.
    FUN_SSTR_CMP_I = 0x0076E780,
    FUN_SSTR_CMP_UTF8_I = 0x0076EA40,
    STORM_MAX_STR = 0x7FFFFFFF,

    // What the C_Item actions call (src/item/Use.cpp, Lock.cpp), as 3.3.5's own
    // Script_UseItemByName (0x0051CD00), Script_EquipItemByName (0x0051CDB0),
    // Script_PickupItem (0x00522FB0) and Script_DropItemOnUnit (0x0051BDD0)
    // call them. Protection lives in these primitives (the cast and equip
    // paths ask CGGameUI::CanPerformAction), so calling them blocks tainted
    // code as the globals do.
    //   CGItem_C::UseItem — `int __thiscall(item, WOWGUID *target, int
    //     confirmed)`.
    //   CGBag_C::FindItemOfType — `CGItem_C *__thiscall(bag, int itemID,
    //     WOWGUID *container, uint *slot, uint flags)`, the overload that
    //     reports where the item is (FUN_BAG_FIND_ITEM_OF_TYPE does not).
    //   CGPlayer_C::AutoEquipItem — `void __thiscall(player, WOWGUID
    //     container, uint slot, BOOL ignoreBind)`.
    //   CGPlayer_C::AutoEquipItemToSlot — `void __thiscall(player, CGItem_C *,
    //     uint slot, BOOL ignoreBind)`.
    //   CGPlayer_C::AutoEquipCursorItem — `void __thiscall(player, BOOL
    //     ignoreBind)`.
    //   CGGameUI::SetCursorVirtualItem — `void __cdecl(int itemID, int
    //     displayID, int slot, int cursorType, int stackSplit)`; it clears the
    //     cursor first and puts nothing there for itemID 0.
    //   CGGameUI::ClearCursor — `void __cdecl(BOOL unlock, BOOL sendEvent)`.
    //   CGTradeInfo::AddCursorItem — `void __cdecl(bool bound)`;
    //   CGTradeInfo::InitiateTrade — `void __cdecl(WOWGUID unit, int)`;
    //   CGTradeInfo::m_tradingPlayer, the GUID traded with (0 when none).
    //   CGPetInfo::GetPet — `WOWGUID __cdecl(int index)`.
    //   Spell_C_HandleItemDrop — `bool __cdecl(CGItem_C *, CGUnit_C *)`: feeds
    //     the cursor item to the pet.
    //   CGGameUI::LockItem / UnlockItem — `void __cdecl(WOWGUID item)`: set or
    //     clear the item's client lock (ITEM_LOCK_CHANGED, ITEM_LOCKED /
    //     ITEM_UNLOCKED) and refresh the action bars' usable state.
    FUN_ITEM_USE = 0x00708C20,
    FUN_BAG_FIND_ITEM_OF_TYPE_AT = 0x00754A50,
    FUN_PLAYER_AUTO_EQUIP_ITEM = 0x006DFEE0,
    FUN_PLAYER_AUTO_EQUIP_ITEM_TO_SLOT = 0x006DFF90,
    FUN_PLAYER_AUTO_EQUIP_CURSOR_ITEM = 0x006DFC40,
    FUN_SET_CURSOR_VIRTUAL_ITEM = 0x00520D30,
    FUN_CLEAR_CURSOR = 0x00519280,
    FUN_TRADE_ADD_CURSOR_ITEM = 0x00586B50,
    FUN_TRADE_INITIATE = 0x00703CF0,
    VAR_TRADING_PLAYER_GUID = 0x00BFA658,
    FUN_PET_GET_PET = 0x005D3390,
    FUN_SPELL_HANDLE_ITEM_DROP = 0x0080DCF0,
    FUN_UI_LOCK_ITEM = 0x00513740,
    FUN_UI_UNLOCK_ITEM = 0x00513770,
    // What the C_Item confirmations call (src/item/Confirm.cpp), as 3.3.5's
    // own Script_ConfirmBindOnUse (0x00510DB0), Script_BindEnchant
    // (0x00522F70), Script_ReplaceEnchant (0x005167A0),
    // Script_ReplaceTradeEnchant (0x00510B80), Script_EndRefund (0x00523370)
    // and Script_EndBoundTradeable (0x005233D0) call them, all __cdecl:
    //   CGItem_C::ConfirmBindOnUse() — uses the item USE_BIND_CONFIRM asked
    //     about, confirmed.
    //   CGGameUI::CastItemSpell(WOWGUID item, int confirmed) — casts the
    //     pending item spell (an enchant) at the item it targets;
    //     CGGameUI::m_lastItemSpellTarget is that item.
    //   Spell_C_HandleSpriteClick(CGObject_C *, PendingSpellCast *) — targets
    //     the waiting spell at the object (ReplaceEnchant's item).
    //   Spell_C_TargetTradeItem() — targets the waiting spell at the trade's
    //     enchant slot.
    //   CGItemSocketInfo::Accept() — socket the gems in the socketing window.
    //   Spell_C::CastSpell(int spellID, CGItem_C *, WOWGUID target, bool
    //     confirmed); CGGameUI::m_lastEnchantSpellID is the enchant spell
    //     END_BOUND_TRADEABLE "spellenchant" waits on.
    FUN_ITEM_CONFIRM_BIND_ON_USE = 0x007093F0,
    FUN_UI_CAST_ITEM_SPELL = 0x005210D0,
    VAR_LAST_ITEM_SPELL_TARGET = 0x00BD08D8,
    FUN_SPELL_HANDLE_SPRITE_CLICK = 0x0080BC80,
    FUN_SPELL_TARGET_TRADE_ITEM = 0x0080C5F0,
    FUN_ITEM_SOCKET_ACCEPT = 0x005C4FF0,
    VAR_LAST_ENCHANT_SPELL_ID = 0x00BD08E0,
    FUN_SPELL_CAST_SPELL = 0x0080DA40,
    END_REFUND_TYPE_ITEM_SPELL = 1,
    END_REFUND_TYPE_SOCKET = 2,
    // The refund window, as Script_GetContainerItemPurchaseInfo (0x005D8D80)
    // reads it: CGItem_C::m_itemPurchaseData (null for an item bought with
    // no refund), its purchase time in played seconds, the 2-hour window,
    // CGItem_C::HasEnchantments (`bool __thiscall(item)`: an enchanted item
    // has no refund), CGPlayer_C::GetPlayedTime (`int __thiscall(player)`,
    // seconds) and the GUID of the object being looted (never refundable).
    OFF_ITEM_PURCHASE_DATA = 0x3D4,
    OFF_ITEM_PURCHASE_PLAYED_TIME = 0x38,
    ITEM_REFUND_PERIOD_SECONDS = 7200,
    FUN_ITEM_HAS_ENCHANTMENTS = 0x00708AC0,
    FUN_PLAYER_GET_PLAYED_TIME = 0x006CF440,
    VAR_LOOT_OBJECT_GUID = 0x00BFA8D8,
    // The purchase data's costs, as Script_GetContainerItemPurchaseInfo and
    // Script_GetContainerItemPurchaseItem (0x005D8F70) read them: money,
    // honor points, arena points, then up to five item costs (itemIDs, then
    // their counts).
    OFF_ITEM_PURCHASE_MONEY = 0x00,
    OFF_ITEM_PURCHASE_HONOR = 0x04,
    OFF_ITEM_PURCHASE_ARENA = 0x08,
    OFF_ITEM_PURCHASE_ITEM_ID = 0x0C,
    OFF_ITEM_PURCHASE_ITEM_COUNT = 0x20,
    ITEM_PURCHASE_ITEMS = 5,
    // Script_ContainerRefundItemPurchase (0x005D91B0): CMSG_ITEM_REFUND (the
    // item's GUID) while a merchant is open (CGMerchantInfo::m_merchant, the
    // open merchant's GUID), else ERR_INTERNAL_BAG_ERROR.
    CMSG_ITEM_REFUND = 0x4B4,
    VAR_MERCHANT_GUID = 0x00BFA3E8,
    ERR_INTERNAL_BAG_ERROR = 12,
    CURSOR_TYPE_ITEM = 1,
    CURSOR_TYPE_ACTIONBAR_ITEM = 7,
    BAG_SEARCH_BAGS = 0x6,            // the bag slots and the backpack
    BAG_SEARCH_KEYRING = 0x40,
    EQUIPPED_LAST = 18,               // the last equipment slot, 0-based
    OBJ_FLAGS_ITEM_ONLY = 0x02,       // TYPEMASK_ITEM

    // `const char *__cdecl CGTooltip::GetItemHyperlinkString(CGItem_C *item)`:
    // the full link of a held item instance (enchant, gems, random suffix,
    // seed, player level) — what stock `GetContainerItemLink` returns. Writes a
    // static buffer; copy before the next call.
    FUN_ITEM_INSTANCE_HYPERLINK = 0x0061E3A0,
    // `const char *__cdecl CGTooltip::CreateItemLink(int itemID, uint quality,
    // int enchant, const int *gems /*[3]*/, int randomPropertiesID, int seed)`:
    // the stock `GetItemInfo` link — quality colour, suffixed name and the
    // player's level in the level field. Same static buffer.
    FUN_ITEM_CREATE_LINK = 0x0061E290,

    // CInventoryMgr layout: first dword is the live count of linear slots
    // the manager addresses (paperdoll + backpack + bank + keyring). The
    // engine's own bagID→slot encoder (`FUN_005D7380`) bounds every
    // player-side linear slot against it before using it.
    OFF_INVMGR_SLOT_COUNT = 0x00,

    // The player inventory manager's linear-slot map. All of it is one flat
    // index space; a container's bagID picks a range, and a 1-based slot S
    // within it maps to `firstSlot - 1 + S`.
    //
    // Item-holding ranges, read out of the engine's own bagID encoder
    // (`FUN_005D7380`, its `PackBagSlot`):
    //   backpack  (bagID  0) → 0x17..0x26 (16 slots)
    //   bank main (bagID -1) → 0x27..0x42 (28 slots)
    //   keyring   (bagID -2) → 0x56..0x75 (32 slots)
    //
    // Bag-holding ranges — the slots the bags themselves sit in. A bag's
    // CONTENTS are addressed through its own CGContainer from 0, so these
    // only locate the bag object. `FUN_005D7380` reaches them by GUID
    // instead, but `FUN_006DF890`'s "is this a player-direct slot" test
    // (`slot < 0x17 || slot - 0x43 < 7`) pins both ranges exactly:
    //   equipped bags (bagID 1..4)  → 0x13..0x16
    //   bank bags     (bagID 5..11) → 0x43..0x49
    INVMGR_BACKPACK_FIRST_SLOT = 0x17,
    INVMGR_BACKPACK_LAST_SLOT = 0x26,
    INVMGR_BANK_MAIN_FIRST_SLOT = 0x27,
    INVMGR_BANK_MAIN_LAST_SLOT = 0x42,
    INVMGR_KEYRING_FIRST_SLOT = 0x56,
    INVMGR_KEYRING_LAST_SLOT = 0x75,
    INVMGR_BAG_FIRST_SLOT = 0x13,
    INVMGR_BAG_LAST_SLOT = 0x16,
    INVMGR_BANK_BAG_FIRST_SLOT = 0x43,
    INVMGR_BANK_BAG_LAST_SLOT = 0x49,

    // bagID range naming the bank's bag slots, the way `GetContainerItemInfo`
    // numbers them: 1..4 are the equipped bags, 5..11 the bank's seven.
    FIRST_BANK_BAG_ID = 5,
    LAST_BANK_BAG_ID = 11,
    LAST_EQUIPPED_BAG_ID = 4,
    BAG_INDEX_KEYRING = -2,
    BAG_INDEX_BANK = -1,
    BAG_INDEX_BACKPACK = 0,

    // A CInventoryMgr's second dword, and a bag's slot list's: its slot GUIDs,
    // a uint64 per linear slot, 0 for an empty one. Script_GetContainerNumFreeSlots
    // (0x005D7590) and Script_GetContainerFreeSlots (0x005D7820) count a slot
    // free when its GUID is 0.
    OFF_INVMGR_GUID_ARRAY = 0x04,
    // CGItem_C::GetContainer, the virtual at +0x28: a bag's slot list (the
    // CInventoryMgr layout), null for an item that is not a bag.
    VTBL_ITEM_GET_CONTAINER = 0x28,
    // `uint64_t __cdecl(uint32_t bagIndex0)`: the GUID of the bag in bag slot
    // `bagIndex0` (bagID - 1: 0..3 the equipped bags, 4..10 the bank's); 0 for
    // an empty slot, and for a bank bag while no banker is open. 3.3.5's bag
    // scripts reach every bag through it (0x005D7380, their bagID encoder).
    FUN_CONTAINER_BAG_GUID = 0x005D6F20,
    // CGBankInfo::m_banker: the open banker's GUID, 0 while the bank is
    // closed. Script_GetContainerNumFreeSlots and Script_GetContainerFreeSlots
    // see the main bank only while it is set.
    VAR_BANKER_GUID = 0x00BEB9A0,
    // Script_ContainerIDToInventoryID (0x005D6F60): an equipped bag's
    // inventory slot is bagID + 19, a bank bag's bagID + 63.
    EQUIPPED_BAG_INVENTORY_SLOT_OFFSET = 19,
    BANK_BAG_INVENTORY_SLOT_OFFSET = 63,

    // --- C_Container's item actions (src/container/Pickup.cpp, Use.cpp) ---
    //
    // What 3.3.5's Script_PickupContainerItem (0x005D7FF0),
    // Script_SplitContainerItem (0x005D84F0), Script_UseContainerItem
    // (0x005D8650), Script_SocketContainerItem (0x005D8B10) and
    // Script_ShowContainerSellCursor (0x005D8BD0) read and call.
    //
    // Set to 1 by 0x0052B550 and when the client takes control of the active
    // player's mover (0x00513880); nothing writes 0. The bag scripts and
    // CGGameUI::SetCursorItem do nothing while it is clear, unless the player
    // is on a taxi.
    VAR_PLAYER_HAS_CONTROL = 0x00BCFB8C,
    UNIT_FLAG_TAXI_FLIGHT = 0x100000,
    // A slot list's owner (the player for the CInventoryMgr, the bag for a
    // bag's list): the container GUID the inventory packets name a slot by.
    OFF_INVMGR_OWNER_GUID = 0x08,
    // The cursor's bag item (VAR_CURSOR_ITEM_GUID_*): its container's GUID,
    // its linear slot there, and the count split off it (0 for the stack).
    VAR_CURSOR_ITEM_CONTAINER_GUID = 0x00BD0760,
    VAR_CURSOR_ITEM_SLOT = 0x00BD075C,
    VAR_CURSOR_ITEM_SPLIT = 0x00BD0770,
    CURSOR_TYPE_MERCHANT_ITEM = 5,
    CURSOR_TYPE_LOOT_ITEM = 6,
    CURSOR_TYPE_GUILD_BANK_ITEM = 11,
    // CGGameUI::SetCursorItem — `void __cdecl(WOWGUID item, WOWGUID container,
    // uint32 slot, int clearUnlock, int split, int lock)`: clears the cursor
    // (ClearCursor(clearUnlock, 1)), then holds the item.
    FUN_SET_CURSOR_ITEM = 0x00520770,
    // The world cursor's mode (CursorGetMode 0x00616260 returns it); 3 is the
    // "Buy" image a sellable item shows over a merchant, 17 "Repair".
    VAR_CURSOR_MODE = 0x00C25DE4,
    CURSOR_MODE_BUY = 3,
    CURSOR_MODE_REPAIR = 17,
    // The repair cursor's click: CGMerchantInfo::CanRepair — `int __cdecl()`,
    // the open merchant repairs; CGPlayer_C::GetMoney — `uint32 __thiscall
    // (player)`; then CMSG_REPAIR_ITEM (merchant, item, uint8 fromGuildBank)
    // after SI2::PlaySoundByName — `int __cdecl(const char *, const C3Vector *,
    // void *, void *)` — "ITEM_REPAIR"; ERR_NOT_ENOUGH_MONEY short.
    FUN_MERCHANT_CAN_REPAIR = 0x005845B0,
    FUN_PLAYER_GET_MONEY = 0x0051A2B0,
    FUN_SI2_PLAY_SOUND_BY_NAME = 0x004C74A0,
    CMSG_REPAIR_ITEM = 0x2A8,
    ERR_NOT_ENOUGH_MONEY = 0x28,
    // Gift wrapping: the wrap in hand (its GUID, 0 when none), and
    // CGPlayer_C::WrapItem — `void __thiscall(player, CGItem_C *)` — which
    // wraps the item with it (CMSG_WRAP_ITEM).
    VAR_WRAP_ITEM_GUID = 0x00C9EAD0,
    FUN_PLAYER_WRAP_ITEM = 0x006DCF20,
    // Drops onto a bag slot, all naming it by (container GUID, linear slot):
    //   CGPlayer_C::GetBagIndex — `uint8 __thiscall(player, WOWGUID
    //     container)`: the container's bag number on the wire, 0xFF for none.
    //   CGPlayer_C::StoreLootInSlot — `__thiscall(player, WOWGUID container,
    //     uint8 slot, uint8 lootSlot)`: the cursor's loot item.
    //   CGMerchantInfo::GetItem — `void *__cdecl(int index)`: the open
    //     merchant's item, null for none; BuyItemInSlot — `__cdecl(WOWGUID
    //     merchant, void *item, int count, WOWGUID container, uint8 slot)`.
    //   CGPlayer_C::GuildBankToBag — `__thiscall(player, int itemID, uint32
    //     guildBankSlot, uint8 bag, uint8 slot, int count)`, count 0 for the
    //     whole stack. GetGuildBankItemCount — `int __cdecl(int itemID, uint32
    //     guildBankSlot, 0)` — and UnlockGuildBankItem — `__cdecl(int itemID,
    //     uint32 guildBankSlot, 0)` — read and release the slot the cursor
    //     took it from. VAR_GUILD_BANK_GUID: the open guild vault, 0 for none.
    FUN_PLAYER_GET_BAG_INDEX = 0x006D29F0,
    FUN_PLAYER_STORE_LOOT_IN_SLOT = 0x006D2CA0,
    FUN_MERCHANT_GET_ITEM = 0x00584080,
    FUN_MERCHANT_BUY_ITEM_IN_SLOT = 0x006D2EA0,
    FUN_PLAYER_GUILD_BANK_TO_BAG = 0x006DB880,
    FUN_GUILD_BANK_ITEM_COUNT = 0x00513830,
    FUN_GUILD_BANK_UNLOCK_ITEM = 0x00513800,
    VAR_GUILD_BANK_GUID = 0x00C1DC10,
    // A bag item used where it goes, in Script_UseContainerItem's order:
    //   Spell_C_CanTargetItem — `bool __cdecl()`: the spell being aimed
    //     takes an item; otherwise aiming stops.
    //   CGPlayer_C::AutoStoreBankItem / AutoBankItem — `__thiscall(player,
    //     WOWGUID container, uint32 slot)`: from the bank to the bags, and
    //     into the bank while a banker is open.
    //   CGMerchantInfo::SellItem — `__cdecl(WOWGUID merchant, WOWGUID item,
    //     int count)`, count 0 for the stack.
    //   The send-mail tab (SetSendMailShowing) at an open mailbox:
    //     CGMailInfo::AttachItem — `bool __cdecl(int index, WOWGUID item,
    //     WOWGUID container, uint8 slot)`, index -1 for the first free one.
    //   The auctions tab (SetAuctionsTabShowing) at an auctioneer:
    //     CGAuctionInfo::CanAuctionItem — `bool __cdecl(CGItem_C *, bool
    //     showError)` — then the sell slot's item, read by GetSellItem
    //     `__cdecl(WOWGUID *item, WOWGUID *container, uint8 *slot)` and set
    //     by SetSellItem `__cdecl(WOWGUID item, WOWGUID container, uint8
    //     slot)`, and NEW_AUCTION_UPDATE.
    //   A trade: an enchanting item (a spell effect in kTradeEnchantEffects,
    //     FUN_ITEM_GET_ENCHANTMENT_SPELL) goes on the other player's item in
    //     the will-not-be-traded slot (VAR_TRADE_TARGET_ITEM_ID, 0 for none)
    //     through CGTradeInfo::UseItemOnTarget — `__cdecl(CGItem_C *)`;
    //     anything else is added by AddItem — `bool __cdecl(WOWGUID item,
    //     WOWGUID container, uint8 slot)`.
    //   An open guild vault: CGGuildBank::DepositItem — `__cdecl(WOWGUID
    //     item, WOWGUID container, uint32 slot)`.
    //   An item Item.dbc gives an inventory type (FUN_ITEM_DBC_INVENTORY_TYPE
    //     `int __fastcall(CGItem_C *)`) that starts no quest is equipped;
    //     anything else is used, a glyph after USE_GLYPH.
    // Each move to or from the bank and the guild vault ends in
    // CGGameUI::SetLastUsedItem — `__cdecl(WOWGUID item, int itemID)`.
    FUN_SPELL_CAN_TARGET_ITEM = 0x007FD760,
    FUN_PLAYER_AUTO_STORE_BANK_ITEM = 0x006D2A40,
    FUN_PLAYER_AUTO_BANK_ITEM = 0x006D2B30,
    FUN_MERCHANT_SELL_ITEM = 0x006D2D40,
    VAR_SEND_MAIL_SHOWING = 0x00BEB1B9, // uint8
    VAR_MAILBOX_GUID = 0x00BEB030,
    FUN_MAIL_ATTACH_ITEM = 0x0056FFF0,
    VAR_AUCTIONS_TAB_SHOWING = 0x00C0F3F5, // uint8
    VAR_AUCTIONEER_GUID = 0x00C0F3E8,
    FUN_AUCTION_CAN_AUCTION_ITEM = 0x0059D0B0,
    FUN_AUCTION_GET_SELL_ITEM = 0x0059A2B0,
    FUN_AUCTION_SET_SELL_ITEM = 0x0059A280,
    EVENT_NEW_AUCTION_UPDATE = 0x1A1,
    VAR_TRADE_TARGET_ITEM_ID = 0x00BFA5D8,
    FUN_TRADE_USE_ITEM_ON_TARGET = 0x00586C00,
    FUN_TRADE_ADD_ITEM = 0x005877B0,
    FUN_GUILD_BANK_DEPOSIT_ITEM = 0x005A56B0,
    FUN_ITEM_DBC_INVENTORY_TYPE = 0x00707280,
    ITEM_CLASS_GLYPH = 16,
    EVENT_USE_GLYPH = 0x268,
    FUN_UI_SET_LAST_USED_ITEM = 0x005A4780,
    // Socketing: CGItem_C::GetSocketCount — `int __fastcall(CGItem_C *)`, its
    // sockets and prismatic ones — and CGItemSocketInfo::SocketItem —
    // `__cdecl(WOWGUID item)` — which opens the socketing window on it.
    FUN_ITEM_GET_SOCKET_COUNT = 0x007094E0,
    FUN_ITEM_SOCKET_ITEM = 0x005C4680,
    // Script_SetBagPortraitTexture (0x005D7180): CSimpleTexture's script type id, and
    // CSimpleTexture::SetTexture — `int __thiscall(texture, HTEXTURE)`, null
    // to clear — before SetPortraitToTexture — `void __cdecl(CSimpleTexture *,
    // const char *path)` — puts the round portrait of the bag's icon on it.
    VAR_TEXTURE_OBJECT_TYPE = 0x00B4793C,
    FUN_TEXTURE_SET_TEXTURE = 0x00481520,
    FUN_SET_PORTRAIT_TO_TEXTURE = 0x00619330,

    // --- C_Container's bag search (src/container/Search.cpp, text/Fold.cpp) ---
    //
    // CaseAccentInsensitiveParse — `void __cdecl(char *text, uint size, int
    // locale)`: folds UTF-8 `text` in place, lowercased and accent-folded for
    // the locale (VAR_LOCALE_INDEX), as the trade-skill name filter
    // (0x005DC110) folds both sides before its plain substring test. It works
    // in 0x200 UTF-16 units, through a buffer of FOLD_BUFFER_SIZE bytes.
    FUN_CASE_ACCENT_INSENSITIVE_PARSE = 0x007E11D0,
    FOLD_BUFFER_SIZE = 0x400,
    // Script_GetItemStats (0x00608690): ItemStats — a float DPS, then
    // ITEM_STAT_COUNT stat values, ITEM_STATS_SIZE bytes in all — filled from
    // a link by `int __thiscall(stats, const char *link)` (0 for an item not
    // cached), each nonzero value named by `char *__cdecl(int stat, char *buf,
    // int size)` (ITEM_MOD_*_SHORT, RESISTANCE<n>_NAME, EMPTY_SOCKET_*),
    // skipping the two stats it never reports.
    FUN_ITEM_STATS_FROM_LINK = 0x006207A0,
    FUN_ITEM_STAT_KEY = 0x0061BB20,
    ITEM_STATS_SIZE = 0x12C,
    ITEM_STAT_COUNT = 0x49,
    ITEM_STAT_UNREPORTED_1 = 0x31,
    ITEM_STAT_UNREPORTED_2 = 0x32,
    // ItemBagFamily.dbc (WowClientDB 0x00AD3D70): name. An item's
    // OFF_ITEMSTATS_BAG_FAMILY holds bit (id - 1) for each family it is in.
    VAR_ITEMBAGFAMILY_DBC_MAX_INDEX = 0x00AD3D7C,
    VAR_ITEMBAGFAMILY_DBC_MIN_INDEX = 0x00AD3D80,
    VAR_ITEMBAGFAMILY_DBC_INDEX_TABLE = 0x00AD3D90,
    OFF_ITEMBAGFAMILY_NAME = 0x04,
    // CGEquipmentManager's sets (FUN_EQUIPMENT_SET_BY_ID walks them): a Storm
    // list from VAR_EQUIPMENT_SET_LIST, each node's next link at +4 and its set
    // at +8. A set's items are EQUIPMENT_SET_SLOTS GUIDs, 0 for an empty slot
    // and 1 for an ignored one (Script_GetEquipmentSetLocations, 0x005AE860).
    VAR_EQUIPMENT_SET_LIST = 0x00ACFC08,
    OFF_EQUIPMENT_SET_NODE_NEXT = 0x04,
    OFF_EQUIPMENT_SET_NODE_SET = 0x08,
    OFF_EQUIPMENT_SET_ITEMS = 0x198,
    EQUIPMENT_SET_SLOTS = 19,
    // ItemSubClass flag 0x1, set on exactly the Axe, Mace, Polearm, Sword,
    // Staff, Fist Weapon, Dagger and Spear rows; 3.80.2's bag search
    // (FUN_141915910) does not match their names, nor a cloak's.
    ITEMSUBCLASS_FLAG_NO_SEARCH_NAME = 0x1,
    INVTYPE_CLOAK = 16,

    // CGContainer (bag) layout. First dword is the slot count —
    // verified at `Script_GetContainerNumSlots` (FUN_005D74A0): after
    // `(**(code **)(*piVar4 + 0x28))()` (= CGItem::GetContainer via
    // vtable slot 10), the function reads `*piVar4` (the first dword
    // of the returned container) and pushes it to Lua. Same layout as
    // 1.12 — this slot count is the value `GetContainerNumSlots`
    // returns.
    OFF_CONTAINER_NUM_SLOTS = 0x00,

    // CGItem instance-block layout. CGItem at +0x08 holds a pointer
    // to an "instance block" (the per-item data). Layout:
    //   +0x00  guid (uint64_t)
    //   +0x08  type (uint32_t)
    //   +0x0C  entry (uint32_t) — for items, this is the itemID
    //   +0x10  scaleX (float)
    //   +0x14  padding
    // Same offsets in 1.12 (CGItem layout predates the 1.12-vs-3.3.5
    // cut, so this structure didn't shift).
    OFF_ITEM_INSTANCE_BLOCK = 0x08,
    OFF_INSTANCE_BLOCK_GUID = 0x00,
    OFF_INSTANCE_BLOCK_ITEM_ID = 0x0C,

    // `ObjectMgr::Guid2HexString(uint32_t lo, uint32_t hi, char *buf)` —
    // inverse of `HexString2Guid`. Writes `"0xHHHHHHHHHHHHHHHH"`
    // (uppercase hex, 19 bytes including the null terminator) into
    // the caller-supplied buffer.
    FUN_GUID_TO_HEXSTRING = 0x0074D0D0,

    // Equipment-slot id range (Lua 1-based). 19 paperdoll slots.
    EQUIPMENT_SLOT_FIRST = 1,
    EQUIPMENT_SLOT_LAST = 19,

    // Registers a single global Lua function. CDECL (3.3.5 moved from
    // 1.12's __fastcall). Body: lua_pushcclosure(L, func, 0);
    // lua_pushstring(L, name); lua_insert(L, -2);
    // lua_settable(L, LUA_GLOBALSINDEX).
    FUN_FRAMESCRIPT_REGISTER_FUNCTION = 0x00817F90,

    // Global `lua_State *`. Engine populates this in
    // FrameScript_Initialize after constructing the state; all the
    // batch registrars and FrameScript_RegisterFunction read it
    // through this pointer.
    VAR_LUA_STATE = 0x00D3F78C,

    // FrameScript in-game Lua-state teardown — `void __cdecl(void)`.
    // `lua_close`s the state at VAR_LUA_STATE, nulls the pointer, and
    // frees the event table. Runs on `/reload` and `/logout` (from
    // GameUIInit `FUN_0052A980` and the logout/shutdown paths) BEFORE the
    // matching FrameScript_Initialize (`FUN_00819BB0`) builds the new
    // state — the two are separate functions in 3.3.5 (1.12 fused them).
    // Pre-hooked in DllMain to run `Game::RunReloadCleanups()` while the
    // old state is still valid.
    FUN_FRAMESCRIPT_SHUTDOWN = 0x0081A9A0,

    // Lua 5.1 C API — all __cdecl, all live in the 0x0084xxxx cluster.
    //
    // Heads up — addresses that LOOK adjacent are easy to swap and
    // we hit two of those bugs before noticing:
    //   * `lua_newthread` (0x0084DB90) writes type tag 8 (TTHREAD)
    //     and was originally misidentified as `lua_newtable`. Pushing
    //     a thread onto the stack and assigning it to `_G[name]` left
    //     a malformed Table object in scope and crashed the next
    //     `_G` rehash in `luaH_resize → numusearray`.
    //   * `lua_rawget`/`lua_rawset` at 0x0084E600/0x0084E970 vs
    //     `lua_gettable`/`lua_settable` at 0x0084E560/0x0084E8D0 —
    //     the metamethod-aware pair is at the lower addresses.
    LUA_GET_TOP       = 0x0084DBD0, // int  lua_gettop(L)
    LUA_SET_TOP       = 0x0084DBF0, // void lua_settop(L, idx)
    LUA_CREATE_TABLE  = 0x0084E6E0, // void lua_createtable(L, narr, nrec) — use this for new tables
    LUA_SET_TABLE     = 0x0084E8D0, // void lua_settable(L, idx) — metamethod-aware (see the rawset/settable note above)
    LUA_INSERT        = 0x0084DCC0, // void lua_insert(L, idx)
    LUA_REMOVE        = 0x0084DC50, // void lua_remove(L, idx)
    LUA_PUSH_VALUE    = 0x0084DE50, // void lua_pushvalue(L, idx)
    LUA_TYPE          = 0x0084DEB0, // int  lua_type(L, idx)
    LUA_TYPE_NAME     = 0x0084DED0, // const char *lua_typename(L, t)
    LUA_IS_C_FUNCTION = 0x0084DEF0, // int lua_iscfunction(L, idx)
    LUA_IS_NUMBER     = 0x0084DF20, // int  lua_isnumber(L, idx)
    LUA_IS_STRING     = 0x0084DF60, // int  lua_isstring(L, idx)
    LUA_TO_NUMBER     = 0x0084E030, // double lua_tonumber(L, idx)
    LUA_TO_INTEGER    = 0x0084E070, // int lua_tointeger(L, idx) — 0 for a non-number
    LUA_TO_LSTRING    = 0x0084E0E0, // const char *lua_tolstring(L, idx, len*)
    LUA_PUSH_NIL      = 0x0084E280, // void lua_pushnil(L)
    LUA_PUSH_NUMBER   = 0x0084E2A0, // void lua_pushnumber(L, double)
    LUA_PUSH_STRING   = 0x0084E350, // void lua_pushstring(L, const char *)
    LUA_PUSH_CCLOSURE = 0x0084E400, // void lua_pushcclosure(L, fn, nupvals)
    LUA_PUSH_BOOLEAN  = 0x0084E4D0, // void lua_pushboolean(L, int)
    LUA_GET_FIELD     = 0x0084E590, // void lua_getfield(L, idx, name) — atomic pushstring+gettable
    LUA_RAW_GET       = 0x0084E600, // void lua_rawget(L, idx)
    LUA_SET_FIELD     = 0x0084E900, // void lua_setfield(L, idx, name) — atomic pushstring+insert+settable
    LUA_RAW_SET       = 0x0084E970, // void lua_rawset(L, idx)
    LUAL_ERROR        = 0x0084F280, // int  luaL_error(L, fmt, ...) (cdecl, varargs)
    // lua_error: raises the value on top as it is, with no "file:line:" in
    // front (luaL_error 0x0084F280 ends by calling it; it calls luaG_errormsg
    // 0x00850830).
    LUA_ERROR         = 0x0084EF30, // int  lua_error(L)
    LUAL_ARG_ERROR    = 0x0084F8B0, // int  luaL_argerror(L, narg, extramsg) — "bad argument #n to 'f' (msg)"
    LUAL_CHECK_LSTRING = 0x0084F9F0, // const char *luaL_checklstring(L, narg, len*) — "string expected, got x"
    LUAL_CHECK_TYPE   = 0x0084F960, // void luaL_checktype(L, narg, t) — "<t> expected, got x"
    LUA_TO_USERDATA   = 0x0084E1C0, // void *lua_touserdata(L, idx) — returns NULL for non-userdata
    LUA_TO_BOOLEAN    = 0x0084E0B0, // int   lua_toboolean(L, idx) — returns 0 for nil/false/missing, 1 otherwise
    LUA_PCALL         = 0x0084EC50, // int   lua_pcall(L, nargs, nresults, errfunc) — protected call
    LUA_RAW_SETI      = 0x0084EA00, // void  lua_rawseti(L, idx, n) — t[n] = top, pops top
    LUA_RAW_GETI      = 0x0084E670, // void  lua_rawgeti(L, idx, n) — pushes t[n]; idx may be relative
    LUA_OBJLEN        = 0x0084E150, // size_t lua_objlen(L, idx) — #t of a table (no __len), a string's length
    // lua_pushlstring — binary-safe string push (keeps embedded NULs,
    // counts `len` explicitly). Derived from lua_pushstring (0x0084E350),
    // which computes strlen then tail-calls this with (L, s, len).
    LUA_PUSH_LSTRING  = 0x0084E300, // void lua_pushlstring(L, const char *s, size_t len)
    // lua_next — pops a key, pushes the next key+value pair (or nothing
    // and returns 0 at end of table).
    LUA_NEXT          = 0x0084EF50, // int  lua_next(L, idx)
    // lua_checkstack — grows the stack so `size` more pushes fit, and
    // raises the current C call's ceiling to match. A C function is
    // only guaranteed LUA_MINSTACK (20) free slots, so any call that
    // returns a caller-controlled number of values must call this
    // first. Identified by its `(top - base) / 16 + size > 0x800`
    // ceiling test (LUAI_MAXCSTACK is 2048 in this build) followed by
    // the `luaD_growstack` call at 0x00855CD0; sits immediately before
    // lua_xmove (0x0084DB10) / lua_newthread (0x0084DB90), matching
    // lapi.c's declaration order.
    LUA_CHECK_STACK   = 0x0084DAB0, // int  lua_checkstack(L, size) — 0 = can't grow
    // The decompiled client's lapi.c (`// OFFSET:` tags), checked against Wow.exe.
    LUA_GET_TABLE     = 0x0084E560, // void lua_gettable(L, idx) — metamethod-aware
    LUA_NEW_USERDATA  = 0x0084F0F0, // void *lua_newuserdata(L, size)
    LUA_GET_METATABLE = 0x0084E730, // int  lua_getmetatable(L, idx)
    LUA_SET_METATABLE = 0x0084EA90, // int  lua_setmetatable(L, idx)
    LUA_TO_POINTER    = 0x0084E210, // const void *lua_topointer(L, idx)
    // lua_getupvalue — pushes upvalue n of the function at funcindex and
    // returns its name ("" for a C function's); null, nothing pushed, past
    // the last. Pushing a tainted value taints the running code.
    LUA_GET_UPVALUE   = 0x0084F150, // const char *lua_getupvalue(L, funcindex, n)
    // Sets the taint of the value at idx (the TValue's word at +0x0C).
    // securecall (0x00816F30) gives each result the caller's taint with it.
    LUA_SET_VALUE_TAINT = 0x0084F0D0, // void lua_setvaluetaint(L, idx, const char *taint)
    LUA_REPLACE       = 0x0084DD70, // void lua_replace(L, idx) — pops the top into idx
    LUA_RAW_EQUAL     = 0x0084DF90, // int  lua_rawequal(L, idx1, idx2)
    LUA_CALL          = 0x0084EBF0, // void lua_call(L, nargs, nresults)
    LUAL_CHECK_ANY    = 0x0084F9C0, // void luaL_checkany(L, narg) — "value expected"
    LUAL_OPT_INTEGER  = 0x0084FBD0, // int  luaL_optinteger(L, narg, def)
    LUA_GET_STACK     = 0x0084FE40, // int  lua_getstack(L, level, lua_Debug *)
    LUA_GET_INFO      = 0x00850A90, // int  lua_getinfo(L, what, lua_Debug *)
    // This client has no lua_equal (0x0084DFE0, after lua_rawequal, is
    // lua_lessthan: it calls luaV_lessthan 0x008576F0 with no type test).
    // Game::Lua::Equal builds it as lapi.c does from these two:
    //   index2adr — static, L in ECX and the index in EAX; returns the
    //     TValue* in EAX (&luaO_nilobject for no value) and uses only EAX,
    //     ECX and EDX.
    //   luaV_equalval — `int __cdecl(L, const TValue *, const TValue *)`, for
    //     two values of the same type; runs `__eq`.
    FUN_LUA_INDEX2ADR = 0x0084D9C0,
    FUN_LUAV_EQUALVAL = 0x00857820,

    // Lua 5.1 `Table` fields in this client. Every field after `marked` sits 4
    // bytes later than stock 5.1 (and than wowdecomp's lobject.h): luaH_getnum
    // 0x0085C3A0 reads `sizearray` at +0x20 and `array` at +0x10, and
    // luaH_getstr 0x0085C430 indexes `node` (+0x14) with
    // `(1 << byte[+0x0B]) - 1`, so `lsizenode` is the byte at +0x0B. The
    // Table* of a table value is what lua_topointer returns.
    OFF_LUA_TABLE_LSIZENODE = 0x0B, // uint8: log2 of the hash part's size
    OFF_LUA_TABLE_SIZEARRAY = 0x20, // int: the array part's size

    // `FrameScript_FireOnUpdate` — engine's per-frame dispatcher that
    // fires every Lua-bound `OnUpdate` handler.
    // `__cdecl PaintScreen(param, rect, visible, float elapsedSec)`; body
    // is `CSimpleTop::OnLayerUpdate(elapsedSec)` + `OnLayerRender()`. We
    // hook to drive `C_Timer.*` dispatch and to record `elapsedSec` for
    // `GetTickTime`.
    FUN_FRAMESCRIPT_FIRE_ON_UPDATE = 0x00495810,

    // Player spell-knowledge bitmap pointer — single-deref global
    // holding the base of a dword bitmap with one bit per spellID.
    // Bit `spellID` is set iff the player has learned that spell from
    // ANY source: trained class abilities, racials, talent passives,
    // and profession recipes (the latter critically NOT covered by
    // the spellbook arrays at `DAT_00BE6D88` — that's why the engine's
    // own `IsSpellKnown` returns false for profession recipes).
    //
    // The bit is set unconditionally by `FUN_00542030` (the spell-
    // learner used by SMSG_LEARNED_SPELL / SMSG_INITIAL_SPELLS / etc.)
    // *before* any branch on spell category. The bounds-checked
    // reader at `FUN_0053C5B0` uses the same `bitmap[spellID >> 5]
    // & (1 << (spellID & 31))` pattern ClassicAPI's 1.12 port uses.
    //
    // Same shape modern WoW's `IsPlayerSpell` reads.
    VAR_PLAYER_SPELL_BITMAP = 0x00BE8DC4,

    // Max spellID bound — direct integer value (no deref). Used to
    // gate bitmap reads so we never index past the allocated dword
    // range. Verified at the reader `FUN_0053C5B0`:
    // `CMP EDX, dword ptr [0x00AD49DC]; JBE ok` — direct dword read,
    // so the address holds the value itself.
    VAR_MAX_SPELL_ID = 0x00AD49DC,

    // Dual-wield capability latch — the spellID of the spell that granted the
    // player dual wield, 0 when the player can't dual wield. The engine's
    // learn-spell processor (FUN_006E7B00) sets it when a learned spell's
    // Effect[0] is SPELL_EFFECT_DUAL_WIELD (40) — covering the trained 674
    // passive AND the shaman Enhancement talent with no spell-ID list — and
    // the remove-spell processor (FUN_006E71D0) zeroes it when that spell is
    // unlearned (talent reset / spec switch). Exactly mirrors the server's
    // capability flag, which flips on the same effect. The engine's own
    // accessor is FUN_006CEB00 (`return DAT_00C9EAC8 != 0`); we read the
    // global directly. Backs `CanDualWield()`.
    VAR_DUAL_WIELD_GRANT_SPELL_ID = 0x00C9EAC8,

    // Macro icon catalogues. The loader (FUN_00565840, "UIMacros.cpp") scans the
    // icon files and — via its three scan callbacks — splits them into TWO
    // pre-classified lists by basename prefix:
    //   list A (spell): FUN_00565550 appends Ability_* / Spell_* icons
    //   list B (item):  FUN_005655c0 appends INV_* icons
    // Each is `{ char **array, int count }`, both seeded with "INV_Misc_QuestionMark"
    // at index 0, then sorted + deduped. Entries are bare basenames; the native
    // GetMacroIconInfo prepends "Interface\\Icons\\". Loose (user-dropped) disk
    // icons are folded into these same two lists — there's no separate loose list.
    //   list A backs GetMacroIcons; verified in Script_GetNumMacroIcons
    //   (FUN_00566490) / Script_GetMacroIconInfo (FUN_00564e90).
    //   list B backs GetMacroItemIcons.
    // The loader builds both in one call, so checking list A's count is enough to
    // know both are loaded.
    VAR_MACRO_ICON_COUNT = 0x00BEAF94,
    VAR_MACRO_ICON_ARRAY = 0x00BEAF98,
    VAR_MACRO_ITEM_ICON_COUNT = 0x00BEAFA4,
    VAR_MACRO_ITEM_ICON_ARRAY = 0x00BEAFA8,
    FUN_LOAD_MACRO_ICONS = 0x00565840,

    // Gate function for `GameTooltip:SetSpellByID` — `bool __cdecl
    // (uint spellID, int isPet)`. Called from exactly one site:
    // `Script_GameTooltip_SetSpellByID` (FUN_00625B90) before
    // building the tooltip. The original implementation walks the
    // player+pet spellbook arrays via `FUN_0053B4E0` and an action-
    // bar fallback via `FUN_005D3560`; returns false for any spell
    // not in those displayable structures, which includes profession
    // recipes (their bit is set only in `VAR_PLAYER_SPELL_BITMAP`).
    //
    // Hooked unconditionally to `return spellID != 0` so tooltips
    // work for ANY valid spellID — matches modern WoW (5.4+) where
    // Blizzard removed the gate. The blast radius is minimal: the
    // function has a single xref. Tooltip builder (FUN_006238A0)
    // handles unknown spells gracefully — produces a static tooltip
    // from `Spell.dbc` with no player-specific state (cooldown,
    // charges, etc.) filled in.
    FUN_SET_SPELL_BY_ID_GATE = 0x0053B930,

    // GameTooltip frame-method walker — `void __cdecl(lua_State *L)`.
    // Called at Lua-table-init time for the GameTooltip frame type
    // with the method table on top of the stack. Body is just
    //   FUN_0049E540(L);                       // parent-class methods
    //   FUN_008167E0(L, 0x00AD2AE0, 0x45);     // tooltip methods
    // We hook it to append extra (name, func) entries via a second
    // call to `FUN_REGISTER_FRAME_METHODS` after the original
    // returns. Multiple calls accumulate into the same table — the
    // registrar is just a `for (i=0; i<n; i++) { push key/value;
    // lua_settable; }` loop with no init step.
    FUN_TOOLTIP_METHODS_WALKER = 0x0061B4A0,

    // Generic frame-method registrar — `void __cdecl(lua_State *L,
    // const MethodEntry *table, int count)`. Each MethodEntry is an
    // 8-byte (name_ptr, func_ptr) pair. Walks the table and does
    // `T[name] = func` for each, where T is the table currently on
    // the Lua stack (already set up by the caller — typically
    // `FUN_00816790` creates the table, calls a per-type walker
    // like `FUN_TOOLTIP_METHODS_WALKER` which calls this with the
    // type's static method table, then assigns the populated table
    // into the Lua registry).
    FUN_REGISTER_FRAME_METHODS = 0x008167E0,

    // CGTooltip content-state offsets — the engine stores the
    // current spell / item / unit directly on the tooltip frame
    // whenever a `Set*` method is called. The `Get*` script
    // functions read these same offsets:
    //   spellID at +0x364   (verified at FUN_0061F0F0's `piVar1[0xd9]`)
    //   itemID  at +0x360   (verified at FUN_0061EF10's `piVar1[0xd8]`)
    //   unit GUID at +0x328..+0x32C (verified at FUN_0061DAD0's
    //                                  `piVar2[0xca]`/`piVar2[0xcb]`)
    // `Has*` is just "field != 0" for spell/item, and "either GUID
    // half != 0" for unit. Reset to zero when the tooltip clears.
    OFF_TOOLTIP_ITEM_ID = 0x360,
    OFF_TOOLTIP_SPELL_ID = 0x364,
    OFF_TOOLTIP_UNIT_GUID_LO = 0x328,
    OFF_TOOLTIP_UNIT_GUID_HI = 0x32C,
    // GameObject GUID the tooltip is showing — written by
    // FUN_GAMETOOLTIP_BUILD_GAMEOBJECT, zeroed by the shared tooltip
    // clear (FUN_0061C620) alongside the unit/item/spell slots.
    OFF_TOOLTIP_GAMEOBJECT_GUID_LO = 0x330,
    OFF_TOOLTIP_GAMEOBJECT_GUID_HI = 0x334,

    // GameTooltip:GetItem — `int __cdecl(L)`. Returns 0 when
    // OFF_TOOLTIP_ITEM_ID is 0, else pushes name, link and returns 2.
    FUN_SCRIPT_TOOLTIP_GET_ITEM = 0x0061EF10,

    // CGGameTooltip script-name resolver — vtable slot at 0x00A24E2C,
    // `int __thiscall(this, const char *name, const char **argsTemplate)`
    // (2 stack args). Chains to the base-frame resolver (FUN_0048E680),
    // then maps OnTooltipSetDefaultAnchor … OnTooltipSetFrameStack to
    // their 8-byte {handler, context} slots at this+0x4D4..+0x51C.
    // Returns the slot address, or 0 for an unknown name.
    FUN_GAMETOOLTIP_SCRIPT_RESOLVER = 0x0061A280,

    // Tooltip script runner — `void __thiscall(frame, int *slot, int
    // nargs, int context)` (3 stack args). The engine fires every
    // OnTooltipSet* script through it as `(this, this+slotOff, 0, 0)`,
    // e.g. OnTooltipSetSpell at the end of FUN_006238A0.
    FUN_FRAME_RUN_SCRIPT = 0x0081A2C0,

    // GameObject tooltip builder — `void __thiscall(this, const uint64
    // *guid)` (1 stack arg). The single funnel for gameobject tooltips:
    // world mouseover (FUN_0051F790) and the cache-arrival refresh
    // (FUN_0061DCE0). Stores the GUID at OFF_TOOLTIP_GAMEOBJECT_GUID_*,
    // then shows the tooltip; bails out (hides, GUID left zero) when
    // the object isn't in the object manager.
    FUN_GAMETOOLTIP_BUILD_GAMEOBJECT = 0x00626720,

    // GameTooltip:SetUnitAura / SetUnitBuff / SetUnitDebuff (Script 0x00626240 /
    // 0x006262C0 / 0x00626350) resolve self with CGTooltip's script type
    // (VAR_TOOLTIP_OBJECT_TYPE), read the unit and the aura into a
    // ScriptAuraInfo {WOWGUID unit, int index, const char *name, const char
    // *rank, uint8 filter (AURA_FILTER_* bits)}, then run
    // FUN_TOOLTIP_SET_UNIT_AURA: `int __cdecl(CGTooltip *)` with the info in
    // EAX, 0. It finds the aura with CGUnit_C::GetSortedAuraSlot
    // (FUN_CGUNIT_GET_SORTED_AURA_SLOT, `uint __thiscall(unit, int index (0
    // based), const char *name, const char *rank, uint filter)`, ret 0x10,
    // 0xFFFFFFFF for none: the index-th aura of the filter's polarity the buff
    // frame shows, in its sorted order), and fills and shows the tooltip.
    VAR_TOOLTIP_OBJECT_TYPE = 0x00C5CF4C,
    FUN_TOOLTIP_SET_UNIT_AURA = 0x00625F00,
    // CGTooltip::SetItem — `int __thiscall(tooltip, int itemID, const WOWGUID
    // *requester, const WOWGUID *itemGuid, BOOL nameOnly, BOOL compare, BOOL
    // useLinkInfo, BOOL append, WOWGUID owner, BOOL socketPreview, FILE
    // *stream, BOOL hideCharges, const ItemLinkInfo *link, int minimumLevel,
    // BOOL skipLock, BOOL skipSellPrice)`, ret 0x40: fills and shows the item
    // tooltip (the item copy when itemGuid names a loaded one; "Retrieving
    // item information" until an uncached item arrives, then again), and
    // returns whether it needs updates (cooldown, durability, lock), which
    // SetBagItem returns as hasCooldown. Script SetAction (0x00631000) calls
    // it for an item action: by ID with everything 0, or for the carried copy
    // with its GUID as requester and itemGuid, and, when the copy's cooldown
    // runs, useLinkInfo 1 after clearing the tooltip's ItemLinkInfo
    // (FUN_ITEM_LINK_INFO_CLEAR, `__thiscall(info)`) and setting its
    // remaining cooldown (ms) and the copy's charges left. The other copy
    // fields SetItem reads from the item itself.
    FUN_TOOLTIP_SET_ITEM = 0x006277F0,
    // CGTooltip::SetSpell — `int __thiscall(tooltip, int spellID, BOOL brief,
    // uint cooldown, BOOL isPet, BOOL showRank, BOOL isInspect, BOOL useRank,
    // const TalentRec *talent, CGTalentGroup_C *talentGroup, BOOL append,
    // BOOL usePreview, int spellRank, int rank, int maxRank, BOOL showLearn)`,
    // ret 0x3C: fills and shows the spell tooltip, `cooldown` the ms left to
    // show, and returns 1 when it added a line that changes over time (the
    // cooldown left). Script SetSpellByID (0x00625B90) calls it with
    // everything past showRank 0, spellRank and rank -1. With `append` it
    // does not clear first, leaves the tooltip's spell (OFF_TOOLTIP_SPELL_ID)
    // as it was, and keeps the tooltip shown when no spell has the ID; the
    // talent tooltip (0x00626E20) appends the next rank that way.
    FUN_TOOLTIP_SET_SPELL = 0x006238A0,
    FUN_ITEM_LINK_INFO_CLEAR = 0x0050F590,
    OFF_TOOLTIP_ITEM_LINK_INFO = 0x3E8,
    OFF_ITEM_LINK_INFO_COOLDOWN = 0x94,
    OFF_ITEM_LINK_INFO_SPELL_CHARGES = 0xB8,
    FUN_CGUNIT_GET_SORTED_AURA_SLOT = 0x0072C9B0,
    AURA_FILTER_HELPFUL = 0x01,
    AURA_FILTER_HARMFUL = 0x02,
    VTBL_SCRIPTOBJECT_GET_NAME = 0x04, // `const char *__thiscall(object)`, null when unnamed

    // CGGameObject_C name getter — `const char *__thiscall(this)` (no
    // stack args). Returns the GameObjectStats cache record's name, or ""
    // until that record has loaded. The builder uses it for the tooltip
    // title line.
    FUN_GAMEOBJECT_GET_NAME = 0x0070CDF0,
    // Entry (template) ID in the object's descriptor block (`[obj+0x08]`):
    // OBJECT_FIELD_ENTRY, read by the builder as its quest-lookup key.
    OFF_OBJECT_DESCRIPTORS = 0x08,
    OFF_DESCRIPTOR_ENTRY = 0x0C,

    // Talent system — TabInfo lookup. The engine stores three
    // separate `TabInfo *` arrays for (player / pet / inspect) and
    // picks between them in `FUN_005C5C60` based on isInspect/isPet
    // flags:
    //   (isInspect=0, isPet=0) → player tabs   (count C2101C / arr C21020)
    //   (isInspect=0, isPet=1) → pet tabs      (count C21028 / arr C2102C)
    //   (isInspect=1, isPet=0) → inspect tabs  (count C21130 / arr C21134)
    //   any other combo        → returns 0
    // We call the engine helper directly rather than re-implementing
    // the three-way switch — fewer addresses to maintain.
    //
    // Signature: `TabInfo *__cdecl(uint32_t tabIndex0Based, int isInspect, int isPet)`.
    // Returns the TabInfo pointer or NULL for out-of-range / mismatched
    // flag combo.
    //
    // TabInfo struct layout (this build):
    //   +0x04  numTalents (uint32)
    //   +0x08  talent entries pointer (TalentEntry*, stride 0x5C)
    //
    // TalentEntry struct layout (stride 0x5C = 92 bytes):
    //   +0x00  talentID (TalentDBC primary key)
    //   +0x08  tier (0-based; +1 for the Lua return)
    //   +0x0C  column (0-based; +1 for the Lua return)
    //   +0x10  SpellRank[9]   — 9 spellIDs, one per rank slot.
    //                          Slot 0 = rank 1, slot N = rank N+1.
    //                          Zero past max-rank for the talent.
    //
    // All struct offsets verified at `Script_GetTalentInfo`
    // (FUN_005C7800) — see the `puVar8[N]` index pattern:
    //   puVar8[0]    = talentID
    //   puVar8[2..3] = tier, column
    //   puVar8[4..12]= SpellRank[9]
    FUN_TALENT_TAB_INFO_LOOKUP = 0x005C5C60,
    OFF_TABINFO_NUM_TALENTS = 0x04,
    OFF_TABINFO_TALENT_ARRAY = 0x08,
    OFF_TALENT_DBC_ID = 0x00,
    OFF_TALENT_SPELL_RANK = 0x10,
    TALENT_ENTRY_STRIDE = 0x5C,
    TALENT_MAX_RANKS = 9,

    // Engine's `Script_GetTalentInfo` Lua C function. We call it from
    // `GetTalentSpellID` to derive the player's currentRank without
    // having to maintain our own per-talent rank state — its 5th
    // return is `currentRank`, populated from `puVar2[7]` after the
    // function's internal `FUN_005C77B0` lookup. The engine errors
    // (lua_error) on out-of-range tab/talent indices or pre-login
    // state, so callers must pre-validate before invoking.
    //
    // Signature: `int __cdecl Script_GetTalentInfo(lua_State *L)`.
    // Returns the number of Lua values pushed (10 in 3.3.5 — vs
    // 8 in 1.12). The 5th return is at stack index `-(n-4)`.
    FUN_SCRIPT_GET_TALENT_INFO = 0x005C7800,

    // Engine game-time struct. Populated from `SMSG_LOGIN_VERIFY_WORLD`
    // / `SMSG_LOGIN_SETTIMESPEED` and stepped forward every minute by
    // the engine's time keeper. The wire protocol carries minute
    // granularity only — no seconds field — so any addon-facing
    // "current time" needs `GetTickCount`-based interpolation between
    // minute boundaries.
    //
    // Layout (same shape as 1.12, verified at `Script_GetGameTime`
    // (FUN_00608230) which reads minute/hour, and the calendar getter
    // FUN_005B8160 which reads weekday/day/month/year with the
    // `+1` / `+2000` normalizations baked in):
    //   +0x00  minute       (0..59)
    //   +0x04  hour         (0..23)
    //   +0x08  weekday      (0..6, 0=Sunday)
    //   +0x0C  day-of-month (0-based; engine `+1`s before exposing to Lua)
    //   +0x10  month        (0-based; engine `+1`s)
    //   +0x14  year         (stored as `year - 2000`, e.g. 8 = 2008)
    //
    // Pre-login the struct is BSS-zero; we use `year == 0` as the
    // "uninitialized" sentinel.
    VAR_GAMETIME_STRUCT = 0x00D37F98,
    OFF_GAMETIME_MINUTE = 0x00,
    OFF_GAMETIME_HOUR = 0x04,
    OFF_GAMETIME_DAY = 0x0C,
    OFF_GAMETIME_MONTH = 0x10,
    OFF_GAMETIME_YEAR = 0x14,

    // Next daily-reset epoch (`time_t`-shaped Unix timestamp) — the
    // engine's own daily-reset clock, populated by the server-broadcast
    // calendar packet. Verified at `Script_GetQuestResetTime`
    // (FUN_005E6DE0), whose entire body is:
    //   `time_t now = _time32(NULL);
    //    if (DAT_00C23AF8 && DAT_00C23AF8 <= now) FUN_005E6940(1);
    //    push (DAT_00C23AEC - now);`
    // So `DAT_00C23AEC - time(NULL)` is "seconds until daily reset" —
    // respects whatever schedule the server actually uses (3am
    // Pacific on retail; arbitrary on private servers).
    //
    // Zero before the server broadcasts the reset schedule
    // (pre-login or early in the session); we treat that as "unknown"
    // and return nil.
    VAR_NEXT_DAILY_RESET_EPOCH = 0x00C23AEC,

    // Aura array on CGUnit. Unlike 1.12, 3.3.5 stores per-unit auras
    // directly on the CGUnit object (NOT in the updatefields descriptor),
    // with per-aura duration/expiration/caster broadcast for *all* units
    // — no player-buff-table side channel needed.
    //
    // Layout discovered in `Script_UnitAura`'s call chain
    // (FUN_006147c0 → FUN_0072c9b0 + FUN_00556e10). The array has two
    // storage modes depending on the sentinel at `+0xdd0`:
    //
    //   if unit[+0xdd0] != 0xFFFFFFFF:
    //       count = unit[+0xdd0]
    //       base  = unit + 0xc50           // inline storage
    //   else:
    //       count = unit[+0xc54]
    //       base  = *(unit + 0xc58)        // external buffer pointer
    //
    // Stride 0x18 (24 bytes). Each entry:
    //   +0x00  caster GUID low  (u32)
    //   +0x04  caster GUID high (u32)
    //   +0x08  spellID          (u32)  — 0 = empty slot
    //   +0x0C  flag byte        (u8)   — bit 7 = "is helpful" (set = HELPFUL)
    //   +0x0E  stack count      (u8)   — engine pushes verbatim (1 = 1 stack)
    //   +0x10  duration ms      (u32)  — *0.001 for seconds, 0 = infinite
    //   +0x14  expiration ms    (u32)  — engine ms, *0.001 = GetTime() epoch
    //
    // Stack/duration/expiration field offsets verified at FUN_006147c0
    // `puVar7+0xe`, `puVar7[4]`, `puVar7[5]`. The aura entry pointer
    // (puVar7) is the same one whose head is read by FUN_0060b420 to
    // resolve caster-GUID → unit token, so caster GUID lives at +0x00.
    OFF_CGUNIT_AURA_INLINE_COUNT       = 0xDD0,
    OFF_CGUNIT_AURA_INLINE_BASE        = 0xC50,
    OFF_CGUNIT_AURA_OVERFLOW_COUNT     = 0xC54,
    OFF_CGUNIT_AURA_OVERFLOW_BASE_PTR  = 0xC58,
    AURA_ENTRY_STRIDE                  = 0x18,

    OFF_AURA_CASTER_GUID_LO            = 0x00,
    OFF_AURA_CASTER_GUID_HI            = 0x04,
    OFF_AURA_SPELL_ID                  = 0x08,
    OFF_AURA_FLAGS                     = 0x0C,
    OFF_AURA_STACKS                    = 0x0E,
    OFF_AURA_DURATION_MS               = 0x10,
    OFF_AURA_EXPIRATION_MS             = 0x14,

    // Flag byte at OFF_AURA_FLAGS. Bit 7 is the engine's
    // `AFLAG_NEGATIVE` — set means HARMFUL, clear means HELPFUL.
    // (Matches 3.3.5 TrinityCore's `AuraFlags` enum:
    //  AFLAG_EFF_INDEX_0=0x01, _1=0x02, _2=0x04, _CASTER=0x08,
    //  _POSITIVE=0x10, _DURATION=0x20, _AMOUNT=0x40, _NEGATIVE=0x80.)
    // The engine's UnitAura test is `~(byte >> 7) & 1` — a "not
    // harmful" probe, not a "helpful" probe — so callers reading
    // this directly must invert.
    AURA_FLAG_HARMFUL                  = 0x80,
    // The engine's AURA_FLAG_CANCELABLE (TrinityCore's AFLAG_POSITIVE). The
    // UnitAura CANCELABLE / NOT_CANCELABLE filters test it alone
    // (CGUnit_C::GetSortedAuraSlot, 0x0072C9B0); with SPELL_ATTR_EX_CHANNELED
    // it is also the test for whether the player may cancel their own aura
    // (Script_CancelUnitBuff, 0x00804220: `(flags & 0x10) || (AttributesEx & 0x4)`).
    AURA_FLAG_CANCELABLE               = 0x10,

    // Bits 0..2 of the flag byte indicate which spell-effect indexes
    // this aura applies to (one bit per effect). An entry is considered
    // "live" by the engine's slot-table rebuild only when at least one
    // of these is set — a stale slot waiting for cleanup has bits 0..2
    // all clear. Engine check: `*(byte *)(entry + 0xC) & 7 != 0`.
    AURA_FLAG_EFF_INDEX_MASK           = 0x07,

    // CGUnit_C::OnAuraUpdate — `void __thiscall(unit, CDataStore *msg, bool
    // updateAll)`, ret 8: SMSG_AURA_UPDATE / SMSG_AURA_UPDATE_ALL for a unit
    // (Packet_AuraUpdate 0x007300A0 is its one caller), the only writer of the
    // aura entries: every slot the packet names is unpacked in place (all
    // cleared first for updateAll), then the engine's added / removed / dose /
    // refresh handling runs. aura/Update.cpp owns its hook.
    FUN_CGUNIT_ON_AURA_UPDATE          = 0x0072F5D0,

    // `IsAuraStealable` — `__cdecl(targetUnit, auraEntry, spellRecord)`
    // -> bool. The engine's own predicate for whether a helpful aura
    // on `targetUnit` can be stolen by the local player (Spellsteal &
    // friends). Called inline from `Script_UnitAura` at
    // FUN_006147c0 — same logic, same dispel-mask global at
    // `VAR_PLAYER_STEALABLE_DISPEL_MASK`. Returns false for self
    // auras, non-magic dispel types, hostile/friendly mismatches,
    // and when the local player has no steal ability (mask == 0).
    //
    // 3.3.5 has Spellsteal (mage 30) so this is a real condition,
    // not always-false like in 1.12 (where it was added later).
    FUN_AURA_IS_STEALABLE              = 0x0053D680,

    // CGSpellBook::IsAuraCaster — `BOOL __cdecl(uint32 guidLo, uint32 guidHi,
    // const uint32 *casterGuid)`: true when the caster is `guid`, or is a unit
    // whose charm-or-summon GUID or charmer-or-creator GUID is `guid`. With
    // the local player's GUID it is UnitAura's PLAYER filter.
    FUN_SPELLBOOK_IS_AURA_CASTER       = 0x0053BD70,
    // CGSpellBook::FindRaidBuff — `int __cdecl(int spellID)`: the player (or
    // their pet) knows the spell, and it is a raid-filter buff (not
    // self-targeted, not an area aura, not SPELL_ATTR3_HIDE_IN_RAID_FILTER).
    // UnitAura's RAID filter for a helpful aura.
    FUN_SPELLBOOK_FIND_RAID_BUFF       = 0x0053D8A0,
    // CGSpellBook::FindRaidDispel — `int __cdecl(int dispelType)`: the player
    // can dispel that SpellDispelType. UnitAura's RAID filter for a harmful
    // aura.
    FUN_SPELLBOOK_FIND_RAID_DISPEL     = 0x0053BDF0,

    // GUID → single unit-token resolver. `__cdecl(uint *guidPair)` → "player" |
    // "target" | "partyN" | "raidN" | "pet" | "partypetN" | "raidpetN" |
    // "arenaN" | "vehicle" | "focus" | "mouseover" | "npc" | NULL (no live token
    // maps to the GUID). Writes party/raid/arena formats into a shared static
    // buffer at 0x00C25B7C — caller must consume (e.g. push to Lua, which copies
    // into the Lua heap) before the next call. Wrapped by Unit::GuidToToken.
    // Used for aura casters (matching the engine's own UnitAura) and as
    // UnitTokenFromGUID's "mouseover" fallback. NOTE: this resolver is NOT the
    // one client mods hook to inject custom tokens — see FUN_GUID_TO_UNIT_KEYWORDS.
    FUN_GUID_TO_UNIT_TOKEN             = 0x0060B420,

    // GUID → all current unit-token keywords. `__cdecl(const uint *guidPair,
    // int *outCount) -> char **tokens` (NULL if the local player isn't in
    // world). Fills a shared static buffer (0x00AD2780) with every token naming
    // the GUID right now — "player", "pet", "partyN", "raidN", "arenaN",
    // "bossN", "target", "focus", "npc" (no "mouseover") — and sets *outCount.
    // This is the engine's own chokepoint for naming a unit when it dispatches
    // UNIT_* events (FUN_0060BF10 fires each event once per keyword), so the
    // tokens Unit::TokenEvents adds by hooking it ("nameplateN", the soft
    // tokens) appear here too. Wrapped by Unit::GuidToTokens. Consume the
    // strings before the next engine call.
    FUN_GUID_TO_UNIT_KEYWORDS          = 0x0060BB70,

    // Script_SendUnitSignal — `void __cdecl(const uint64 *guid, int eventID)`.
    // Fires `eventID` once per FUN_GUID_TO_UNIT_KEYWORDS token naming the GUID,
    // with that token as arg1 (FrameScript_SignalEvent(eventID, "%s", token)).
    // How the engine fires its UNIT_* events; a reserved custom event ID works
    // the same.
    FUN_SCRIPT_SEND_UNIT_SIGNAL        = 0x0060BF10,

    // Spell.dbc record-copy helper. `__thiscall(this, id, *out)` →
    // copies the 680-byte (0x2A8) record into *out, returns 1 on hit
    // / 0 on miss. `this` = `VAR_SPELL_DBC_DESC`; descriptor layout
    // (relative to `this`):
    //   +0x0C = max id (alias of existing VAR_MAX_SPELL_ID = 0xAD49DC)
    //   +0x10 = min id
    //   +0x20 = pointer to `int *records[]` array
    // The engine routes through a locale-aware copy path
    // (FUN_004CFBB0) when DAT_00C5DEA0 is set — either branch leaves
    // the OUTPUT BUFFER fields at the same offsets, so callers
    // unconditionally read out at OFF_SPELL_*.
    FUN_DBC_COPY_RECORD                = 0x004CFD20,
    VAR_SPELL_DBC_DESC                 = 0x00AD49D0,
    SPELL_DBC_RECORD_SIZE              = 0x2A8,

    // Pointer-returning DBC lookup. `__thiscall(this, id)` →
    // `records[id - min]` or 0 if out of range. The "anchor" `this`
    // points to the records-array field directly (NOT the descriptor
    // base) — relative offsets are:
    //   *(this - 0xC) = max id
    //   *(this - 0x8) = min id
    //   *(this + 0x8) = records-array base
    FUN_DBC_GET_RECORD_PTR             = 0x0065C290,
    VAR_SPELLDISPEL_DBC_ANCHOR         = 0x00AD4814,
    VAR_SPELLICON_DBC_ANCHOR           = 0x00AD48A4,

    // Spell.dbc record field offsets within the buffer that
    // FUN_DBC_COPY_RECORD populates. Verified at FUN_006147c0 — see
    // the Ghidra-decoded local frame layout in that function:
    //   local_2c0  (record + 0x008) = dispel type ID
    //   local_b4   (record + 0x214) = SpellIcon.dbc ID
    //   local_a8   (record + 0x220) = locale-resolved spell name
    //   local_a4   (record + 0x224) = locale-resolved rank text
    OFF_SPELL_DISPEL_TYPE_ID           = 0x008,
    OFF_SPELL_ICON_DBC_ID              = 0x214,
    OFF_SPELL_NAME                     = 0x220,
    OFF_SPELL_RANK                     = 0x224,

    // SpellDispelType.dbc record fields. `+0x0C` is the engine's
    // "has name" sentinel — when zero, the engine treats the row as
    // having no displayable name.
    OFF_SPELLDISPEL_HAS_NAME           = 0x0C,
    OFF_SPELLDISPEL_NAME               = 0x10,

    // SpellIcon.dbc record field — single string pointer. In 3.3.5
    // this is the FULL texture path (e.g. "Interface\\Icons\\Spell_Holy_Renew"),
    // not just the basename — the engine's UnitAura pushes it
    // verbatim and modern callers consume it as-is.
    OFF_SPELLICON_PATH                 = 0x04,

    // Spellbook name → spellID resolver. `int __cdecl(const char *name,
    // int *outBookType)`. Looks `name` up in the engine's spellbook name index
    // (`DAT_00be8e64`) and returns the matching spellID, writing the book (0 =
    // player, 1 = pet) to `*outBookType`. Honors a trailing "(subtext)" as a
    // rank selector ("Fireball(Rank 4)"); with no subtext, returns the highest
    // known rank. Returns 0 for a name the player's/pet's spellbook doesn't
    // contain — the same spellbook scoping the native GetSpellTexture/GetSpellInfo
    // name path uses. Verified via Script_GetSpellTexture (FUN_00540d70 →
    // resolver FUN_00540670 → FUN_00540200 → FUN_0053f5e0). The '(' split and
    // leading '!' strip are done inside this function, so callers pass the raw
    // identifier string.
    FUN_SPELL_NAME_TO_ID               = 0x00540200,

    // GetSpellIdBySlot — `int __cdecl(int slot, BOOL petSpell)`: the spellID
    // in a 0-based spellbook slot, or 0 out of range (player slots stop at the
    // known count, pet slots at SPELLBOOK_MAX_SLOTS). GetSlotFromLua
    // (0x00540670) rejects a slot at or past SPELLBOOK_MAX_SLOTS with
    // "%s(): Invalid spell slot"; for a bookType it takes "pet" (any case) as
    // the pet book and anything else as the player's.
    FUN_GET_SPELL_ID_BY_SLOT           = 0x0053B4A0,
    SPELLBOOK_MAX_SLOTS                = 0x400,

    // Spell.dbc cooldown columns in the FUN_DBC_COPY_RECORD buffer (file
    // fields 29, 30 and 206; checked against Spell.dbc: Blink 1953 has
    // category recovery 15000 and start recovery 1500, Shield Wall 871 has
    // recovery 300000).
    OFF_SPELL_RECOVERY_TIME            = 0x074,
    OFF_SPELL_CATEGORY_RECOVERY_TIME   = 0x078,
    OFF_SPELL_START_RECOVERY_TIME      = 0x238,

    // Additional Spell.dbc record fields within the FUN_DBC_COPY_RECORD output
    // buffer (the same buffer OFF_SPELL_NAME / OFF_SPELL_ICON_DBC_ID target),
    // used to assemble C_Spell.GetSpellInfo. Verified against the native
    // Script_GetSpellInfo (FUN_00540a30) and the cost/casttime/range helpers it
    // calls (FUN_008012f0 / FUN_007ff180 / FUN_007ff480):
    //   +0x18  AttributesEx2  (bit 0x800 = SPELL_ATTR_EX2_HEALTH_FUNNEL)
    //   +0x70  CastingTimeIndex → SpellCastTimes.dbc
    //   +0xA4  powerType (0 = mana, 1 = rage, 2 = focus, 3 = energy, -2 = health, …)
    OFF_SPELL_ATTRIBUTES_EX2           = 0x18,
    OFF_SPELL_CASTING_TIME_INDEX       = 0x70,
    OFF_SPELL_POWER_TYPE               = 0xA4,
    SPELL_ATTR_EX2_HEALTH_FUNNEL       = 0x800,
    // SPELL_ATTR2_ALLOW_DEAD_TARGET: the spell may be cast at a dead unit
    // (Raise Ally, 61999, in a live 3.3.5.12340 Spell.dbc).
    SPELL_ATTR_EX2_ALLOW_DEAD_TARGET   = 0x1,
    // PowerCostPercentage (cost as a % of the caster's base mana) — the field
    // that makes most WotLK caster spells' flat ManaCost 0. Surfaced by
    // C_Spell.GetSpellPowerCost as `costPercent`.
    OFF_SPELL_POWER_COST_PERCENT       = 0x230,

    // Locale-resolved description text (char*) in the copied Spell.dbc record —
    // the raw "$s1"-tokenized string. Sits right after name (+0x220) and rank
    // (+0x224), verified at the description block of the spell tooltip builder
    // (FUN_006238A0 reads `local_264` = record+0x228 and hands the record to the
    // formatter below when it's non-empty).
    OFF_SPELL_DESCRIPTION              = 0x228,

    // Spell text formatter — `void __cdecl(record, char *out, uint outSize,
    // int isPet, float scale, const char *varsOverride, int useTooltipText,
    // int p8, int p9)`. Expands the "$"-macro tokens ($s1 / $d / $o1 /
    // conditionals / SpellDescriptionVariables at record+0x2A0) into final
    // display text: formats the record's ToolTip text when `useTooltipText`
    // is non-zero and it's non-empty, else the Description (+0x228). The
    // tooltip builder calls it `(record, buf, 0x800, isPet, scale, 0, 0, 1, 0)`
    // — C_Spell.GetSpellDescription mirrors that call with no pet context.
    FUN_SPELL_FORMAT_TEXT              = 0x0057ABC0,

    // Spell intent classifier — `int __cdecl(record)` on the
    // FUN_DBC_COPY_RECORD output buffer. Returns 2 (harmful) when the record's
    // Targets cast-flags dword (+0x40) carries TARGET_FLAG_UNIT_ENEMY (0x80)
    // or any effect's implicit target is a hostile-target type; 1 (helpful)
    // for TARGET_FLAG_UNIT_ALLY (0x100), friendly implicit targets, or a
    // self-targeted non-dummy aura; 0 when neither. This is the primitive the
    // native spellbook-slot scripts call — IsHarmfulSpell (FUN_005418F0)
    // tests `== 2`, IsHelpfulSpell (FUN_00541800) tests `== 1` — reused by
    // C_Spell.IsSpellHarmful / IsSpellHelpful with a spellID front door.
    FUN_SPELL_CLASSIFY_INTENT          = 0x007FE1B0,

    // Spell.dbc per-effect arrays (int32[3] each) in the copied record,
    // walked by C_Spell.IsSelfBuff. Effect verified at FUN_0053D580 (feeds
    // +0x11C/+0x120/+0x124 through a per-effect predicate); the implicit-
    // target pair verified inside the classifier (TargetA[i] read as
    // `puVar1[-3]` relative to the TargetB cursor at +0x164).
    OFF_SPELL_EFFECT                     = 0x11C,
    // Reagent[8] and ReagentCount[8], as Script_IsConsumableItem reads them.
    OFF_SPELL_REAGENT                    = 0x0D0,
    OFF_SPELL_REAGENT_COUNT              = 0x0F0,
    SPELL_REAGENT_SLOTS                  = 8,
    OFF_SPELL_EFFECT_IMPLICIT_TARGET_A   = 0x158,
    OFF_SPELL_EFFECT_IMPLICIT_TARGET_B   = 0x164,
    // Per-effect EffectRadiusIndex (int32[3], SpellRadius.dbc; 0 = no area).
    // Checked against a live 3.3.5.12340 Spell.dbc: Arcane Explosion (1449)
    // 13, Battle Shout (6673) 10/10, Renew / Defensive Stance 0.
    OFF_SPELL_EFFECT_RADIUS_INDEX        = 0x170,
    SPELL_EFFECT_APPLY_AURA              = 6,
    SPELL_TARGET_UNIT_CASTER             = 1,
    // Per-effect SpellAuraName (int32[3]) — which SPELL_AURA_* an
    // APPLY_AURA-type effect applies. Directly confirmed against a live
    // 3.3.5.12340 Spell.dbc: Defensive Stance's Effect[0]=6 (APPLY_AURA)
    // pairs with EffectApplyAuraName[0]=36 (SPELL_AURA_MOD_SHAPESHIFT) at
    // this offset; Find Herbs / Track Humanoids / etc. show 44/45
    // (TRACK_CREATURES/TRACK_RESOURCES) here — see the spot-check note above
    // `SPELL_AURA_TRACK_CREATURES`.
    OFF_SPELL_EFFECT_APPLY_AURA_NAME     = 0x17C,

    // Base Attributes / AttributesEx. Verified via decompile of FUN_00540a30
    // (the engine function behind `C_Spell.GetSpellInfo`, which already reads
    // AttributesEx2 one dword later at this same offset): the byte at this
    // buffer offset gates a rank-text lookup the same way `Attributes & 2`
    // would. Directly confirmed against a live 3.3.5.12340 Spell.dbc (field 4
    // = Attributes, field 5 = AttributesEx, at their expected byte offsets)
    // — see the spot-check note above `SPELL_AURA_TRACK_CREATURES`.
    OFF_SPELL_RECORD_ATTRIBUTES        = 0x010,
    OFF_SPELL_RECORD_ATTRIBUTES_EX     = 0x014,
    // Attributes bit 7 — "hidden from the spellbook, the aura-icon list, and
    // partially the combat log, client-side only" (wowdev.wiki naming:
    // SPELL_ATTR0_DO_NOT_DISPLAY_SPELLBOOK_AURA_ICON_COMBAT_LOG). Stable
    // across 1.12→3.3.5; ClassicAPI's aura module checks the same bit at its
    // own (differently-offset) Attributes field for the same purpose.
    SPELL_ATTR_HIDDEN_CLIENTSIDE       = 0x80,
    // AttributesEx bit 28 — suppresses the aura-icon specifically (a spell
    // can still show in the spellbook/log). ClassicAPI's 1.12 aura module
    // checks the same bit for the same purpose.
    SPELL_ATTR_EX_NO_AURA_ICON         = 0x10000000,
    // AttributesEx bit 2 — SPELL_ATTR1_IS_CHANNELLED. See AURA_FLAG_CANCELABLE.
    SPELL_ATTR_EX_CHANNELED            = 0x00000004,

    // SpellAuraName values the client tracks as "system" auras with no
    // buff-frame icon: secondary-skill tracking (Find Herbs, Track
    // Humanoids, ...) and the "stalked" marker (Hunter's Mark's
    // reveal-to-caster component). A spell whose every populated effect
    // applies one of these (and isn't otherwise excluded via the
    // HIDDEN_CLIENTSIDE / NO_AURA_ICON attributes above) is treated as a
    // hidden aura by `Aura::Data::IsVisibleSlot`. Values verified stable
    // 1.12→3.3.5 — ClassicAPI's aura module excludes the same three IDs for
    // the same purpose.
    //
    // All of the above (OFF_SPELL_RECORD_ATTRIBUTES/_EX,
    // OFF_SPELL_EFFECT_APPLY_AURA_NAME, and both attribute bits) were
    // spot-checked against a live 3.3.5.12340 Spell.dbc: Defensive Stance
    // (71) has Attributes=0x29050010 (HIDDEN_CLIENTSIDE clear) but
    // AttributesEx=0x10000400 (NO_AURA_ICON set) with its sole effect
    // Effect[0]=6 (APPLY_AURA), EffectApplyAuraName[0]=36
    // (SPELL_AURA_MOD_SHAPESHIFT — not one of the three below, so it's the
    // NO_AURA_ICON bit doing the work here); Find Herbs (2383), Find
    // Minerals (2580), Find Treasure (2481), Track Beasts (1494), and Track
    // Humanoids (5225) all have AttributesEx & 0x10000000 set AND
    // EffectApplyAuraName containing 44 or 45. Six ordinary buffs (Battle
    // Shout 6673, Power Word: Fortitude 1243, Rejuvenation 774, Thorns 467,
    // Mark of the Wild 1126, Arcane Intellect 1459) all have neither
    // attribute bit set, confirming no false-positive exclusions.
    SPELL_AURA_TRACK_CREATURES         = 44,
    SPELL_AURA_TRACK_RESOURCES         = 45,
    SPELL_AURA_MOD_STALKED             = 151,

    // Spell power-cost calculators, both `int __cdecl(record, casterObj)` taking
    // the copied Spell.dbc record and a CGUnit. These resolve the true cost for
    // a given caster (base + per-skill scaling + %-of-base-mana + talent/aura
    // mods) — the same pair the native Script_GetSpellInfo uses:
    //   FUN_008012f0  upfront cost      → C_Spell.GetSpellPowerCost `cost`
    //   FUN_007ff100  per-second cost   → `costPerSec` (mana-per-second channels)
    // Both return a raw value that still needs the power display divisor applied
    // (rage / runic power are stored x10). Return 0 for a null caster (well,
    // FUN_008012f0 returns -1 — callers must pass a valid CGUnit).
    FUN_SPELL_POWER_COST               = 0x008012F0,
    FUN_SPELL_COST_PER_SEC             = 0x007FF100,

    // The cast time and range calculators the native Script_GetSpellInfo
    // (0x00540A30) runs, all __cdecl on a Spell.dbc record copy:
    //   SpellRec::GetCastTime(record, isPet, isUnit, allowNegative) -> int ms:
    //     base + perLevel, clamped to the minimum, then the cast-time spell
    //     mods and the player's cast speed (haste); the native passes (0, 0, 1)
    //     and skips it for a passive spell (attributes & SPELL_ATTR_PASSIVE).
    //   SpellRec::IsMeleeRange(record) -> bool: the native reports 0, 0.
    //   Spell_C_GetMinMaxRange(caster, record, float *min, float *max, target)
    //     -> void: the range for that caster, range spell mods included.
    //   SpellRec::IsMinimumRange(record) -> bool, then
    //   SpellRec::GetMinRange(record, float *min): the minimum the native
    //     reports for a ranged spell.
    FUN_SPELL_GET_CAST_TIME            = 0x007FF180,
    FUN_SPELL_IS_MELEE_RANGE           = 0x007FF380,
    FUN_SPELL_GET_MIN_MAX_RANGE        = 0x00801650,
    FUN_SPELL_IS_MINIMUM_RANGE         = 0x007FF3C0,
    FUN_SPELL_GET_MIN_RANGE            = 0x007FF400,
    SPELL_ATTR_PASSIVE                 = 0x40,

    // `uint64 __cdecl(void)` — the local player's GUID, read from the thread-local
    // ObjectMgr slot (so main-thread only). Feed to FUN_OBJECT_RESOLVE_BY_GUID
    // with OBJ_FLAGS_PLAYER to get the CGPlayer the cost calculators need. Same
    // acquisition the native Script_GetSpellInfo does.
    FUN_LOCAL_PLAYER_GUID              = 0x004D3790,
    // TYPEMASK_PLAYER for FUN_OBJECT_RESOLVE_BY_GUID (1 << TYPEID_PLAYER).
    OBJ_FLAGS_PLAYER                   = 0x10,

    // SpellCastTimes.dbc — pointer-anchored store (read via FUN_DBC_GET_RECORD_PTR,
    // same shape as the SpellIcon / SpellDispel anchors). Base cast time in ms at
    // record+4. From FUN_007ff180: castRec[1]=base, castRec[2]=per-skill scale,
    // castRec[3]=min clamp — the flat base is castRec[1] (0 for instant spells).
    VAR_SPELLCASTTIMES_DBC_ANCHOR      = 0x00AD4760,
    OFF_SPELLCASTTIMES_BASE_MS         = 0x04,

    // Quest static-info cache (`DBCache<QuestCache, int, HASHKEY_INT>`)
    // — same generic shape as the item cache (`FUN_DBCACHE_ITEMSTATS_GET_RECORD`).
    // `__thiscall(this, questID, *outBuf, callback, userData, char unused)`
    // → returns the data block (`entry + 0x18`) on cache hit, NULL on
    // miss (and queues a `CMSG_QUEST_QUERY` if `callback != nullptr`).
    // Loading goes through src/cache/Cache.cpp.
    //
    // The single global instance lives at `VAR_QUEST_CACHE`; the
    // string `"questcache.wdb"` (its WDB filename) cross-references
    // there. Verified by following `Script_GetQuestLink` at
    // FUN_005E51D0, which calls `FUN_0067DE90(&DAT_00C5DA48, questID,
    // ...)` then reads `puVar3[2]` (quest level) at offset +0x08 of
    // the returned record.
    FUN_DBCACHE_QUEST_GET_RECORD       = 0x0067DE90,
    VAR_QUEST_CACHE                    = 0x00C5DA48,
    // The cache's own query (DBCache::SendSingleQuery): the opcode and the
    // questID, no requester GUID (the quest cache is built with
    // sendRequester = false) and no throttle (0 queries per minute). The
    // response fills an existing entry and runs its callbacks.
    OPCODE_CMSG_QUEST_QUERY            = 0x5C, // payload: uint32 questID

    // Inline `char title[N]` inside the data block returned by the
    // quest cache's `_GetRecord`. Derivation: the engine's
    // `FUN_005DEC70(questID)` helper does exactly:
    //   puVar1 = FUN_0067DE90(&DAT_00C5DA48, questID, ..., callback,
    //                         0, 0);
    //   if (puVar1 != nullptr) return puVar1 + 0x2D;
    // With `puVar1` typed as `uint *`, `+0x2D` advances 0x2D * 4 = 0xB4
    // bytes. So the title is a null-terminated C string at +0xB4.
    // (1.12's analog is at +0x9C — the layout drifted between builds.)
    OFF_QUEST_TITLE                    = 0xB4,
    // QuestCache record fields (SMSG_QUEST_QUERY_RESPONSE as the handler
    // stores it). GetQuestTag (0x005E0070) reads the QuestInfo.dbc ID at
    // +0x14; IsQuestCompleteEx (0x005E0EA0) tests the template flags at +0x50.
    OFF_QUEST_INFO_ID                  = 0x14,
    OFF_QUEST_FLAGS                    = 0x50,
    // The quest's level (-1: the player's own level) and the level it needs,
    // as Script_GetQuestLogRewardXP reads them.
    OFF_QUEST_LEVEL                    = 0x08,
    OFF_QUEST_MIN_LEVEL                = 0x0C,
    QUEST_FLAG_HIDDEN_REWARDS          = 0x200,
    // The reward spell the quest shows, and the spell cast on the player when
    // it is handed in (a "learn" spell teaches the shown one), as
    // Script_GetQuestLogRewardSpell reads them for the selected quest.
    OFF_QUEST_REWARD_SPELL             = 0x3C,
    OFF_QUEST_REWARD_SPELL_CAST        = 0x40,
    // The objectives, as GetNumQuestLeaderBoards (0x005E1300) counts them:
    // the "event" text (char[512], an objective when not empty), 4 creature
    // or game object objectives (ID < 0 a game object) with their required
    // counts, 6 items to collect with their counts (one is no objective when
    // it is the item that starts the quest and only 1 is needed), 4
    // intermediate items, a friendly faction, and players to kill.
    OFF_QUEST_FRIENDLY_FACTION         = 0x1C,
    OFF_QUEST_STARTING_ITEM            = 0x4C,
    OFF_QUEST_END_TEXT                 = 0x1A24,
    OFF_QUEST_OBJECTIVE_ID             = 0x1C24,
    OFF_QUEST_OBJECTIVE_COUNT          = 0x1C34,
    OFF_QUEST_COLLECT_ITEM_ID          = 0x1C44,
    OFF_QUEST_COLLECT_ITEM_COUNT       = 0x1C5C,
    OFF_QUEST_INTERMEDIATE_ITEM_ID     = 0x1C74,
    OFF_QUEST_PLAYERS_KILLED           = 0x2098,
    QUEST_OBJECTIVES                   = 4,
    QUEST_COLLECT_ITEMS                = 6,
    QUEST_INTERMEDIATE_ITEMS           = 4,

    // QuestInfo.dbc (the quest "tag": Group, PvP, Raid, Dungeon, Heroic, ...).
    // GetQuestTag looks the record up with WowClientDB::GetRecord (0x0065C290)
    // on the store at 0x00AD4424: min ID at -0x8, max at -0xC, the record
    // pointers at +0x8. A record is { int ID; const char *name } (localized).
    VAR_QUESTINFO_DBC_MAX_INDEX        = 0x00AD4418,
    VAR_QUESTINFO_DBC_MIN_INDEX        = 0x00AD441C,
    VAR_QUESTINFO_DBC_INDEX_TABLE      = 0x00AD442C,
    OFF_QUESTINFO_NAME                 = 0x04,

    // QUEST_TURNED_IN event hook. FUN_006D0E10 is the quest-complete processor,
    // invoked from the SMSG_QUESTGIVER_QUEST_COMPLETE handler (FUN_006D1110, the
    // 0x191 case of the quest opcode dispatcher FUN_006D7F10) — the server's
    // turn-in confirmation. Signature
    // `__cdecl(uint questID, void *scratch, int *reward, char process)`:
    // `process` != 0 is the reward-granting pass (== 0 just frees the buffer),
    // and `reward` carries the amounts the player actually receives, with the
    // server's rate multipliers already applied — reward[0] = XP, reward[1] =
    // money (copper), [2] honor, [3] talent points, [4] arena points. Verified in
    // FUN_006D0E10 by the sound/message each field drives (XP sound 0xA1, money
    // sound 0xA4, COMBATLOG_HONORAWARD, LEVEL_UP_CHAR_POINTS,
    // COMBATLOG_ARENAPOINTSAWARD). Only ever called on turn-in.
    FUN_QUEST_COMPLETE_PROCESS         = 0x006D0E10,

    // Completed quests (src/quest/Completed.cpp). QueryQuestsCompleted (Script
    // 0x005B1BB0) sends CMSG_QUERY_QUESTS_COMPLETED with no payload; the
    // response handler — `int __cdecl(void *param, NETMESSAGE, uint time,
    // CDataStore *)` — empties s_completedQuests, appends one node per
    // uint32 questID of the reply, then signals QUEST_QUERY_COMPLETE (0x296).
    // GetQuestsCompleted (0x005B5290) reads the list; nothing else adds to it,
    // and CGAchievementInfo::InitializeGame (0x005B6DF0, entering the world)
    // and ShutdownGame (0x005B4F00) empty it.
    //   s_completedQuests: TSList {int linkOffset (0); TSLink terminator
    //   {TSLink *prevLink, next}} — `next` is the first node, or the
    //   terminator tagged with bit 0 (or 0) when the list is empty. A node is
    //   {TSLink link; int32 questID}, 0xC bytes from SMemAlloc (flags 8); the
    //   handler appends it before the terminator.
    OPCODE_CMSG_QUERY_QUESTS_COMPLETED = 0x500,
    FUN_QUERY_QUESTS_COMPLETED_RESPONSE = 0x005B5190,
    VAR_COMPLETED_QUESTS               = 0x00ACFDEC,
    // The SMSG_LOGIN_VERIFY_WORLD handler (same signature as the one above):
    // the server confirms the character's world once it has taken the login,
    // so a packet the client sends after it reaches a logged-in session (one
    // sent earlier finds no player and is dropped). ClientInitializeGame (and
    // so InitializeGame) runs before CMSG_PLAYER_LOGIN is sent.
    FUN_LOGIN_VERIFY_WORLD             = 0x00403DE0,

    // QUEST_REMOVED event hook. FUN_005E6940 rebuilds the quest-log display array
    // (VAR_QUEST_LOG_ENTRIES) on every quest-log change and fires
    // QUEST_LOG_UPDATE at the end; `__cdecl(uint)`. Diffing a snapshot across a
    // rebuild surfaces every removed quest regardless of cause (turn-in,
    // abandon, auto-fail).
    FUN_QUESTLOG_REBUILD               = 0x005E6940,

    // Gossip-state arrays. Populated by `SMSG_GOSSIP_MESSAGE`'s handler
    // and read by the engine's `Script_GetGossip*` Lua functions. We
    // walk the same arrays directly to produce modern `C_GossipInfo.*`
    // table-shaped returns.
    //
    // **Options** — inline array of 32 entries × 24-byte stride
    // (`GOSSIP_OPTIONS_STRIDE = 0x18`). Verified at
    // `Script_GetGossipOptions` (FUN_0058A9E0): iterates from
    // `&DAT_00C00BF0` incrementing by 6 dwords / entry until the
    // greeting-text buffer at +0x300 (= 32 × 24 = 0x300 bytes later).
    // Sentinel: `entry[+0x08] == -1` marks an empty slot. The
    // `Script_SelectGossipOption` helper (FUN_0058AF10) also caps
    // `param_1 < 0x20`, confirming `GOSSIP_OPTIONS_MAX = 32`.
    //
    // Entry fields (`GossipOption`, verified across
    // `Script_GetGossipOptions` and the select helper FUN_0058AF10):
    //   +0x00  const char *text    — option text, pushed verbatim
    //   +0x04  const char *boxText — confirm-popup text, or null; when
    //                                set and the select is unconfirmed,
    //                                the helper fires GOSSIP_CONFIRM
    //   +0x08  int32  gossipOptionID  (sentinel -1 = empty)
    //   +0x0C  uint8  coded        — bit 0 = needs a typed code
    //   +0x10  uint32 boxMoney     — copper the option charges
    //   +0x14  int32  type         — gossip type, indexing the engine's
    //                                name table at VAR_GOSSIP_TYPE_NAMES
    VAR_GOSSIP_OPTIONS                = 0x00C00BF0,
    GOSSIP_OPTIONS_STRIDE             = 0x18,
    GOSSIP_OPTIONS_MAX                = 32,
    OFF_GOSSIP_OPTION_NAME            = 0x00,
    OFF_GOSSIP_OPTION_INDEX           = 0x08,
    OFF_GOSSIP_OPTION_BOX_MONEY       = 0x10,
    OFF_GOSSIP_OPTION_TYPE            = 0x14,
    // `const char *[22]` — "gossip", "vendor", "taxi", "trainer", "healer",
    // "binder", "banker", "petition", "tabard", "battlemaster",
    // "auctioneer", then "gossip" or null for the rest. GetGossipOptions
    // pushes the entry for each option's type.
    VAR_GOSSIP_TYPE_NAMES             = 0x00ACEF20,
    GOSSIP_TYPE_NAMES_COUNT           = 22,
    // `bool __thiscall CGUnit_C::IsForceGossip()` — the creature's
    // force-gossip type flag; ForceGossip() reads it for the gossip NPC.
    FUN_UNIT_IS_FORCE_GOSSIP          = 0x00715E10,
    // `BOOL __cdecl CGQuestInfo::IsLowLevel(int questLevel)` — the trivial
    // (grey) test the engine applies to gossip and greeting quests.
    FUN_QUEST_IS_LOW_LEVEL            = 0x0058ABA0,

    // **Greeting text** — inline char buffer immediately after the
    // options array. `Script_GetGossipText` (FUN_0058A900) is just
    // `lua_pushstring(L, &DAT_00C00EF0)`.
    VAR_GOSSIP_GREETING_TEXT          = 0x00C00EF0,

    // **Quests** — inline array of 32 entries × 532-byte stride
    // (`GOSSIP_QUESTS_STRIDE = 0x214`). Verified at the count helpers
    // FUN_0058A5D0 (available) and FUN_0058A6C0 (active): both walk
    // from `&DAT_00BFC968` in stride-0x214 increments, with the loop
    // bound at `uVar2 < 0x4280` (= 32 × 0x214). The same accessors
    // also confirm the entry sentinel and status semantics:
    //   `entry[+0x00] == 0`  → end of list
    //   `entry[+0x10] in {3, 4}` → ACTIVE quest (in player's log)
    //   `entry[+0x10] otherwise` → AVAILABLE quest (offered, not taken)
    // The icon byte is the server's quest-list type; it does not say
    // whether an active quest is complete (the engine asks the quest log).
    //
    // Entry fields (`GossipQuestInfo`):
    //   +0x00  uint32 questID    — sentinel 0 = end of list
    //   +0x04  int32  questLevel
    //   +0x08  uint32 flags      — quest template flags; 0x1000 = daily
    //   +0x0C  uint32 repeatable — non-zero for a repeatable quest
    //   +0x10  uint32 status     — 3 or 4 = ACTIVE, otherwise AVAILABLE
    //   +0x14  char title[N]     — inline null-terminated string
    //                              (stride leaves ~0x200 bytes here)
    VAR_GOSSIP_QUESTS                 = 0x00BFC968,
    GOSSIP_QUESTS_STRIDE              = 0x214,
    GOSSIP_QUESTS_MAX                 = 32,
    OFF_GOSSIP_QUEST_ID               = 0x00,
    OFF_GOSSIP_QUEST_LEVEL            = 0x04,
    OFF_GOSSIP_QUEST_FLAGS            = 0x08,
    OFF_GOSSIP_QUEST_REPEATABLE       = 0x0C,
    OFF_GOSSIP_QUEST_STATUS           = 0x10,
    OFF_GOSSIP_QUEST_TITLE            = 0x14,
    QUEST_FLAG_DAILY                  = 0x1000,
    GOSSIP_QUEST_STATUS_ACTIVE        = 3,
    GOSSIP_QUEST_STATUS_ACTIVE_ALT    = 4,

    // Engine selectors — call directly, skipping the Lua-stack stomp
    // of going through `Script_SelectGossip*`.
    //
    // SelectOption: `__cdecl(int slot0Based, const char *code, BOOL confirmed)`.
    // An unconfirmed option with confirm text fires GOSSIP_CONFIRM; a coded
    // option with no code fires GOSSIP_ENTER_CODE; both pass slot + 1.
    // SelectAvailable/ActiveQuest: `__cdecl(int filteredIdx0Based)` —
    // index is into the FILTERED list (status != 3,4 for available;
    // status in {3,4} for active), not the raw slot.
    FUN_GOSSIP_SELECT_OPTION           = 0x0058AF10,
    FUN_GOSSIP_SELECT_AVAILABLE_QUEST  = 0x0058B070,
    FUN_GOSSIP_SELECT_ACTIVE_QUEST     = 0x0058B120,

    // `Script_CloseGossip` Lua C function — direct Lua dispatch.
    // Internally just calls FUN_0058A550 with a zeroed local buffer
    // and returns 0; reusing it instead of duplicating the body
    // means we share the engine's CMSG-send path verbatim.
    FUN_SCRIPT_CLOSE_GOSSIP            = 0x0058AA40,

    // Quest-greeting path (SMSG_QUESTGIVER_QUEST_LIST -> QUEST_GREETING,
    // the "Greetings, $N / Current Quests / Available Quests" panel). An
    // NPC with only quests and no gossip menu uses this instead of
    // SMSG_GOSSIP_MESSAGE, and its data lands in storage entirely separate
    // from the gossip arrays above — so C_GossipInfo has to serve whichever
    // questgiver session is live:
    //   gossip live  (VAR_GOSSIP_NPC_GUID != 0)                 -> gossip arrays
    //   greeting live(VAR_QUESTGIVER_GUID != 0 && == greeting)  -> greeting arrays
    //   neither                                                 -> empty / ""
    // Both storages persist after their frame closes, so the GUID gates
    // double as staleness protection (an ungated read reports the last NPC).

    // Session GUIDs (u64). VAR_GOSSIP_NPC_GUID: set by the gossip handler
    // FUN_0058A550, zeroed on close (fires GOSSIP_CLOSED 0x11C).
    // VAR_QUESTGIVER_GUID: current questgiver-panel GUID.
    // VAR_GREETING_NPC_GUID: the GUID the greeting arrays were filled for
    // (written only by the SMSG_QUESTGIVER_QUEST_LIST handler FUN_006D0240).
    VAR_GOSSIP_NPC_GUID               = 0x00C016F0,
    VAR_QUESTGIVER_GUID               = 0x00C0D648,
    VAR_GREETING_NPC_GUID             = 0x00C9D548,
    // CGQuestInfo::m_currentQuest: the quest the questgiver panel shows (the
    // detail, progress or reward step), set with the panel's text and left
    // after the panel closes; 0 after entering the world. AcceptQuest
    // (0x0058CD20) sends it.
    VAR_QUEST_FRAME_QUEST_ID          = 0x00C0D65C,
    // The panel quest's reward spell and the spell cast on hand-in
    // (CGQuestInfo::m_rewardSpell / m_rewardSpellCast), as Script_GetRewardSpell
    // (0x0058D670) reads them: it tests the cast spell's effects for
    // SPELL_EFFECT_LEARN_SPELL / LEARN_PET_SPELL.
    VAR_QUEST_FRAME_REWARD_SPELL      = 0x00C0D680,
    VAR_QUEST_FRAME_REWARD_SPELL_CAST = 0x00C0D684,
    // What C_QuestInfoSystem.GetQuestRewardSpellInfo reads off a spell, as
    // 3.80.2 does (FUN_1419C4A50): Attributes & SPELL_ATTR0_TRADESPELL is a
    // tradeskill; an effect that teaches a spell or a pet spell is learned,
    // one that completes a quest a generic unlock.
    SPELL_ATTR0_TRADESPELL            = 0x20,
    SPELL_EFFECT_QUEST_COMPLETE       = 16,
    SPELL_EFFECT_LEARN_PET_SPELL      = 57,

    // Greeting quest arrays: available (offered) and active (in-log), 32
    // entries each, stride 0x214. Per-entry (`QuestGiverQuest`): questID
    // @+0x00, level @+0x04, template flags @+0x08, title (char[0x200])
    // @+0x0C, repeatable @+0x210. Counts are separate ints. Confirmed via
    // GetAvailableTitle (FUN_0058BE30) / GetActiveTitle (FUN_0058BED0) and
    // GetAvailableQuestInfo (FUN_0058DBC0).
    VAR_GREETING_AVAILABLE_ENTRIES    = 0x00C05AE8,
    VAR_GREETING_ACTIVE_ENTRIES       = 0x00C01868,
    VAR_GREETING_AVAILABLE_COUNT      = 0x00C0D69C,
    VAR_GREETING_ACTIVE_COUNT         = 0x00C0D6A0,
    GREETING_QUESTS_STRIDE            = 0x214,
    GREETING_QUESTS_MAX               = 32,
    OFF_GREETING_QUEST_ID             = 0x00,
    OFF_GREETING_QUEST_LEVEL          = 0x04,
    OFF_GREETING_QUEST_FLAGS          = 0x08,
    OFF_GREETING_QUEST_TITLE          = 0x0C,
    OFF_GREETING_QUEST_REPEATABLE     = 0x210,

    // Greeting greeting-text buffer (char[0x800]) — GetGreetingText
    // (FUN_0058BD30) pushes it.
    VAR_QUEST_GREETING_TEXT           = 0x00C0CC48,

    // Greeting-session engine helpers, all `__cdecl(int idx0Based)` where
    // the index is 0-based into the respective greeting array. The select
    // workers validate the questgiver GUID + busy flag internally.
    FUN_GREETING_SELECT_AVAILABLE_QUEST = 0x0058CC20,
    FUN_GREETING_SELECT_ACTIVE_QUEST    = 0x0058CCB0,

    // Quest log entry array. Populated by SMSG_QUEST_QUERY_RESPONSE and
    // friends; read by every `Script_GetQuestLog*` that takes a log
    // index. Verified at `Script_GetQuestLogTitle` (FUN_005E5CC0):
    //   uVar7 = lua_arg - 1                       // Lua 1-based → 0-based
    //   if (uVar7 < 0 || uVar7 >= DAT_00c23ad0) bail
    //   if ((&DAT_00c237b8)[uVar7 * 4] != 0) "is header" → bail
    //   questID = (&DAT_00c237b0)[uVar7 * 4]
    //
    // Entry stride 0x10 (4 dwords, `QuestLogEntry`). Layout:
    //   +0x00  questID
    //   +0x04  player quest-log slot
    //   +0x08  isHeader sentinel (non-zero = category header, not a real quest)
    //   +0x0C  expired — set when a timed quest runs out
    VAR_QUEST_LOG_ENTRIES              = 0x00C237B0,
    VAR_QUEST_LOG_COUNT                = 0x00C23AD0,
    QUEST_LOG_ENTRY_STRIDE             = 0x10,
    OFF_QUEST_LOG_QUEST_ID             = 0x00,
    OFF_QUEST_LOG_SLOT                 = 0x04,
    OFF_QUEST_LOG_IS_HEADER            = 0x08,

    // The engine's "ready to turn in" test, as GetGossipActiveQuests,
    // GetActiveTitle and the quest POIs apply it:
    //   i = GetQuestIndex(questID); i > 0 &&
    //   (IsQuestCompleteEx(i - 1, 1) || HasNoObjectives(i - 1))
    // GetQuestIndex: `int __cdecl(int questID)` -> 1-based log index, 0
    //   when the quest is not in the log (it walks all 50 rows, skipping
    //   headers).
    // IsQuestCompleteEx: `BOOL __cdecl(uint logIndex0, BOOL requireObjectives)`
    //   -> objectives met; 0 for a failed or expired quest, a header, or a
    //   quest whose cache record is not loaded yet.
    // HasNoObjectives: `bool __cdecl(uint logIndex0)` -> nothing to do but
    //   hand the quest in.
    FUN_QUEST_LOG_GET_QUEST_INDEX      = 0x005DEEB0,
    FUN_QUEST_IS_COMPLETE_EX           = 0x005E0EA0,
    FUN_QUEST_HAS_NO_OBJECTIVES        = 0x005E10B0,

    // A player's quest log slots, as Script_IsUnitOnQuest (0x005E4070) reads a
    // party member's: GetQuestLogEntry (0x005E0870, `this` = player +
    // OFF_CGPLAYER_INFO) gives `[player + OFF_CGPLAYER_INFO] + 0x28 + slot *
    // 0x14`, a { uint32 questID; uint32 state; uint16 counts[4]; uint32 time }
    // per slot, 25 slots (PLAYER_QUEST_LOG_1_1 .. PLAYER_QUEST_LOG_25_5: the
    // most quests a log can hold). It skips a player whose model is disabled
    // (`player + 0xBC` & 0x10000).
    OFF_PLAYER_QUEST_LOG               = 0x28,
    PLAYER_QUEST_LOG_STRIDE            = 0x14,
    PLAYER_QUEST_LOG_SLOTS             = 25,
    OFF_PLAYER_QUEST_LOG_COUNTS        = 0x08,
    OFF_OBJECT_MODEL_FLAGS             = 0xBC,
    OBJECT_MODEL_FLAG_DISABLED         = 0x10000,

    // Script_SendUniqueSignal `void __cdecl(int eventID)`: queues the event
    // with no unit, once however often it is queued, for the next frame's
    // deferred dispatch. QuestQueryCallback (0x005DE930), the engine's quest
    // cache callback for the quest log, queues QUEST_LOG_UPDATE with it when a
    // quest record arrives.
    FUN_SCRIPT_SEND_UNIQUE_SIGNAL      = 0x00615020,

    // CGQuestLog's selection and watches. m_selectedQuest is the questID
    // SelectQuestLogEntry picked (0 for none). The watch list is
    // m_questWatches, { int questID; int expireTime; float distance } x 25,
    // with m_numQuestWatches in use. Script_AddQuestWatch(index [, seconds])
    // and Script_RemoveQuestWatch(index) (the selected quest without an
    // index) change it through CGQuestLog::AddQuestWatch / RemoveQuestWatch,
    // as do the restore of the saved watches at login and the drop of quests
    // that left the log, both inside CGQuestLog::Update.
    // CGQuestLog::InitializeGame `void __cdecl()` empties the log, the
    // selection and the watches on every character login (not on /reload).
    VAR_QUEST_LOG_SELECTED_QUEST       = 0x00C23AD8,
    VAR_QUEST_WATCHES                  = 0x00C23680,
    VAR_QUEST_WATCH_COUNT              = 0x00C23AE0,
    QUEST_WATCH_STRIDE                 = 0x0C,
    QUEST_WATCHES_MAX                  = 25,
    FUN_SCRIPT_ADD_QUEST_WATCH         = 0x005E67C0,
    FUN_SCRIPT_REMOVE_QUEST_WATCH      = 0x005DF700,
    FUN_QUESTLOG_INITIALIZE_GAME       = 0x005E71A0,

    // Script_GetQuestLogRewardXP `int __cdecl(lua_State *)`: the selected
    // quest's XP reward, no arguments. Below PLAYER_FIELD_MAX_LEVEL it is
    // CalculateExperience(questID, level), tripled for each party member
    // that passes the Recruit-a-Friend test while the player is below 60,
    // then scaled by GetQuestXPMultiplier and rounded; 0 at the max level.
    // A member counts when it is a player object, IsRAFPlayer, and within
    // VAR_QUEST_RAF_RANGE_SQ of the player (DistanceSquaredToPos with its
    // GetPosition); for a quest with a level, both levels must also be at
    // most questLevel + GetQuestGreenRange and at least the quest's
    // OFF_QUEST_MIN_LEVEL. Its helpers:
    //   CalculateExperience `int __cdecl(int questID, int level)`: the
    //     QuestXP.dbc reward for the quest at that level, rounded as the
    //     quest log shows it; 0 for an uncached quest.
    //   CGPlayer_C::IsRAFPlayer `bool __stdcall(uint64 guid)` (AL).
    //   CGObject_C::DistanceSquaredToPos `float __thiscall(object, const
    //     float pos[3])`: from the object's GetPosition.
    //   CGUnit::GetQuestGreenRange `int __fastcall(const void *const
    //     *unitFields)`: ECX = unit + OFF_UNIT_DESCRIPTOR, by the unit's
    //     level.
    //   CGPlayer_C::GetQuestXPMultiplier `float __thiscall(player)`: 1 plus
    //     the player's SPELL_AURA_MOD_XP_QUEST_PCT auras.
    // VAR_QUEST_RAF_RANGE_SQ is a float, 0x461C4000 = 10000.0 (100 yards).
    FUN_SCRIPT_GET_QUEST_LOG_REWARD_XP = 0x005E49B0,
    VAR_QUEST_RAF_RANGE_SQ             = 0x00AD1238,
    FUN_QUEST_CALCULATE_EXPERIENCE     = 0x005E0420,
    FUN_PLAYER_IS_RAF_PLAYER           = 0x006D7590,
    FUN_OBJECT_DISTANCE_SQUARED_TO_POS = 0x004F61D0,
    FUN_UNIT_QUEST_GREEN_RANGE         = 0x0058AAB0,
    FUN_PLAYER_QUEST_XP_MULTIPLIER     = 0x007246A0,
    QUEST_RAF_MAX_LEVEL                = 60,
    // QUEST_ACCEPTED: QuestAcceptCallback (0x006DF2B0) and the quest log
    // slot watcher OnUpdateQuest (0x006DF370) fire it through
    // FrameScript_SignalEvent with "%d", GetQuestIndex(questID), after the
    // log rebuild that holds the quest.
    EVENT_QUEST_ACCEPTED               = 0x270,

    // The quest log's objective lines, which Script_GetNumQuestLeaderBoards
    // and Script_GetQuestLogLeaderBoard (0x005E5F60) show:
    //   GetNumQuestLeaderBoards `int __cdecl(int questID, callback, void
    //     *param)`: the lines (see OFF_QUEST_END_TEXT), or 1 for a quest that
    //     has none and is complete (its "log" line).
    //   GetQuestLeaderBoardByID `int __cdecl(int questID, Params *)`: line
    //     `index` (0-based) — the event text first, then creatures and game
    //     objects, items, the intermediate items while the quest is not
    //     complete, players killed, the faction, the "log" line. Writes the
    //     text, the type ("event", "monster", "object", "item", "player",
    //     "reputation", "log") and whether it is done; 0 when there is no
    //     such line or the record is not loaded. With requireLogEntry the
    //     counts come from the quest's log slot (a quest not in the log
    //     takes the selected quest's); without it they are 0.
    //   QuestLogLeaderBoardParams::ctor `__thiscall` (0x005DFD70): index -1,
    //     no log entry, showProgress ("x: 3/10"), the engine's name-query
    //     callbacks for the creature, object and item names.
    FUN_QUEST_NUM_LEADERBOARDS         = 0x005E1300,
    FUN_QUEST_LEADERBOARD_BY_ID        = 0x005E1460,
    FUN_QUEST_LEADERBOARD_PARAMS_CTOR  = 0x005DFD70,

    // Engine event registry. The "table" at VAR_EVENT_TABLE is a
    // hash-bucketed name → entry map, not a flat array (different
    // layout from 1.12's stride-0x10 array). The simplest way to
    // check name validity is to call the engine's own lookup helper
    // directly — returns the entry struct or NULL for unknown names.
    //
    // FUN_EVENT_TABLE_FIND is __thiscall(ecx = &VAR_EVENT_TABLE,
    // const char *name) → entry * | NULL. Used internally by
    // Frame::RegisterEvent at 0x0081B380 as its first step before
    // wiring the frame's event subscription.
    VAR_EVENT_TABLE      = 0x00D3F7A8,
    FUN_EVENT_TABLE_FIND = 0x004BC410,

    // FrameScript_EventObject (the entry FUN_EVENT_TABLE_FIND returns) holds
    // three TSList<EVENTLISTENERNODE>: the live listeners, and the unregisters /
    // registers a frame made while the event is mid-dispatch (applied once the
    // dispatch ends). Each OFF_EVENT_*_HEAD is its list's first-node link; a
    // link with bit 0 set (or 0) ends the list. Node: next link at +0x04, the
    // FrameScript_Object* listener at +0x08. Read by the dispatcher
    // (FUN_FRAMESCRIPT_SIGNAL_EVENT, 0x0081AA00) and by
    // FrameScript_Object::IsScriptEventRegistered (0x0081B330).
    OFF_EVENT_LISTENERS_HEAD   = 0x20,
    OFF_EVENT_UNREGISTERS_HEAD = 0x2C,
    OFF_EVENT_REGISTERS_HEAD   = 0x38,
    OFF_EVENT_NODE_NEXT        = 0x04,
    OFF_EVENT_NODE_OBJECT      = 0x08,

    // FrameScript_Object::RegisterScriptEvent — `int __thiscall(object, const
    // char *name)`. Looks the name up (case-insensitive), cancels a pending
    // unregister, and adds the object to the listeners (or, mid-dispatch, to
    // the pending registers) if it isn't already there. Returns 0 for an
    // unknown event, else 1. Frame:RegisterEvent's whole body after its self
    // check (0x0049EFE0).
    FUN_SCRIPTOBJECT_REGISTER_EVENT = 0x0081B380,

    // FrameScript_Object::UnregisterScriptEvent — `void __thiscall(object, const
    // char *name)`. The single funnel for dropping a frame from an event:
    // Frame:UnregisterEvent (0x0049F0AA) and UnregisterAllScriptEvents
    // (0x0081B4C0, which loops it over every event) are its only callers.
    FUN_SCRIPTOBJECT_UNREGISTER_EVENT = 0x0081B410,

    // FrameScript_Execute — `void __cdecl(int luaRef, FrameScript_Object *object,
    // int argCount, const char *taint, FrameScript_EventObject *event)`. Runs a
    // script handler with the top `argCount` stack values as its arguments and
    // pops them. The event dispatcher calls it once per listener with `event`
    // set and the args (event name, arg1, …) pushed; its other two callers
    // (FUN_FRAME_RUN_SCRIPT, the key-binding runner at 0x0055F91B) pass
    // event = null.
    FUN_FRAMESCRIPT_EXECUTE = 0x00819EA0,

    // CSimpleFrame's script-object type id, assigned lazily on first use from
    // the shared counter (`if (!id) id = ++counter;`) — the `type` every Frame
    // method passes to FrameScript_GetObjectThis (0x004A81B0). That helper
    // takes L in ESI, so we reproduce its body instead of calling it: type
    // check self, rawget self[0], then the object's IsA vmethod —
    // `bool __thiscall(object, int type)` at vtable +0x10.
    VAR_SIMPLEFRAME_OBJECT_TYPE   = 0x00B49984,
    VAR_SCRIPTOBJECT_TYPE_COUNTER = 0x00D3F778,
    // CScriptRegion's type id: frames (IsA 0x004926C0), textures and font
    // strings (0x00485390) are regions; animations and Font objects are not.
    VAR_SCRIPTREGION_OBJECT_TYPE  = 0x00B49978,
    // CSimpleFont's (Font objects') type id. Their IsA (0x00496610) is this
    // id alone, not VAR_SCRIPTOBJECT_OBJECT_TYPE's.
    VAR_FONT_OBJECT_TYPE          = 0x00B499B0,
    VTBL_OFF_SCRIPTOBJECT_IS_A    = 0x10,

    // Addon TOC executor — `int __cdecl(char *toc_path, char *addon_name,
    // void *unused, void **logger)`. Reads the TOC file line-by-line and
    // dispatches each non-`#` entry through the per-file loader
    // (`FUN_00813ee0`), which routes `.lua` files to `FUN_00818f60` and
    // ultimately `lua_pcall(chunk, name, namespaceTable)`.
    //
    // We hook this for `C_AddOns.GetAddOnLocalTable`: the LoadAddOn flow
    // at FUN_005f80b0 pushes a fresh `lua_newtable` onto the Lua stack
    // immediately before calling this — that table is the per-addon
    // namespace bound as the second vararg to every addon file. By
    // dup'ing and stashing it in our own registry table at entry, we
    // keep a stable reference past the LoadAddOn flow's terminal
    // `lua_settop(L, -2)` that would otherwise drop it for GC.
    //
    // Three callers — FUN_005f80b0 (LoadAddOn), FUN_0052a980 (GameUIInit
    // loading FrameXML.toc), FUN_004da5f0 (glue-side TOC) — but only
    // the LoadAddOn path leaves a table on the Lua stack at entry, so
    // our hook gates on (a) path prefix "Interface\\AddOns\\" and
    // (b) `lua_type(L, -1) == LUA_TTABLE` to ignore the others.
    //
    // Several features need this same "about to run addon X's files" seam
    // (GetAddOnLocalTable above, LoadSavedVariablesFirst below, the embedded
    // addon's private API and the enum restore). A target may carry only ONE
    // detour, so src/addons/TocExecutor.cpp owns the hook and calls them in a
    // fixed order; none of them hooks this address itself.
    FUN_TOC_EXECUTOR = 0x00814340,

    // --- Embedded `!!!WrathClassicAPI` addon (src/addons/Embedded.cpp) ---

    // Engine's main file-content reader (MPQ or loose disk file).
    // `__stdcall`, `RET 0x1C` (7 stack args, callee-cleaned):
    //   int FileRead(int unused, const char *path, void **outBuf,
    //                size_t *outSize, size_t extraBytes,
    //                int flag1, int flag2)
    // Opens `path`, SMemAllocs a buffer of `content + extraBytes`,
    // copies the file and zero-fills the trailing `extraBytes`, stores
    // buffer/size through outBuf/outSize (outSize MAY be NULL — the TOC
    // parser calls it that way), returns 1 on success / 0 on miss. We
    // hook it to serve embedded addon files on a disk miss.
    FUN_FILE_READ = 0x00424E80,

    // Storm allocator pair. Both `__stdcall`, `RET 0x10`:
    //   void *SMemAlloc(uint size, const char *file, int line, int flags)
    //   int   SMemFree (void *ptr,  const char *file, int line, int flags)
    // A buffer we SMemAlloc in the file-read hook is freed cleanly by the
    // engine's own SMemFree when it finishes with the file.
    FUN_STORM_SMEM_ALLOC = 0x0076E540,
    FUN_STORM_SMEM_FREE = 0x0076E5A0,

    // --- Modern-TOC rewrite support (src/addons/TocRewrite.cpp) ----------------
    //
    // Client locale, the source behind Lua `GetLocale()`. Verified in
    // Script_GetLocale (FUN_004DBFD0), a one-liner:
    //   lua_pushstring(L, ((const char **)VAR_LOCALE_NAME_TABLE)[VAR_LOCALE_INDEX])
    // VAR_LOCALE_NAME_TABLE is an array of locale-code strings ("enUS", "deDE",
    // …); VAR_LOCALE_INDEX is the live index into it. Read exactly as the engine
    // does — the engine trusts the index, so a null-check on the result is the
    // only guard needed. Consumed by the `[TextLocale]` / `AllowLoadTextLocale`
    // directive handling.
    VAR_LOCALE_INDEX = 0x00C5DE9C,
    VAR_LOCALE_NAME_TABLE = 0x00AD2FE0,

    // The client interface (TOC) version this build advertises — the value the
    // engine's addon out-of-date check compares each addon's `## Interface:`
    // against. Fixed for WoW 3.3.5a build 12340; the TOC parser (FUN_005F86A0)
    // stores the addon's own value via a plain atoi of the FIRST number on the
    // line (entry+0x1C), which is exactly why a multi-value `## Interface:` list
    // whose client version isn't first is otherwise seen as out of date.
    CLIENT_INTERFACE_VERSION = 30300,

    // --- LoadSavedVariablesFirst support (src/addons/SavedVarsFirst.cpp) -------
    //
    // The engine runs a whole addon in one function (FUN_ADDON_LOADADDON,
    // 0x005F80B0, already hooked in Embedded.cpp): it runs the addon's files,
    // THEN loads the account then per-character SavedVariables — so file-scope
    // Lua sees SavedVariables still nil. To honor the modern
    // `## LoadSavedVariablesFirst: 1` directive we load the SavedVariables
    // before the addon's file list runs (off the shared FUN_TOC_EXECUTOR seam,
    // see src/addons/TocExecutor.cpp), then suppress the engine's own later
    // (re)load of those exact paths so file-scope writes survive. All of these
    // were read straight out of FUN_005F80B0's own SavedVariables step.
    //
    // Read + run a Lua file — `uint32 __cdecl(const char *path, void *ctx)`.
    // Reads via FUN_FILE_READ, compiles, pcalls; `ctx` (a load/error context) is
    // null-safe — every use is guarded, so callers may pass nullptr. How the
    // engine loads each SavedVariables `.lua`. Hooked to suppress the engine's
    // redundant re-load of a path we pre-loaded. Verified at FUN_00818C40.
    FUN_LUA_LOAD_FILE = 0x00818C40,

    // File-exists probe — `int __stdcall(const char *path, int mode)`
    // (callee-cleaned, RET 8); nonzero when the file exists, `mode = 1` on the
    // SavedVariables paths. Sibling of FUN_FILE_READ; the callee-clean call sites
    // in FUN_005F80B0 confirm the __stdcall convention.
    FUN_FILE_EXISTS = 0x00424B10,

    // The engine's OS file wrappers (Os/Win32/OsFile.cpp), all `__cdecl`. Paths
    // are UTF-8; Blizzard::File converts them to the ANSI code page
    // (StringConversion_CodepageToUTF8::ToNative) for the A calls, so a path
    // opened here names the same file the engine's own paths do. `Os::File`
    // wraps them.
    //   FUN_OS_CREATE_FILE — `HOSFILE (const char *path, uint32 access,
    //     uint32 share, uint32 disposition, uint32 attributes, uint32 extra)`;
    //     INVALID_HANDLE_VALUE (-1) when it does not open.
    //   FUN_OS_CLOSE_FILE — `bool (HOSFILE)`.
    //   FUN_OS_READ_FILE / FUN_OS_WRITE_FILE — `int (HOSFILE, void *buffer,
    //     uint32 size, uint32 *done)`; nonzero on success.
    //   FUN_OS_GET_FILE_SIZE — `uint64 (HOSFILE)` in EDX:EAX.
    //   FUN_OS_MOVE_FILE — `int (const char *from, const char *to)`; does not
    //     replace an existing file.
    //   FUN_OS_DELETE_FILE — `int (const char *path)`.
    //   FUN_OS_CREATE_DIRECTORY — `int (const char *path, int recursive)`.
    FUN_OS_CREATE_FILE = 0x00461FA0,
    FUN_OS_CLOSE_FILE = 0x00461B00,
    FUN_OS_READ_FILE = 0x00461B50,
    FUN_OS_WRITE_FILE = 0x00461B90,
    FUN_OS_GET_FILE_SIZE = 0x00461BD0,
    FUN_OS_MOVE_FILE = 0x00461C70,
    FUN_OS_DELETE_FILE = 0x00461CE0,
    FUN_OS_CREATE_DIRECTORY = 0x00461D10,

    // SavedVariables path components, read exactly as FUN_005F80B0 builds them:
    //   VAR_ACCOUNT_NAME — inline char buffer for the `WTF\Account\<name>`
    //     segment (pushed directly as the snprintf `%s`); empty until logged in.
    //   FUN_GET_REALM_NAME — `const char * __cdecl(void)`, the `realmName` cvar
    //     value, lazily registered (FUN_006B0DC0).
    //   FUN_GET_LOGIN_ACCOUNT_NAME — `const char * __cdecl(void)`, the character
    //     name buffer, or NULL if no character is logged in yet (FUN_006B1060).
    // The engine loads only the account file and the realm-scoped per-character
    // file (no realm-less per-char fallback), so we mirror exactly that pair.
    VAR_ACCOUNT_NAME = 0x00C24418,
    FUN_GET_REALM_NAME = 0x006B0DC0,
    FUN_GET_LOGIN_ACCOUNT_NAME = 0x006B1060,

    // Addon-subsystem init: `void __cdecl AddonInit(char *basePath)`.
    // Runs registry setup, then the disk scan FUN_ADDON_DISK_SCAN, then sets
    // the "addons initialized" flag `DAT_00C24918 = 1` (VAR_ADDON_INITIALIZED).
    FUN_ADDON_INIT = 0x005F9080,

    // The login disk scan, `void __cdecl DiskScan(void)` — called once by
    // FUN_ADDON_INIT after registry setup. Registers every on-disk addon (each
    // appended at the list TAIL via the intrusive-list insert) and builds the
    // reverse-LoadWith lists. Embedded.cpp PRE-hooks it to register
    // `!!!WrathClassicAPI` BEFORE the scan runs, so the embedded addon lands at
    // the HEAD of the load-order list and loads FIRST — the load pass
    // (FUN_005F84A0) walks head->tail, so a post-scan registration would load
    // LAST, after addons that consume the embedded globals.
    FUN_ADDON_DISK_SCAN = 0x005F8F50,

    // AddOnEntry security level (dword): 0 = SECURE, 1 = INSECURE, 2 = BANNED.
    // LoadAddOn (FUN_005F80B0) derives the taint stamped on the addon's Lua
    // chunks/closures from it: `taint = entry[0x24] != 0 ? addonName : 0` (the
    // taint then rides the pushed name string via FUN_0084E300, so a nonzero
    // level re-taints every file even if the global is cleared later). Tainted
    // code is BLOCKED from protected actions (ADDON_ACTION_BLOCKED — e.g. the
    // game menu on Escape). Forcing our entry to 0 loads it SECURE (untainted),
    // the same path Blizzard's own secure addons take. The load gate treats 2
    // as banned; 0 loads fine. WotLK-only (1.12 has no taint system).
    OFF_ADDON_ENTRY_SECURITY = 0x24,

    // LoadAddOn — `uint32 __cdecl(char *name, uint32 flags, int *ctx)`. Loads a
    // registered addon (recursively resolving deps), stamps the load taint from
    // the entry's security level, then runs its TOC. Pre-hooked to mark
    // `!!!WrathClassicAPI` SECURE (OFF_ADDON_ENTRY_SECURITY = 0) right before
    // each load (login and every /reload), so the write can't be raced.
    FUN_ADDON_LOADADDON = 0x005F80B0,

    // Fatal-error dispatcher: `void __cdecl FatalError(uint code)` — stores the
    // code in DAT_00B2F9A4 and tail-jumps into process teardown; the exit path
    // shows a localized popup keyed off it. Code 10 = "interface files are
    // corrupt". LoadAddOn fires it for SECURE entries whose 16-byte file digest
    // (accumulated over the TOC + every file as read) mismatches the expected
    // digest at entry+0x1D2 — Blizzard's secure addons carry a signed digest;
    // our parser-registered embedded entry has none, so the check can never
    // pass. Embedded.cpp hooks this and swallows code 10 ONLY while the
    // embedded addon is loading (flag-scoped, unlike ClassicAPI's global
    // suppression) — genuine corruption elsewhere still terminates.
    FUN_FATAL_ERROR = 0x004033C0,

    // Parse + register ONE addon by name. UNUSUAL ABI: the single
    // `const char *addonName` is passed in **EAX** (a register-call the
    // compiler emitted — both call sites load EAX and `CALL` with no
    // push), plain `RET`. Call it via the inline-asm thunk in
    // Embedded.cpp. Reads `Interface\AddOns\<name>\<name>.toc` via
    // FUN_FILE_READ, builds a registry entry, appends it at the list
    // HEAD (so a post-scan registration loads FIRST), and parses
    // `## DefaultState: enabled` into entry+0x2b. Dedup-safe: early-out
    // via a name hash lookup, so this is a no-op when the user already
    // has the addon on disk (the scan registered it first).
    FUN_TOC_PARSER = 0x005F86A0,

    // Addon name -> entry lookup (the same hash `FUN_TOC_PARSER` uses for
    // its dedup check). `__thiscall`, `RET 0x4`:
    //   AddOnEntry *Lookup(void *nameHash /*ECX*/, const char *name)
    // Returns the entry base (entry+0x14 is its name pointer) or NULL. We
    // call it after registering to fetch our own entry and hide it.
    FUN_ADDON_HASH_LOOKUP = 0x0055F4D0,

    // The addon-registry name hash table (the `this` for the lookup above;
    // `&DAT_00C2491C` at the TOC parser's call site).
    VAR_ADDON_NAME_HASH = 0x00C2491C,

    // AddOnEntry field: "filter out of the AddOns list" byte. The
    // char-select list builder `FUN_005F79A0` copies an entry into the
    // display array ONLY when this byte is 0, so setting it to 1 hides the
    // addon from the list. Does NOT affect loading (the load pass walks the
    // raw linked list and never reads it). NOTE: +0x28 is `## Secure:` and
    // +0x2c is `## LoadOnDemand:` — the filter byte is +0x29.
    OFF_ADDON_ENTRY_FILTER_OUT = 0x29,

    // --- Retail-like `/reload` hot reload (src/addons/Rescan.cpp) ---
    //
    // Registry field map (verified from the TOC parser `FUN_005F86A0`):
    //   name@+0x14, Secure@+0x28, filter-out@+0x29, DefaultState@+0x2b,
    //   LoadOnDemand@+0x2c; growable descriptors {cap,count,data,quantum}
    //   at LoadWith@+0x58 and reverse-LoadWith@+0x98.

    // AddOnEntry name pointer (`char *`). The registry walk / display
    // rebuild read it; `FUN_005F86A0` writes it (entry[5]).
    OFF_ADDON_ENTRY_NAME_PTR = 0x14,

    // `## Secure:` byte — SMSG-managed/packet-delivered entries. Excluded
    // from the evict+re-register path (the parser can't restore that state).
    OFF_ADDON_ENTRY_SECURE = 0x28,

    // The addon registry's intrusive-list control + head. Walk (verified
    // identical in the load pass FUN_005F84A0, the scan, and the display
    // builder):  linkOffset = *(int*)VAR_ADDON_LIST_CTRL;
    //            entry = *(uintptr_t*)VAR_ADDON_LIST_HEAD;
    //            next  = *(uintptr_t*)(entry + linkOffset + 4);
    //            stop when (entry & 1) || entry == 0.
    VAR_ADDON_LIST_CTRL = 0x00C24920,
    VAR_ADDON_LIST_HEAD = 0x00C24928,

    // `u8` set to 1 by FUN_ADDON_INIT once the login disk scan completes.
    // Gate: the rescan only runs once the registry is populated.
    VAR_ADDON_INITIALIZED = 0x00C24918,

    // Replay the login disk scan to register new folders. NOT __fastcall —
    // `bool __cdecl ScanDiskDirs(char *basePath, void *pattern,
    //                            void *perDirCB, void *userParam, int hidden)`.
    // Call site (FUN_005F8F50):
    //   ScanDiskDirs("Interface\\AddOns\\", "*", FUN_005F8F30, 0, 0)
    // The per-directory callback feeds names to the dedup-safe TOC parser.
    FUN_ADDON_SCAN_DISK_DIRS = 0x00462000,
    VAR_ADDON_PATH_PREFIX = 0x00A1D74C,  // "Interface\AddOns\"
    VAR_ADDON_SCAN_PATTERN = 0x009E3EC8, // "*"
    FUN_ADDON_DISK_DIR_CB = 0x005F8F30,  // __cdecl(FindInfo*)

    // Complete per-entry destructor: `void __stdcall EntryDestroy(void *entry)`
    // (`RET 0x4`). Frees the name and every owned desc array, then self-
    // unlinks from BOTH the registry list and the name hash (via FUN_007F4AC0)
    // and Storm-frees the struct. Does NOT scrub this entry's pointer out of
    // OTHER entries' reverse-LoadWith lists — the caller must do that first.
    FUN_ADDON_ENTRY_DESTROY = 0x005F7240,

    // Reverse-LoadWith descriptor {cap@+0x98, count@+0x9c, data@+0xa0,
    // quantum@+0xa4}: the entries that name THIS one in `## LoadWith:`.
    OFF_ADDON_REVLOADWITH_DESC = 0x98,
    // The grow instantiation that reallocs the reverse-LoadWith `data`
    // (`AddOnEntry*[]`): `__thiscall(desc /*ECX*/, uint newCap)`.
    FUN_ADDON_REVLOADWITH_GROW = 0x005F4E30,

    // Forward `## LoadWith:` descriptor count + data (header @+0x58).
    OFF_ADDON_LOADWITH_COUNT = 0x5C,
    OFF_ADDON_LOADWITH_ARRAY = 0x60,

    // The flat `GetNumAddOns`/`GetAddOnInfo(i)` display-array descriptor
    // {cap@0xC24944, count@0xC24948, data@0xC2494C, quantum@0xC24950} and its
    // grow (`__thiscall(desc, newCap)`). Rebuilt from the linked list after a
    // membership/identity change, then sorted with the engine's comparator.
    VAR_ADDON_ARRAY_CAP = 0x00C24944,
    FUN_ADDON_ARRAY_GROW = 0x004D85A0,
    // Name comparator (`__cdecl(void **a, void **b)`; resolves each name and
    // compares its Title case-insensitively) + the CRT qsort it feeds.
    FUN_ADDON_NAME_COMPARE = 0x005F7910,

    // AddOns-list accessors, all `__cdecl`. GetNumAddOns `uint32_t()` and
    // GetAddOnByIndex `const char *(uint32_t index0)` read the display array
    // at VAR_ADDON_ARRAY_CAP (Blizzard addons excluded; null when out of
    // range). IsAddOnLoading / IsAddOnLoaded `bool(const char *name)` look the
    // entry up by name (case-insensitive) and return its m_loading (+0x18) /
    // m_loaded (+0x19) flag — false for an unknown addon.
    FUN_GET_NUM_ADDONS = 0x005F4FF0,
    FUN_GET_ADDON_BY_INDEX = 0x005F5000,
    FUN_IS_ADDON_LOADING = 0x005F7630,
    FUN_IS_ADDON_LOADED = 0x005F7650,
    // UIADDON::m_optionalDeps — growable array {cap, count, char **data} of the
    // `## OptionalDeps` names, filled by the TOC parser (FUN_TOC_PARSER).
    OFF_ADDON_OPTIONAL_DEPS = 0x38,
    FUN_CRT_QSORT = 0x0040BE50,

    // Descriptor quantum calculator `uint __thiscall(void *desc, uint needed)`
    // — the engine's own grow-append uses it when a desc has no quantum yet.
    FUN_DESC_QUANTUM_CALC = 0x005D0040,

    // --- Loose-file index (System_SFile2), used by src/addons/Rescan.cpp ---
    //
    // Every relative-path read resolves through a loose-file index,
    // `s_fileHash`: a case-insensitive map from a path relative to a walk
    // root ("Interface\AddOns\Foo\Foo.toc") to the full disk path. FindFile
    // (0x00424780) looks a name up there first; a hit returns the stored
    // path WITHOUT checking the disk, a miss falls through to the MPQs.
    //
    // The first FindFile after a clear builds the index
    // (BuildFileSystemHash 0x00424690). It walks three roots in order: the
    // base path (or "." when that is not a directory), base path + the Data
    // path, then the locale data path. That is the WHOLE install folder.
    // Each walk is ProcessDirFast(root, ScanDirCookie*,
    // FUN_SFILE_SCAN_DIR_CB, false). The callback adds every file whose key
    // is not in the map yet, and enters every subfolder except ".svn" and
    // the Data path. So a file below `<any root>\Interface\AddOns\` gets the
    // key `Interface\AddOns\...`, and the first root to have it wins.
    //
    // SFile::RebuildHash (0x00423D70) clears the whole index and its built
    // latch under the index lock, so the next FindFile rebuilds everything.
    // The engine calls it after UnloadAddOns or the SavedVariables writers
    // create or delete a file.

    // `s_fileHash` is a VC8 stdext::hash_map<std::string, FileHashEntry>:
    // the container at VAR_SFILE_HASH, its std::list at +4 (the `cont` of an
    // iterator), the pointer to the list's head node at +8
    // (VAR_SFILE_HASH_LIST_HEAD); the head's `next` is the first entry. A
    // list node is {next@+0, prev@+4, key std::string@+8, path
    // std::string@+0x24, type@+0x40}; a VC8 std::string keeps its text
    // inline at +4 while its capacity (+0x18) is below 16, else a pointer
    // to it at +4.
    VAR_SFILE_HASH = 0x00B324D4,
    VAR_SFILE_HASH_LIST = 0x00B324D8,
    VAR_SFILE_HASH_LIST_HEAD = 0x00B324DC,
    OFF_SFILE_HASH_NODE_KEY = 0x8,
    OFF_STD_STRING_BUF = 0x4,
    OFF_STD_STRING_CAPACITY = 0x18,

    // hash_map::erase(iterator) — `__thiscall(VAR_SFILE_HASH, iterator *ret,
    // void *cont, void *node)`, RET 0xC (the iterator {cont, node} goes by
    // value). Fixes the node's bucket bounds, unlinks it from the list,
    // destroys the key and path strings, frees the node and decrements the
    // list size. The engine's range erase (0x00423CB0, which RebuildHash
    // calls on the whole map) calls it once per node for any shorter range.
    FUN_SFILE_HASH_ERASE = 0x004239C0,

    // Blizzard::Streaming::ScanDirectoryForManifest — the index walk's
    // per-entry callback, `bool __cdecl(const ProcessDirParms *parms)`.
    // ProcessDirParms {pathRoot@+0, filename@+4, cookie@+8, isDir u8@+0xC};
    // the cookie is a ScanDirCookie {unused@+0 (=1), root@+4, rootLength@+8,
    // prefix@+0xC}. For a folder it recurses through ProcessDirFast with
    // `prefix` set to the folder's path relative to `root` (trailing '\');
    // for a file it inserts key `prefix + filename` (extension stripped for
    // .bz / .MPQ) unless the key is already present. Not locked itself: every
    // caller holds VAR_SFILE_HASH_LOCK.
    FUN_SFILE_SCAN_DIR_CB = 0x00424280,
    OFF_PROCESS_DIR_PARMS_FILENAME = 0x4,
    OFF_PROCESS_DIR_PARMS_COOKIE = 0x8,
    OFF_PROCESS_DIR_PARMS_IS_DIR = 0xC,
    OFF_SCAN_DIR_COOKIE_PREFIX = 0xC,

    // Blizzard::File::ProcessDirFast — `bool __cdecl(const char *dir,
    // void *cookie, void *callback, bool treatSymlinksAsFiles)`. Calls
    // `callback` once per entry of `dir` (not recursive by itself).
    FUN_FILE_PROCESS_DIR_FAST = 0x00427660,

    // Blizzard::File::IsDirectory — `bool __cdecl(const char *path)`.
    FUN_FILE_IS_DIRECTORY = 0x004281D0,
    // Blizzard::String::MakeBackslashPath — `void __cdecl(const char *src,
    // char *dst, uint32_t dstSize)`: copies, turning '/' into '\'.
    FUN_STRING_MAKE_BACKSLASH_PATH = 0x0042E400,
    // Blizzard::String::ForceTrailingSeparator — `void __cdecl(char *buf,
    // uint32_t size, char sep)`: appends `sep` unless the string ends in one.
    FUN_STRING_FORCE_TRAILING_SEPARATOR = 0x0042E4B0,

    // Index state. `s_fileHashBuilt` (u8, set by BuildFileSystemHash, cleared
    // by RebuildHash); `s_fileHashLock`, a CRITICAL_SECTION every index read
    // and write holds; `s_hashedBasePath`, the base path the last build
    // walked; the "." the build falls back to; `s_dataPath` ("Data\", the
    // second root is base root + this) and `s_dataPath2` (the locale data
    // path, walked as given when non-empty).
    VAR_SFILE_HASH_BUILT = 0x00B324A4,
    VAR_SFILE_HASH_LOCK = 0x00B324BC,
    VAR_SFILE_HASHED_BASE_PATH = 0x00B32048,
    VAR_SFILE_CURRENT_DIR = 0x009E39C8,
    VAR_SFILE_DATA_PATH = 0x00B32258,
    VAR_SFILE_DATA_PATH2 = 0x00B32150,

    // System_SFile2::FindFile — `bool __cdecl(const char *name, char *path,
    // uint32_t size, uint32_t flags, SFILE_TYPE *type, ARCHIVEREC **archive)`,
    // the resolve SFile::OpenEx (0x00424B50) opens by. The index above first
    // when `flags & 3`: a hit is a disk file (SFILE_PLAIN 0, or 1/2 for .bz and
    // .MPQ). Then the MPQs, as SFILE_OLD_SFILE (3), with `flags & 3` dropped
    // while s_checkDisk (0x00AB7B7C) is false, which SetPaths (0x00402B20)
    // makes it. A name with a drive or a "\\\\" prefix goes to OldFindFile
    // (0x00421CC0) instead, the same types. `archive` may be null.
    // CSimpleTexture::SetTexture's load (TextureCreate, flags 0x17) opens its
    // BLP and TGA with FLAGS 1 (CreateBlpSync 0x004B8910: (flags >> 1) & 1).
    FUN_SFILE_FIND_FILE = 0x00424780,
    SFILE_FIND_ON_DISK = 1,
    SFILE_TYPE_OLD_SFILE = 3,

    // --- BAG_UPDATE_DELAYED (src/bag/UpdateDelayed.cpp) ---
    //
    // "BAG_UPDATE" is event ID 0x13A (slot 0x13A in the event-name array at
    // 0x00C24EB0). Verified by imm32-scanning .text for 0x13A and classifying
    // every hit: it fires from exactly five sites in the two functions below.
    // Post-hooking both covers every BAG_UPDATE; the drain then coalesces to
    // one BAG_UPDATE_DELAYED per frame. Both live in the 0x005Dxxxx item/
    // container region (4 and 2 callers) — quiet, no known DLL touches them.

    // Item -> container resolver: `void __cdecl(int guidLo, int guidHi)`.
    // Fires BAG_UPDATE(0/-2/-4) when the changed container is the player
    // (backpack/keyring/token bag), else scans the bag-GUID cache and fires
    // BAG_UPDATE(1..11). Four of the five fire sites.
    FUN_BAG_ITEM_TO_BAG = 0x005D7070,

    // Bag-slot diff loop: `void __cdecl(void)`. Diffs the player's bag
    // descriptor fields against the cache at 0x00C23540; fires BAG_CLOSED
    // for removed bags and BAG_UPDATE for added ones, re-registering the
    // per-bag content-change callbacks. The fifth fire site.
    FUN_BAG_SLOT_DIFF = 0x005D9960,

    // `u8`, nonzero exactly while the player is in the world: set by the
    // enter-world handler FUN_00528010 (which fires PLAYER_ENTERING_WORLD),
    // cleared by the leave-world handler FUN_00528C30 (PLAYER_LEAVING_WORLD),
    // so it is false at character select and across every loading screen.
    // The engine's own "is in game" getter FUN_008C6330 reads it.
    VAR_IN_WORLD = 0x00BD0792,

    // `u8` CGGameUI::m_currentlyReloadingUI: set by the /reload path
    // (0x0052B00E) before it tears the UI down, cleared at the end of
    // CGGameUI::InitializeFrameXML (0x0052AE93) after the rebuilt UI has
    // run EnterWorld. So it is set exactly while a /reload's
    // PLAYER_ENTERING_WORLD fires; EnterWorld itself reads it (0x005280D3).
    VAR_UI_CURRENTLY_RELOADING = 0x00BD0790,

    // --- Cursor contents (src/cursor/Changed.cpp) ---
    //
    // CGGameUI's cursor globals, as Script_GetCursorInfo (0x00515200)
    // reads them and the CGGameUI::SetCursor* setters (0x00520770..
    // 0x00520DC0) write them. `VAR_CURSOR_TYPE` says which of the others
    // is live:
    //    0 empty                    7 item from an action bar or PickupItem
    //    1 bag/equipped item (GUID)  8 macro (macroID)
    //    2 money                     9 ammo slot item
    //    3 spell                    10 stabled pet (stable index)
    //    4 pet action               11 guild bank item
    //    5 merchant item            12 guild bank money
    //    6 loot item                13 equipment set (setID)
    // Types 5/7/9/11 keep the itemID in `VAR_CURSOR_VIRTUAL_ID` and their
    // source slot in `VAR_CURSOR_VIRTUAL_SLOT` (0-based merchant index for 5).
    // Script_GetCursorInfo — `int __cdecl(L)`. For a spell (type 3) it pushes
    // "companion", slot, "CRITTER"/"MOUNT" when the spell summons a critter or
    // mount, else "spell", slot, "spell"/"pet": 3 values either way.
    FUN_SCRIPT_GET_CURSOR_INFO = 0x00515200,
    CURSOR_TYPE_SPELL = 3,
    VAR_CURSOR_TYPE = 0x00BD0748,
    VAR_CURSOR_VIRTUAL_SLOT = 0x00BD0750,
    VAR_CURSOR_VIRTUAL_ID = 0x00BD0758,
    VAR_CURSOR_ITEM_GUID_LO = 0x00BD0768,
    VAR_CURSOR_ITEM_GUID_HI = 0x00BD076C,
    VAR_CURSOR_MONEY = 0x00BD079C, // copper; types 2 and 12
    VAR_CURSOR_SPELL_ID = 0x00BD07E0,
    VAR_CURSOR_PET_ACTION = 0x00BD07E4, // packed PetAction word
    VAR_CURSOR_MACRO_ID = 0x00BD07E8,
    VAR_CURSOR_STABLE_PET = 0x00BD07EC,
    VAR_CURSOR_EQUIPMENT_SET = 0x00AC80A0, // -1 when none
    // CGUIMacros::GetMacroIndexByID — `int __cdecl(uint32 macroID)`, the
    // 0-based slot, or -1. Script_GetCursorInfo adds 1 for Lua.
    FUN_MACRO_INDEX_BY_ID = 0x00564AB0,

    // --- ExportInterfaceFiles console command (src/interface/Export.cpp) ---

    // MPQ listfile enumerator (by path prefix). `void __cdecl(const char
    // *pathPrefix, EnumCb cb, void *userParam)` where
    // `EnumCb = int __cdecl(const char *fullPath, void *userParam)` — the
    // archive-relative path arrives as a STACK arg; return 0 to STOP, nonzero
    // to continue. Walks each mounted archive's `(listfile)`, prefix-filtered.
    // This wrapper auto-picks the archive selector; the macro-icon builder
    // FUN_00565840 calls it with "Interface\\Icons\\".
    FUN_MPQ_ENUM_FILES = 0x00404A80,

    // Developer-console command registrar. `int __cdecl(const char *name,
    // Handler handler, int category, const char *help)` — Handler is
    // `int __cdecl(void *unused, const char *argsText)` (argsText = text after
    // the command name, "" when bare). Stores name/help BY POINTER (must be
    // static). Dedup-safe by name (returns 0 on repeat), so calling from a
    // re-firing hook is a no-op. `category` is cosmetic (help grouping);
    // 0 = "debug".
    FUN_CONSOLE_REGISTER_COMMAND = 0x00769100,
    CONSOLE_CATEGORY_DEBUG = 0,

    // Console output. `void __cdecl(const char *line, int category)` — appends
    // one line to the console buffer; no-ops safely when the console isn't
    // active. Pass 0 for the default category.
    FUN_CONSOLE_WRITE = 0x00765270,

    // --- Frame-object Lua wrapper (src/ui/FrameObject.cpp) ---
    //
    // `FrameScript_Object::ScriptRegister(this, name)` — `__thiscall`,
    // `this` = a `CFrameScriptObject *` (any scriptable engine object:
    // frame, region, chat bubble, ...). On the FIRST call for an object
    // (refcount at this+0x04 == 0) it builds the Lua wrapper table
    // `{ [0] = lightuserdata(this) }`, gives it the FrameScript metatable,
    // `luaL_ref`s it into the registry (LUA_REGISTRYINDEX = -10000),
    // writes the refkey to this+0x08, and increments the refcount. Used to
    // hand a Lua wrapper to C++-created frames that never went through Lua
    // `CreateFrame` (default nameplates, chat bubbles). Verified at
    // FUN_00819880: reads the global lua_State (VAR_LUA_STATE), calls
    // lua_createtable (0x0084E6E0), lua_pushlightuserdata (0x0084E500),
    // luaL_ref (0x0084F6C0); 50+ xrefs incl. Script_CreateFrame
    // (FUN_0081BB20), Script_CreateFont, Script_GetClickFrame — the shared
    // base-class builder, not a per-frame-type function.
    FUN_FRAMESCRIPT_OBJECT_SCRIPT_REGISTER = 0x00819880,

    // CFrameScriptObject base layout (verified in the base ctor
    // FUN_00819830 and every push site):
    //   +0x04  Lua refcount (init 0; ScriptRegister increments). Reading
    //          `== 0` is the "engine has never exposed this to Lua" probe.
    //   +0x08  Lua registry refkey (init 0xFFFFFFFE = -2 "unregistered"
    //          sentinel; ScriptRegister overwrites with a positive ref).
    //          Pushing the frame to Lua is
    //          `lua_rawgeti(L, LUA_REGISTRYINDEX, *(int*)(frame+0x08))`.
    OFF_COBJECT_LUA_REFCOUNT = 0x04,
    OFF_COBJECT_LUA_REGISTRY_REF = 0x08,

    // --- Chat bubbles (src/chatbubble/Info.cpp) ---
    //
    // Active in-world chat bubbles (`CGChatBubbleFrame`) live on an
    // intrusive Storm TSList. Head is the global pointer below; each
    // node's forward link is at node+0x2A0 (paired back-link at +0x29C).
    // End of list is the low-bit sentinel: stop when `(node & 1) != 0`
    // or node == 0. Verified across three walk functions (FUN_0056D050
    // per-frame update, FUN_0056CF80 teardown, FUN_0056C7A0) and the ctor
    // FUN_0056CAD0 (RTTI ".?AVCGChatBubbleFrame@@", textures
    // "Interface\\Tooltips\\ChatBubble-*"). `CGChatBubbleFrame` derives
    // from CFrameScriptObject (refcount/refkey at +0x04/+0x08), so each
    // node is pushed to Lua via `UI::FrameObject::Push`. The spoken-text
    // FontString child sits at node+0x2A4 (created with the bubble as its
    // parent, so it shows up in `bubble:GetRegions()`). 1.12's list used a
    // +0x318 link; 3.3.5 differs.
    VAR_CHAT_BUBBLE_LIST_HEAD = 0x00ACE600,
    OFF_CHAT_BUBBLE_NEXT_LINK = 0x2A0,
    OFF_CHAT_BUBBLE_FONT_STRING = 0x2A4, // CSimpleFontString *

    // --- zlib (src/encoding/Compress.cpp) ---
    //
    // The client statically links zlib 1.2.2. All entry points are
    // __cdecl (caller-cleaned) in this build — NOT the __fastcall the
    // 1.12 sibling used. Verified at deflateInit2_ (0x00864DC0):
    // standard EBP frame, every arg read from [EBP+N] (no ECX/EDX),
    // `version[0] == '1'` + `stream_size == 0x38` gate returning
    // Z_VERSION_ERROR (-6), zlib windowBits sign/gzip handling, plain
    // RET epilogues; and deflateEnd (0x00863E50): validates the deflate
    // state magic (0x2A/0x71/0x29A) and frees via strm->zfree. inflate
    // (0x00865270) loads the zlib inflate error strings. Anchored on the
    // " deflate 1.2.2 Copyright ... " / z_errmsg literals.
    //
    // Signatures (all __cdecl):
    //   int deflateInit2_(strm, level, method, windowBits, memLevel,
    //                     strategy, version, stream_size)
    //   int deflate(strm, flush)
    //   int deflateEnd(strm)
    //   int inflateInit2_(strm, windowBits, version, stream_size)
    //   int inflate(strm, flush)
    //   int inflateEnd(strm)
    // Format selection rides on windowBits: Zlib = 15, Gzip = 31,
    // Deflate = -15 (raw), auto-detect = 47 (decode only; Zlib or Gzip).
    FUN_ZLIB_DEFLATE_INIT2 = 0x00864DC0,
    FUN_ZLIB_DEFLATE       = 0x00863A40,
    FUN_ZLIB_DEFLATE_END   = 0x00863E50,
    FUN_ZLIB_INFLATE_INIT2 = 0x00865080,
    FUN_ZLIB_INFLATE       = 0x00865270,
    FUN_ZLIB_INFLATE_END   = 0x00866660,
    // The version C-string ("1.2.2") the *Init2_ functions check the
    // passed version's first byte against (mismatch → Z_VERSION_ERROR).
    // Callers pass this same pointer through.
    VAR_ZLIB_VERSION_STRING = 0x00A3B558,
    ZLIB_STREAM_SIZE = 0x38, // sizeof(z_stream), 1.2.2 32-bit build

    // --- Virtual XML templates (src/xml/Templates.cpp) -------------------------
    //
    // The store that backs `inherits=` and `C_XMLUtil.*`. Every
    // `<Frame virtual="true">` (etc.) the XML loader parses is registered into a
    // Storm hash table by name via FUN_00813be0 (strings "Virtual object named
    // %s already exists" / "-- Added virtual frame %s"); the CreateFrame-from-XML
    // builder FUN_00812fa0 and the top-level file loader FUN_00813ee0 read it
    // back through the generic Storm lookup. So it's the authoritative template
    // list — fonts live in a separate registry (DAT_00D3F6E8, the frame-type
    // factory table) and are correctly excluded.
    //
    // Storm hash table object at VAR_XML_TEMPLATE_OBJECT. Its bucket-array
    // pointer is at +0x1C (VAR_XML_TEMPLATE_TABLE, 0 until first allocation) and
    // its bucket-count mask at +0x24 (VAR_XML_TEMPLATE_MASK, 0xFFFFFFFF until the
    // first template registers). Layout confirmed against the lookup FUN_0055F4D0.
    VAR_XML_TEMPLATE_OBJECT = 0x00D3F6C0,
    VAR_XML_TEMPLATE_TABLE = 0x00D3F6DC,
    VAR_XML_TEMPLATE_MASK = 0x00D3F6E4,
    // Bucket struct (0xC bytes): { linkOffset@+0x0, ?@+0x4, chainHead@+0x8 }.
    // A node's next pointer is at `*(node + linkOffset + 4)`; the tail sentinel
    // has its low bit set (chain ends on `(ptr & 1) != 0`). Identical to 1.12.
    XML_TEMPLATE_BUCKET_STRIDE = 0xC,
    OFF_XML_TEMPLATE_BUCKET_LINKOFF = 0x0,
    OFF_XML_TEMPLATE_BUCKET_HEAD = 0x8,
    // Registry node payload: hash @+0x0, template name string @+0x14, parsed
    // definition XML node @+0x18 (virtual flag @+0x1C, in-progress byte @+0x20 —
    // unused here). Confirmed in FUN_00813be0 (writes) and FUN_0055F4D0 (reads).
    OFF_XML_TEMPLATE_NODE_NAME = 0x14,
    OFF_XML_TEMPLATE_NODE_DEF = 0x18,
    // Parsed XML element node. Unlike 1.12 (tag @+0x8, child @+0x4, sibling
    // @+0x1C) the 3.3.5 node is larger: tag-name string ("Frame" / "Button" /
    // …) @+0x14 — this is the frame "type" — first child @+0x8, next sibling
    // @+0x34. Derived from the XML builder FUN_00812fa0 (`*(node+0x14)` type),
    // the <Size> parser FUN_00815740 (`*(node+8)` first child), and the file
    // loader FUN_00813ee0 (`*(node+0x34)` sibling walk).
    OFF_XML_NODE_TAG = 0x14,
    OFF_XML_NODE_CHILD = 0x8,
    OFF_XML_NODE_SIBLING = 0x34,
    // XML node's by-name attribute accessor. `__thiscall(node, name) -> value
    // string` (null if absent); attributes are 0x18-byte entries at node+0x28,
    // count at node+0x24 (name @entry+0x8, value @entry+0x14). FUN_00814730.
    FUN_XML_NODE_GET_ATTRIBUTE = 0x00814730,
    // Generic Storm hash lookup-by-name. `__thiscall(table, name) -> node`, 0 if
    // unregistered (hash + case-insensitive compare). Pass VAR_XML_TEMPLATE_OBJECT
    // for the template table; the returned node's def is at +0x18. FUN_0055F4D0.
    FUN_STORM_HASH_LOOKUP = 0x0055F4D0,

    // --- XML loader features (src/xml/) -----------------------------------------
    //
    // CStatus::Add — vtable slot +0x0C, `void __cdecl(status, int level, const
    // char *fmt, ...)`; the loaders log their warnings at level 1 ("Couldn't
    // find inherited node: %s", CSimpleFrame::LoadXML 0x004932C0).
    VTBL_XML_STATUS_ADD = 0x0C,
    XML_STATUS_WARNING = 1,
    // SStrToFloat — `float __stdcall(const char *)`, ret 4: the loaders' number
    // read (CSimpleFrame::LoadXML's `alpha`, `depth`).
    FUN_SSTR_TO_FLOAT = 0x0076FB80,
    // CLayoutFrame::LoadXML — `__thiscall(layout, XMLNode *, CStatus *)`, ret 8:
    // <Size>, `setAllPoints` and <Anchors>, run first by CScriptRegion::LoadXML
    // (0x00488670) for frames, textures and font strings alike. Each <Anchor>
    // goes through FUN_LAYOUT_SET_POINT(layout, point, relative, relativePoint,
    // x, y, 0), the relative `relativeTo` or else the layout parent, and the
    // rect is resolved at the end. Xml::RelativeKey hooks it.
    FUN_LAYOUT_LOAD_XML = 0x0048B2D0,
    // StringToFramePoint — `int __cdecl(const char *, int *point)`: 1 and the
    // FRAMEPOINT for a point name (case-insensitive), else 0.
    FUN_STRING_TO_FRAME_POINT = 0x00814ED0,
    // XML dimension read — `bool __cdecl(XMLNode *, float *x, float *y, CStatus
    // *)`: the node's `x`/`y` or its <AbsDimension>/<RelDimension>, in DDC. The
    // anchor loader reads an anchor's <Offset> child with it, else the anchor.
    FUN_XML_READ_DIMENSION = 0x00815740,
    // CSimpleFrame::LoadXML (FUN_SIMPLEFRAME_LOAD_XML) is the base every frame
    // type's loader calls first. For each `inherits` name it loads the template
    // through the layout's own LoadXML (VTBL_LAYOUT_LOAD_XML), so the hook sees
    // every node of a frame, the templates' before the frame's own. The frame
    // is the layout - OFF_FRAME_LAYOUT. Its <Scripts> go through
    // CSimpleFrame::LoadXML_Scripts 0x0048FEF0: for each element,
    // GetScriptByName (VTBL_FRAME_GET_SCRIPT_BY_NAME) gives the slot, the old
    // ref is unref'd, and the slot gets the body's or `function`'s ref (0 for
    // neither) with taint 0.

    // ---- Frame XML attributes (src/xml/NativeSetters.cpp, src/frame/UseParentLevel.cpp)
    //
    // CSimpleFrame::SetFrameScale — `bool __thiscall(frame, float scale, bool
    // force)`, ret 8, in AL: Script_SetScale's setter (0x0049F820, which refuses
    // a scale <= 0 first). A scale of 0, or one within 2^-22 of the current
    // without force, changes nothing.
    FUN_FRAME_SET_FRAME_SCALE = 0x0048F580,
    // CSimpleFrame::m_dragButtons: the mouse-button bits Script_RegisterForDrag
    // (0x004A0E20) stores, each name through FUN_STRING_TO_MOUSE_BUTTON.
    OFF_FRAME_DRAG_BUTTONS = 0x118,
    // CSimpleFrame::SetFrameLevel — `__thiscall(frame, int level, int
    // shiftChildren)`, ret 8: a negative level is 0, the frame moves by at
    // most +128, and with shiftChildren each child in the same strata moves by
    // the same delta through a direct call to itself. SetParent (parent level
    // + 1), Script_SetFrameLevel and the frame loader's `frameLevel` call it.
    FUN_FRAME_SET_FRAME_LEVEL = 0x004910A0,
    // SetUsingParentLevel (ours; the bit 4.3.4 uses for the same thing).
    FRAME_FLAG_USE_PARENT_LEVEL = 0x100000,

    // ---- <MaskTexture> in frame layers (src/xml/Layers.cpp) -------------------
    //
    // CSimpleFrame::LoadXML_Layers — `__thiscall(frame, XMLNode *layers,
    // CStatus *)`, ret 8: for each <Layer>, `level` through
    // FUN_STRING_TO_DRAW_LAYER (default DRAWLAYER_ARTWORK), then each <Texture>
    // and <FontString> built by its loader and placed with SetFrame(frame,
    // level, the region's shown bit); any other child warns "Frame %s: Unknown
    // child node in %s element: %s".
    FUN_SIMPLEFRAME_LOAD_XML_LAYERS = 0x0048F1F0,
    // LoadXML_Texture / LoadXML_String — `CSimpleRegion *__cdecl(XMLNode *,
    // CSimpleFrame *, CStatus *)`: a new region of the frame, through its
    // PreLoadXML, LoadXML and PostLoadXML.
    FUN_XML_LOAD_TEXTURE = 0x00815F40,
    FUN_XML_LOAD_FONTSTRING = 0x00815FA0,
    // CSimpleRegion::SetFrame — `__thiscall(region, CSimpleFrame *, uint
    // drawLayer, int shown)`, ret 0xC.
    FUN_REGION_SET_FRAME = 0x00487ED0,

    // ---- SetTexture wrap modes (src/texture/Wrap.cpp) -----------------------
    //
    // CSimpleTexture::SetTexture(file, wrapU, wrapV, filter, mode)
    // (FUN_SIMPLETEXTURE_SET_TEXTURE_FILE) returns 1 at once when TextureIsSame
    // — `int __cdecl(HTEXTURE, const char *file)`: the name, its extension cut,
    // against the texture's (case-insensitive), flags not compared.
    FUN_TEXTURE_IS_SAME = 0x004B53A0,
    // CTexture::m_gxTexFlags, the CGxTexFlags it was made with: filter in bits
    // 0..2 (EGxTexFilter: nearest 0, linear 1, trilinear 4), wrapU bit 3,
    // wrapV bit 4 (CGxTexFlags ctor FUN_TEXTURE_FLAGS_INIT).
    OFF_TEXTURE_GX_FLAGS = 0x58,
    GXTEX_FLAG_WRAP_U = 0x08,
    GXTEX_FLAG_WRAP_V = 0x10,
    GXTEX_FILTER_NEAREST = 0,
    GXTEX_FILTER_LINEAR = 1,
    GXTEX_FILTER_TRILINEAR = 4,
    // CSimpleTexture::s_textureFilterMode: the filter Script_SetTexture
    // (0x0048C6F0) and the XML texture loader pass.
    VAR_SIMPLETEXTURE_FILTER_MODE = 0x00AC0F00,

    // ---- Script bindings and intrinsic frame types -------------------------
    //      (src/frame/ScriptBindings.cpp, src/xml/Intrinsics.cpp)
    //
    // The Frame methods Script_SetScript, Script_GetScript, Script_HookScript —
    // `int __cdecl(L)`: each resolves the slot through GetScriptByName
    // (VTBL_FRAME_GET_SCRIPT_BY_NAME). SetScript unrefs the slot's handler and
    // stores luaL_ref of arg 3 with lua_tainted; GetScript makes the slot's
    // taint the caller's and pushes it; HookScript stores arg 3 in an empty
    // slot, or a FrameScript_HookWrapper over (old, hook) with the slot's taint.
    FUN_SCRIPT_FRAME_SETSCRIPT = 0x0049EC80,
    FUN_SCRIPT_FRAME_GETSCRIPT = 0x0049EB70,
    FUN_SCRIPT_FRAME_HOOKSCRIPT = 0x0049EDB0,
    // FrameXML's frame-type table (TSHashTable<FrameFactoryNode, HASHKEY_STRI>,
    // looked up with FUN_STORM_HASH_LOOKUP): each node's factory at +0x18.
    VAR_FRAMEXML_FACTORIES = 0x00D3F6E8,
    OFF_FRAMEXML_FACTORY_FN = 0x18,
    // XMLNode::m_parent, and XMLNode::Detach — `__thiscall(node)`: unlinks the
    // node from its parent's children (clearing its parent and next sibling).
    OFF_XML_NODE_PARENT = 0x04,
    FUN_XMLNODE_DETACH = 0x00814650,
    // CSimpleFrame::LoadXMLInheritance — `__thiscall(frame, XMLNode *, CStatus
    // *)`, ret 8: each `inherits` template's (through itself, under its taint),
    // then the node's <Frames>, each through FUN_XML_FRAME_BUILD. PostLoadXML
    // calls it once per frame, before OnLoad.
    FUN_SIMPLEFRAME_LOAD_XML_INHERITANCE = 0x0048F400,

    // --- Combat log (src/combatlog/CurrentEventInfo.cpp) -----------------------
    //
    // Backing for `CombatLogGetCurrentEventInfo()`. 3.3.5 fires
    // COMBAT_LOG_EVENT_UNFILTERED with the event's fields as its Lua arguments and
    // has no stored "current event" record to read back — so we snapshot the
    // payload as the engine builds it.
    //
    // FUN_CLEU_BUILD_ARGS is the per-entry combat-log argument builder,
    // `int __thiscall(entry, lua_State *L)`: it pushes the payload onto L
    // (timestamp, subEvent, sourceGUID, sourceName, sourceFlags, destGUID,
    // destName, destFlags, then the sub-event-specific values) and returns the
    // number of values pushed. Called once per entry from the combat-log queue
    // flush (FUN_0074f910), whose output is dispatched to both COMBAT_LOG_EVENT
    // (event id 0x236) and COMBAT_LOG_EVENT_UNFILTERED (0x237). Hooked post to
    // copy the freshly-pushed top-N values into a persistent capture table, then
    // returned untouched so the engine still dispatches them. Exposed for a raw
    // pointer hook as `__fastcall(entry /*ecx*/, edx_unused, L)` — same register
    // layout as the __thiscall (verified at the call site: `MOV ECX,[entry];
    // PUSH L; CALL`, callee-cleaned).
    FUN_CLEU_BUILD_ARGS = 0x0074E290,
    // Script_CombatLogGetCurrentEntry, `int __cdecl(lua_State *L)`: the other
    // caller of FUN_CLEU_BUILD_ARGS, for the combat-log cursor entry. Hooked so
    // its payload isn't taken for the current event.
    FUN_SCRIPT_COMBAT_LOG_GET_CURRENT_ENTRY = 0x0074F2B0,
    // Bits of a 3.3.5 combat-log unit flags value that hold the raid target
    // icon (COMBATLOG_OBJECT_RAIDTARGET1..8 = 0x00100000..0x08000000). Shifted
    // down they are the 0x01..0x80 raid-flags value.
    CLEU_RAID_TARGET_MASK = 0x0FF00000,
    CLEU_RAID_TARGET_SHIFT = 20,

    // --- Combat log name wait (src/combatlog/NameWait.cpp) ---------------------
    //
    // Each combat-log entry names its source and dest units (and an item for
    // ENCHANT_APPLIED / ENCHANT_REMOVED / SPELL_DURABILITY_DAMAGE, via
    // SetExecuteItem). A name not in the client cache is queried from the server
    // and the entry waits for the reply, holding a bit per name in its pending
    // mask (source 0x1, dest 0x2, item 0x4); meanwhile the name field holds the
    // UNKNOWNOBJECT string. Entries dispatch strictly in order: the queue head
    // (VAR_COMBAT_LOG_QUEUE_HEAD, `s_pendingEntries`) is the first entry not yet
    // fired, and dispatch only resumes when the head's mask clears (the cache
    // callback FUN_0074FE90 calls FUN_COMBAT_LOG_SEND_EVENTS) or when the queue
    // was empty as an entry arrives (QueueCombatLogEntry FUN_0074FF20). The
    // caches send each query once and never time out, so a reply the server
    // never sends holds the head, and every entry behind it, until logout.
    // Recycling an aged-out head (FUN_00750390) moves the head on without
    // resuming dispatch.
    //
    // CombatLogEntry*, null while every entry has fired. Read at QueueCombatLogEntry.
    VAR_COMBAT_LOG_QUEUE_HEAD = 0x00CA1394,
    // s_pendingData: TSList {int linkOffset (0); TSLink terminator {prevLink,
    // next}} of the names still awaited, one node per (entry, name). `next` is
    // the first node, or the terminator tagged with bit 0 (or 0) at the end; a
    // node's next is at node+4. Walked by CancelPendingCallbacks.
    //   +0x08 CombatLogEntry *entry
    //   +0x10 uint64 guid    (the key, for a player's name)
    //   +0x18 int32 id       (the key otherwise: pet number, creature,
    //                         game object or item entry)
    //   +0x1C int32 type     (1 player, 2 pet, 3 creature, 4 game object, 5 item)
    VAR_COMBAT_LOG_PENDING_NAMES = 0x00ADB950,
    OFF_CLPN_ENTRY = 0x08,
    OFF_CLPN_GUID = 0x10,
    OFF_CLPN_ID = 0x18,
    OFF_CLPN_TYPE = 0x1C,
    // The caches those names come from, and each one's DBCache::Invalidate. On
    // a request not yet answered Invalidate is DenyItem: every waiter's callback
    // runs with success = false (the combat log's, FUN_0074FE90, clears the
    // name's pending bit and resumes dispatch if the entry is the head) and the
    // request is deleted, so the next lookup queries the server again. The
    // player-name one is `__thiscall(cache, uint32 guidLo, uint32 guidHi)`, ret
    // 8; the others `__thiscall(cache, int32 id)`, ret 4. Cache addresses from
    // CancelPendingCallbacks' switch (jump table 0x0075037C); each Invalidate
    // from a caller with the cache in ECX (pet: ResolveName 0x0074F80D; item:
    // 0x007079BB) or the cache's vtable slot 0, InvalidateIntKey, whose thunk
    // jumps to it (creature: vtable 0x00A29AF4 -> 0x0067B4F0; game object:
    // vtable 0x00A29B28 -> 0x0067B5F0). The player-name and item caches are
    // VAR_PLAYER_NAME_CACHE and VAR_ITEMDB_CACHE.
    VAR_CREATURE_CACHE = 0x00C5D690,
    VAR_GAMEOBJECT_CACHE = 0x00C5D718,
    VAR_PET_NAME_CACHE = 0x00C5DB58,
    FUN_PLAYER_NAME_CACHE_INVALIDATE = 0x0067A430,
    FUN_PET_NAME_CACHE_INVALIDATE = 0x0067A940,
    FUN_CREATURE_CACHE_INVALIDATE = 0x00679E90,
    FUN_GAMEOBJECT_CACHE_INVALIDATE = 0x0067AEE0,
    FUN_ITEM_CACHE_INVALIDATE = 0x0067A170,
    // FrameTime::s_curTimeMs, uint32 ms: this frame's time. QueueCombatLogEntry
    // stores `it - timeOffset` as the entry's timestamp (timeOffset is 0 except
    // for SMSG_COMBAT_LOG_MULTIPLE's back-dated entries).
    VAR_FRAME_TIME_MS = 0x00CD76AC,
    OFF_CLE_TIMESTAMP = 0x08,    // uint32 ms, VAR_FRAME_TIME_MS's clock
    OFF_CLE_PENDING_MASK = 0x10, // uint32, the names still awaited
    OFF_CLE_SOURCE_GUID = 0x18,  // uint64
    OFF_CLE_DEST_GUID = 0x30,    // uint64
    // CombatLogEntry::CancelPendingCallbacks — `void __thiscall(entry)`: cancels
    // and frees the entry's outstanding cache callbacks. It leaves the mask alone,
    // and the cache requests stay outstanding.
    FUN_CLE_CANCEL_PENDING_CALLBACKS = 0x00750270,
    // CheckToSanitizeUnitLowGuid — `void __stdcall(uint64 *guid)`, ret 4: the
    // GUID fixup the engine applies to an entry before the head dispatches it.
    FUN_CLE_SANITIZE_GUID = 0x0074D210,
    // SendCombatLogEvents — `void __cdecl()`: fires the head and each entry after
    // it until one still waits (it becomes the head) or the queue ends (head null).
    // Requires a non-null head with a clear mask.
    FUN_COMBAT_LOG_SEND_EVENTS = 0x0074F910,

    // --- Friend / ignore list (src/friendlist/) --------------------------------
    //
    // The contact-list singleton (`DAT_00c79f98`), null before login. Friends
    // are inline entries from offset 0 (stride 0x220, 100 slots); the ignore
    // list is a GUID array at +0xD490 (stride 0x10, 50 slots). Both lists are
    // contiguous and end at the first zero GUID — the engine's own counters
    // (FUN_006B34A0 friends, FUN_006B3630 ignores) walk to the first zero GUID
    // and cap at the slot count. Entry layout lives in src/friendlist/FriendList.h;
    // all of it read out of Script_GetFriendInfo (FUN_006B4130),
    // Script_GetNumFriends (FUN_006B4060), Script_GetIgnoreName (FUN_006B4620)
    // and Script_IsIgnored (FUN_006B6C60).
    VAR_SOCIAL_SYSTEM = 0x00C79F98,

    // Set a friend's note — `void __thiscall(social, uint32_t guidLo, uint32_t
    // guidHi, const char *notes)`. Finds the entry by GUID (no-op when absent),
    // SStrCopy's `notes` into its inline note buffer (0x200 cap), fires the
    // friends-list-changed event (0x156), then sends CMSG_SET_CONTACT_NOTES
    // (opcode 0x6B: guid, note). What Script_SetFriendNotes (FUN_006B7C90) calls
    // for its index form; its name form (FUN_006B6F70) is a name walk into the
    // same call plus an error toast on a miss. `notes` must be non-null.
    FUN_SOCIAL_SET_FRIEND_NOTES = 0x006B5540,

    // Name -> GUID resolver Script_IsIgnored uses: `bool __cdecl(const char *s,
    // uint32_t out[2])` (result in AL). Looks `s` up by name in the player name
    // cache (VAR_PLAYER_NAME_CACHE), else resolves it as a unit token ("target",
    // "party1", …). Returns false when neither matches — a player the client has
    // never seen resolves to nothing. FUN_004FB580.
    FUN_NAME_TO_GUID = 0x004FB580,

    // Player name cache record (FUN_PLAYER_NAME_CACHE_GET), beyond the name /
    // realm offsets above: gender (0 male, 1 female) and class ID, as read by the
    // engine's gendered class-name picker FUN_0071A590 (`*(rec+0x144)`,
    // `*(rec+0x148)`).
    OFF_PLAYER_NAME_REC_GENDER = 0x144,
    OFF_PLAYER_NAME_REC_CLASS = 0x148,

    // ChrClasses.dbc client store — same `[min, max]`-bounded index-table shape
    // as the ChrRaces store above (max, min = max+4, index-table = min+0x10).
    // Verified in Script_UnitClassBase (FUN_00610040): `classID in
    // [DAT_00ad3414, DAT_00ad3410]`, record = `*(DAT_00ad3424 + (classID-min)*4)`,
    // and it returns `*(rec+0x10)` (Name) then `*(rec+0x1C)` (Filename). The
    // gendered variants: FUN_007159E0 picks NameMale `+0x18` for gender 0 and
    // NameFemale `+0x14` for gender 1, falling back to the other, then to Name.
    VAR_CHRCLASSES_DBC_MAX_INDEX = 0x00AD3410,
    VAR_CHRCLASSES_DBC_MIN_INDEX = 0x00AD3414,
    VAR_CHRCLASSES_DBC_INDEX_TABLE = 0x00AD3424, // ptr to array of record ptrs
    OFF_CHRCLASSES_NAME = 0x10,
    OFF_CHRCLASSES_NAME_FEMALE = 0x14,
    OFF_CHRCLASSES_NAME_MALE = 0x18,
    OFF_CHRCLASSES_FILENAME = 0x1C,
    // Flags; bit 0x8 = slot 18 is a relic slot (Libram / Idol / Totem /
    // Sigil). Script_UnitHasRelicSlot (0x00611330) tests exactly this.
    OFF_CHRCLASSES_FLAGS = 0x24,
    CHRCLASSES_FLAG_RELIC_SLOT = 0x8,

    // InventoryUpdate — the engine's field observer for the player's
    // inventory-slot GUIDs: `int __cdecl(uint32 guidLo, uint32 guidHi,
    // uint32 fieldOffset, uint32 count, const void *value, void *param)`.
    // Runs once per changed slot field; slot (0-based) = (fieldOffset -
    // INV_SLOT_FIELD_FIRST) / 8. For slots 0..18 it fires
    // PLAYER_EQUIPMENT_CHANGED.
    FUN_INVENTORY_UPDATE = 0x006DEDD0,
    INV_SLOT_FIELD_FIRST = 0x2C0,

    // Packet_Group_9 — the player's shared packet handler, `int __cdecl(void
    // *param, uint32 msgId, uint32 time, CDataStore *msg)`, a switch on
    // msgId; registered for SMSG_BINDPOINTUPDATE (0x155), 0x157,
    // SMSG_PLAYERBOUND (0x158) and SMSG_ITEM_PUSH_RESULT (0x166) among others
    // (registrations at 0x006E883D..). net/PlayerPacket.cpp owns its hook.
    // Its SMSG_PLAYERBOUND case plays the bind sound and prints "<area> is
    // now your home." The server sends that packet only from the bind spell
    // effect, right after the SMSG_BINDPOINTUPDATE carrying the new bind.
    // Its SMSG_ITEM_PUSH_RESULT case reads: the player GUID (u64), received,
    // created and show-in-chat (u32 each), the bag (u8), the slot, the item
    // ID, its suffix factor, its random property, the count and the count
    // carried (u32 each), then calls OnItemPushResult (0x00523900): ITEM_PUSH
    // and the loot chat line. The bag is 0xFF for the player's own slots (the
    // slot is then a player inventory slot), else the player inventory slot
    // holding the bag (the slot is then 0-based in the bag). The slot is
    // 0xFFFFFFFF when the items went onto existing stacks (AzerothCore
    // Player::SendNewItem). The server sends it before the update that puts
    // the item in place.
    FUN_PACKET_PLAYER_GROUP_9 = 0x006E2E90,

    // CGUnit_C::m_sheatheState — the drawn weapon, 0-based (0 sheathed, 1
    // melee, 2 ranged). Written by CGUnit_C::SetSheatheState (0x00736D30,
    // which also moves the old value to m_previousSheatheState at +0xB58)
    // and read by CGPlayer_C::ToggleSheathe to pick the next state.
    OFF_UNIT_SHEATH_STATE = 0xB5C,

    // CGUnit_C's cast and channel: the Spell.dbc ID and the start and end on
    // OsGetAsyncTimeMs's clock, uint32 each. Script_UnitCastingInfo
    // (0x00611DF0) and Script_UnitChannelInfo (0x00612090) report a cast
    // while the spell's record exists and `(int)(now - end) < 0`, and push
    // these times as their startTime and endTime.
    OFF_UNIT_CASTING_SPELL_ID = 0xA6C,
    OFF_UNIT_CAST_START_MS = 0xA78,
    OFF_UNIT_CAST_END_MS = 0xA7C,
    OFF_UNIT_CHANNEL_SPELL_ID = 0xA80,
    OFF_UNIT_CHANNEL_START_MS = 0xA84,
    OFF_UNIT_CHANNEL_END_MS = 0xA88,

    // CGUnit_C::m_castingObject — the GUID (lo, hi) the cast at
    // OFF_UNIT_CASTING_SPELL_ID is aimed at: the object target of its
    // SMSG_SPELL_START, 0 for a self or ground cast. Written with the spell ID by
    // SetUICastingSpell (0x0072AB60) and SetUICastingDirect (0x0072AC50); never
    // cleared, so read it only while the cast is in progress.
    OFF_UNIT_CASTING_OBJECT = 0xA70,
    // UNIT_FIELD_CHANNEL_OBJECT in the unit descriptor (`unit +
    // OFF_UNIT_DESCRIPTOR`, index 14): the GUID the unit's channel is aimed at.
    OFF_UNIT_FIELD_CHANNEL_OBJECT = 0x38,

    // The cast setters, `void __thiscall`. Each writes the unit's cast or
    // channel above and clears the other, and its caller then fires
    // UNIT_SPELLCAST_START / UNIT_SPELLCAST_CHANNEL_START:
    //   SetUICastingSpell(int spellID, const WOWGUID *target, int castTimeMs),
    //     ret 0xC, from StartSpellCastVisuals (0x00805330, SMSG_SPELL_START);
    //   SetUIChannelSpell(int spellID, int durationMs), ret 8, from
    //     MSG_CHANNEL_START (0x00801C90);
    //   SetUICastingDirect(int spellID, const WOWGUID *target, uint32 startMs,
    //     uint32 endMs), ret 0x10, and SetUIChannelDirect(int spellID, uint32
    //     startMs, uint32 endMs), ret 0xC, from SMSG_UNIT_SPELLCAST_START
    //     (0x008020C0): a cast already in progress.
    // For the target and the focus (the first two also for an arena opponent,
    // FUN_ARENA_OPPONENT_INDEX) each then runs FUN_UNIT_PROCESS_CAST_NOT_INTERRUPTIBLE.
    FUN_UNIT_SET_UI_CASTING_SPELL = 0x0072AB60,
    FUN_UNIT_SET_UI_CHANNEL_SPELL = 0x0072AD20,
    FUN_UNIT_SET_UI_CASTING_DIRECT = 0x0072AC50,
    FUN_UNIT_SET_UI_CHANNEL_DIRECT = 0x0072AE00,

    // The notInterruptible UnitCastingInfo and UnitChannelInfo return:
    // CGUnit_C::IsCastNotInterruptible — `bool __thiscall(unit)`, AL — reads
    // bit 0x8 of CGUnit_C::m_clientFlags2 (+0xA34), and answers false while
    // the player knows no interrupt or silence (CGSpellBook's school masks,
    // 0x00BE8DA8..0x00BE8DB4). CGUnit_C::ProcessCastNotInterruptible — `bool
    // __thiscall(unit, const SpellRec *spell)`, ret 4, AL — sets the bit
    // again from the spell (its AttributesEx7 0x2000, its PreventionType),
    // the player's masks and the unit's immunities (the masks a
    // SMSG_SPELL_START can carry, +0xA64 / +0xA68, and its immunity auras),
    // and returns it; with no interrupt or silence known it returns true and
    // leaves the bit clear. Any unit works. The engine runs it only for the
    // target, the focus and arena opponents: in the cast setters above, in
    // CGGameUI::Target (0x00524BF0), and in OnAuraUpdate
    // (FUN_CGUNIT_ON_AURA_UPDATE) after an aura is added or removed during a
    // PreventionType-silence cast, which then fires
    // EVENT_UNIT_SPELLCAST_NOT_INTERRUPTIBLE or _INTERRUPTIBLE through
    // FUN_SCRIPT_SEND_UNIT_SIGNAL when the answer changed (0x0072FDBB).
    FUN_UNIT_IS_CAST_NOT_INTERRUPTIBLE = 0x0071AB20,
    FUN_UNIT_PROCESS_CAST_NOT_INTERRUPTIBLE = 0x007262E0,
    EVENT_UNIT_SPELLCAST_INTERRUPTIBLE = 0x14E,
    EVENT_UNIT_SPELLCAST_NOT_INTERRUPTIBLE = 0x14F,

    // CGBattlefieldInfo::GetArenaOpponentIndex — `int __cdecl(const WOWGUID
    // *guid, uint32_t *index)`: 1 and the 0-based arenaN index when `guid` is
    // one of the five arena opponents, else 0.
    FUN_ARENA_OPPONENT_INDEX = 0x006CF670,

    // CGUnit_C::GetShapeshiftForm — `uint32_t __thiscall(this)`, no stack
    // args. Returns the SpellShapeshiftForm.dbc ID (byte 3 of
    // UNIT_FIELD_BYTES_2, descriptor +0x1D3), or 0 while
    // CGUnit_C::m_shapeshiftSuppressed (+0x9F4) is set: CancelShapeshift
    // sets it to hide the form at once, and the server's form update clears
    // it. The stance bar's active-form check reads the form through it.
    FUN_UNIT_GET_SHAPESHIFT_FORM = 0x0071AF70,

    // CGUnit_C::GetUnitTitle — `const char *__thiscall(this)`, no stack args.
    // The creature subtitle ("Innkeeper") from the unit's creature-cache record
    // (CGUnit_C::m_creatureCacheEntry, +0x964, then CreatureStats_C +0x04), or
    // null when there is no record yet, the subtitle is empty, or the unit has
    // UNIT_FIELD_PETNUMBER set. The unit tooltip (CGTooltip unit builder) calls
    // it for non-player units and prints the result under the name.
    FUN_UNIT_GET_TITLE = 0x00719950,

    // CGUnit_C::GetCreatureType — `int32_t __thiscall(this)`, no stack args.
    // The unit's CreatureType.dbc ID: the active shapeshift form's creature
    // type when it has one, else the creature-cache record's type, else the
    // race's (ChrRaces) type; 0 when none applies. Script_UnitCreatureType
    // (0x00611780) turns it into the localized name.
    FUN_UNIT_GET_CREATURE_TYPE = 0x0071F300,

    // CGMerchantInfo::GetRepairCost — `int32_t __cdecl(CGItem_C *item)`. The
    // item's repair cost in copper (CGItem_C::GetRepairCost, 0x00708540: 0 for
    // broken, unrepairable, full-durability, or uncached items), less the
    // reputation discount of the merchant whose window is open
    // (CGMerchantInfo::m_merchant). GameTooltip:SetInventoryItem returns it
    // as its third value.
    FUN_MERCHANT_GET_REPAIR_COST = 0x00584B20,

    // CGContainer_C::GetFreeSlots — `int32_t __thiscall(this)`: the bag's slot
    // count less its occupied CONTAINER_FIELD_SLOT entries.
    // CGItem_C::GetBagFamily — `uint32_t __thiscall(this)`: the item's
    // ItemStats bagFamily (0 = general purpose; 0 too when uncached). Both are
    // what Script_GetContainerNumFreeSlots (0x005D7590) returns for a bag.
    FUN_CONTAINER_GET_FREE_SLOTS = 0x007069E0,
    FUN_ITEM_GET_BAG_FAMILY = 0x007072B0,

    // Spell_C_CancelAura — `void __cdecl(const SpellRec *spell, CGUnit_C *unit,
    // int auraSlot)`. Cancels `unit`'s aura in `auraSlot` (an index into the
    // CGUnit aura array): CMSG_CANCEL_AURA for the player — or the
    // companion-dismiss / mount path those auras need — and CMSG_PET_CANCEL_AURA
    // for a pet. `spell` is a Spell.dbc record copy (FUN_DBC_COPY_RECORD).
    // Script_CancelUnitBuff's own-player path calls it.
    FUN_SPELL_CANCEL_AURA = 0x00802F80,
    // OBJECT_FIELD_TYPE — the object's TYPEMASK bits, in the object fields
    // (`[obj + OFF_OBJECT_DESCRIPTORS]`).
    OFF_OBJECT_FIELD_TYPE = 0x08,
    TYPEMASK_PLAYER = 0x10,

    // Script_UnitGUID — `int __cdecl(L)`. Resolves the token through
    // Script_GetGUIDFromToken (0x0060ABF0), whose "player" branch reads the
    // player object, so it returns nil until the object manager has created
    // it from the server's first object update.
    FUN_SCRIPT_UNIT_GUID = 0x0060E630,

    // CGlueMgr::GetActive — `uint64_t __cdecl()` (EDX:EAX). The character
    // char select logged in as: set when entering the world and sent in
    // CMSG_PLAYER_LOGIN, kept for the session (the per-character account
    // data reads it in-game). A main-thread TLS slot, read from Lua code.
    FUN_GLUEMGR_GET_ACTIVE_CHARACTER = 0x004D80A0,
    OPCODE_SMSG_PLAYERBOUND = 0x158,
    OPCODE_SMSG_ITEM_PUSH_RESULT = 0x166,

    // AreaTable.dbc client store — same shape. Verified in Script_GetFriendInfo:
    // `areaID in [DAT_00ad3144, DAT_00ad3140]`, record = `*(DAT_00ad3154 +
    // (areaID-min)*4)`; it hops once to the parent area (`*(rec+0x08)`, when
    // that ID resolves) and pushes `*(rec+0x2C)` (AreaName), so a sub-area
    // reports its zone.
    VAR_AREATABLE_DBC_MAX_INDEX = 0x00AD3140,
    VAR_AREATABLE_DBC_MIN_INDEX = 0x00AD3144,
    VAR_AREATABLE_DBC_INDEX_TABLE = 0x00AD3154, // ptr to array of record ptrs
    OFF_AREATABLE_CONTINENT_ID = 0x04, // Map.dbc id
    OFF_AREATABLE_PARENT_AREA_ID = 0x08,
    OFF_AREATABLE_NAME = 0x2C,

    // --- Texture masking (src/texture/Mask.cpp) -----------------------------
    //
    // UI textures render through CRenderBatch, not per region. CSimpleTexture's
    // draw (FUN_004847A0) only QUEUES a 0x3C-byte entry into its frame's
    // per-draw-layer batch (FUN_004846F0); the batch renderer below then packs
    // every entry into shared vertex/index buffers and issues one draw per run
    // of matching texture / blend / pixel shader.
    //
    // Batch renderer — `void __cdecl(CRenderBatch *batch)`. Runs every frame
    // for each of a frame's 5 draw-layer batches (FUN_00491E00) and for the
    // FUN_00494F30 list; the batch itself is only rebuilt when a layer is
    // dirty. Of the 0x30-byte batch it reads only:
    //   +0x0C entry count, +0x10 entry array,
    //   +0x18 font-string list and +0x24 callback list — both consumed in the
    //   tail after the textures draw (a zero / odd-tagged list is empty).
    // A zero count skips straight to that tail.
    FUN_RENDER_BATCH_DRAW = 0x00484B00,
    OFF_RENDER_BATCH_COUNT = 0x0C,
    OFF_RENDER_BATCH_ENTRIES = 0x10,
    OFF_RENDER_BATCH_FONTSTRINGS = 0x18,
    OFF_RENDER_BATCH_CALLBACKS = 0x24,
    RENDER_BATCH_SIZE = 0x30,
    // Batch entry (FUN_004846F0 writes it): [0] HTEXTURE, [1] renderable,
    // [2] blend, [3] pixel shader (the region's +0xDC), [4] vertex count,
    // [5] positions = the owning region's corner array (region+0xE0),
    // [6] texcoords, [7] colors, [8] color stride, [9] indices,
    // [10] index count, [11..14] atlas remap.
    RENDER_BATCH_ENTRY_SIZE = 0x3C,
    OFF_RENDER_ENTRY_PIXEL_SHADER = 0x0C,
    OFF_RENDER_ENTRY_POSITIONS = 0x14,
    // The renderer binds this UI vertex shader ("Shaders\Vertex\UI", one of
    // two variants picked by device capability) and pushes its transform as
    // shader constants. With both slots null it takes its own fixed-function
    // path instead (lighting/fog states off, device transforms) — the only
    // path on which fixed-function texgen applies.
    VAR_UI_VERTEX_SHADER_A = 0x00B47940,
    VAR_UI_VERTEX_SHADER_B = 0x00B47944,

    // CSimpleTexture. The vtable identifies a region as a Texture (the
    // constructor FUN_00484470 stores it; nothing derives from it).
    // Destructor `__thiscall(this, uint8_t flags)` — bit 0 frees the memory
    // back to the region pool; releases the +0xD4 HTEXTURE first.
    VTBL_SIMPLETEXTURE = 0x009EA1D8,
    FUN_SIMPLETEXTURE_DTOR = 0x00483010,
    OFF_SIMPLETEXTURE_HTEXTURE = 0xD4,
    // Corner array: 4 × (x, y, z), written verbatim from the layout rect by
    // FUN_00483220 — (left,top) (left,bottom) (right,top) (right,bottom).
    OFF_SIMPLETEXTURE_CORNERS = 0xE0,
    // Region +0xCC bit 0x10 = "shown" flag; Script Hide (FUN_0048C570) clears
    // it and calls FUN_REGION_HIDE_UPDATE `__fastcall(region)`.
    OFF_REGION_SHOWN_FLAGS = 0xCC,
    REGION_SHOWN_BIT = 0x10,
    FUN_REGION_HIDE_UPDATE = 0x00487BF0,
    // Script object registry ref (`lua_rawgeti(L, REGISTRY, obj[+0x08])`
    // pushes the Lua object — CreateTexture's own return path); +0x04 is
    // non-zero once the Lua object exists.
    OFF_SCRIPTOBJECT_LUA_REGISTERED = 0x04,
    OFF_SCRIPTOBJECT_LUA_REF = 0x08,

    // Region layout frame at region+0x20. Mirrors Script GetRect/GetLeft
    // (FUN_0049CE50 / FUN_0049D0B0): if dirty (`__fastcall(layout)`), resolve
    // now with flag 1 (`__thiscall(layout, 1)` — the read-time path, so a
    // hidden region resolves too), then read the rect (`__thiscall(layout,
    // float out[4])`, 0 when unresolved) = {bottom, left, top, right}, y-up,
    // in the same absolute layout units as the corner array.
    OFF_REGION_LAYOUT = 0x20,
    FUN_LAYOUT_IS_DIRTY = 0x00488CF0,
    FUN_LAYOUT_RESOLVE = 0x00489DE0,
    FUN_LAYOUT_GET_RECT = 0x00489230,

    // Method-table walkers — `void __cdecl(lua_State *L)`, same shape as
    // FUN_TOOLTIP_METHODS_WALKER: parent walker, then FUN_REGISTER_FRAME_METHODS
    // on the type's static table. Texture: region methods + 0x00AC1028 (29).
    // Frame: region methods + 0x00AC1550 (85); every frame subtype's walker
    // calls this one first, so an entry added here reaches all of them.
    FUN_TEXTURE_METHODS_WALKER = 0x0048BC20,
    FUN_FRAME_METHODS_WALKER = 0x0049E540,
    // FontString: region methods + 0x00AC1118 (41).
    FUN_FONTSTRING_METHODS_WALKER = 0x0048BCA0,
    // CSimpleFontString's script type id, lazily ++VAR_SCRIPTOBJECT_TYPE_COUNTER
    // like the texture's (Script FontString Show 0x0048D1C0 reads it).
    VAR_SIMPLEFONTSTRING_OBJECT_TYPE = 0x00B4792C,

    // ---- FontString metrics (src/fontstring/Metrics.cpp) -------------------
    //
    // CSimpleFontString fields: m_fontHandle (HTEXTFONT, null without a font),
    // m_text, the cached text width and height (scaled by the layout scale;
    // 0 = not measured), m_shadowOffset (C2Vector), m_styleFlags, and
    // m_maxLines (the line cap in the low 24 bits, 0 = none; the XML loader
    // 0x004873E0 reads `maxLines` into it). The layout's fields are the
    // frame's: OFF_FRAME_LAYOUT_SCALE, OFF_FRAME_LAYOUT_FLAGS with
    // LAYOUT_RECT_VALID, OFF_FRAME_RECT.
    OFF_FONTSTRING_FONT = 0xE8,
    OFF_FONTSTRING_TEXT = 0xF4,
    OFF_FONTSTRING_CACHED_WIDTH = 0x100,
    OFF_FONTSTRING_CACHED_HEIGHT = 0x104,
    OFF_FONTSTRING_SHADOW_OFFSET_X = 0x10C,
    OFF_FONTSTRING_STYLE_FLAGS = 0x120,
    OFF_FONTSTRING_MAX_LINES = 0x128,
    FONTSTRING_MAX_LINES_MASK = 0xFFFFFF,
    // GetFontHeight `float __thiscall(fs, bool recalculate)`, ret 4: the font
    // height in layout units (a fixed-size font's own height when recalculating).
    FUN_FONTSTRING_GET_FONT_HEIGHT = 0x00482290,
    // WrapText `uint __thiscall(fs, const char *text, float width, uint
    // *lineStarts, uint maxLines)`, ret 0x10: the number of lines `text`
    // wraps to at `width` (layout units), at most maxLines.
    FUN_FONTSTRING_WRAP_TEXT = 0x00482450,
    // ClearString `__fastcall(fs)`: what a text change does: drops both
    // cached sizes and the built string, and lays the font string out again.
    FUN_FONTSTRING_CLEAR_STRING = 0x00482E10,
    // GetDisplayText `const char *__thiscall(fs, float width, float height)`,
    // ret 8, sizes scaled: m_text when it fits (null for no text), else a
    // static buffer holding the longest prefix that fits, then "...". The cap
    // is m_maxLines lines when set, else `height`.
    FUN_FONTSTRING_GET_DISPLAY_TEXT = 0x00483A40,
    // CLayoutFrame::GetWidth / GetHeight `float __fastcall(layout)`: the
    // explicit size (SetWidth / SetHeight), 0 when none.
    FUN_LAYOUT_GET_EXPLICIT_WIDTH = 0x00488D10,
    FUN_LAYOUT_GET_EXPLICIT_HEIGHT = 0x00488D00,
    // TextBlockGetTextExtent `__cdecl(HTEXTFONT, const char *text, uint
    // numBytes, float fontHeight, float *extent, float shadowWidth, float scale,
    // float unused, uint styleFlags)`: the text's width on one line, sizes
    // scaled.
    FUN_TEXTBLOCK_GET_TEXT_EXTENT = 0x004BDCD0,
    // Script SetText (0x0048D780) raises "%s:SetText(): Font not set" without
    // a font, then runs FUN_FONTSTRING_SET_TEXT with process 1.
    // The layout's SetWidth slot `__thiscall(layout, float width)`, as Script
    // Region SetWidth (0x0049D480) calls it; 0 clears the explicit width.
    VTBL_LAYOUT_SET_WIDTH = 0x1C,

    // Frame Show / Hide (Script 0x0049FD70 / 0x0049FDD0): CSimpleFrame::Show /
    // Hide when FUN_REGION_CAN_CHANGE_PROTECTED_STATE allows it, else the
    // blocked-action report CSimpleTop holds at +0x1254 (`void __cdecl(frame)`,
    // null when unset), which raises ADDON_ACTION_BLOCKED.
    //   FUN_REGION_CAN_CHANGE_PROTECTED_STATE `bool __fastcall(region)`: true
    //   unless the region is protected, tainted code is running and protected
    //   actions are not allowed (CSimpleTop +0x124C).
    FUN_REGION_CAN_CHANGE_PROTECTED_STATE = 0x00488540,
    OFF_SIMPLE_TOP_ACTION_BLOCKED = 0x1254,

    // ---- Button (src/button/) ----------------------------------------------
    // CSimpleButton::RegisterScriptMethods — `void __cdecl(L)`: Frame's walker,
    // then the Button table (0x00B2D418, 34). CheckButton's walker (0x00976AF0)
    // calls it first, so an entry added here reaches check buttons too.
    FUN_BUTTON_METHODS_WALKER = 0x00977040,
    // CSimpleButton's script type id, lazily ++VAR_SCRIPTOBJECT_TYPE_COUNTER
    // (Script Button Enable 0x00977090 reads it).
    VAR_BUTTON_OBJECT_TYPE = 0x00DCE650,
    // The button's Enable slot `__thiscall(button, BOOL enabled)`, as Script
    // Enable / Disable (0x00977090 / 0x00977100) call it with 1 / 0 once
    // FUN_REGION_CAN_CHANGE_PROTECTED_STATE allows it. CheckButton overrides it.
    VTBL_BUTTON_ENABLE = 0xE4,
    // Frame:CreateTexture([name, layer, inherits]) — `int __cdecl(L)`; pushes
    // the new region object.
    FUN_SCRIPT_CREATE_TEXTURE = 0x004A2010,

    // Texture load by path, as Minimap:SetMaskTexture (FUN_00583860) does it:
    //   FUN_TEXTURE_FLAGS_INIT `__thiscall(uint *flags, 1,0,0,0,0,0,1,0,0,0)`
    //     (clamped, no mips) → flags
    //   FUN_TEXTURE_LOAD_BY_PATH `__cdecl(path, flags, desc, 3)` → HTEXTURE
    //   desc = {vtbl PTR_TEXLOAD_DESC_VTBL, 8, &self, &self|1, errorLevel}; a
    //   load failure reports errorLevel > 1 (the handle still comes back — the
    //   engine substitutes a placeholder). Destroy desc with
    //   FUN_TEXLOAD_DESC_DTOR `__fastcall(desc)`.
    //   FUN_TEXTURE_RELEASE `__cdecl(HTEXTURE)` drops the reference.
    FUN_TEXTURE_FLAGS_INIT = 0x00681BE0,
    FUN_TEXTURE_LOAD_BY_PATH = 0x004B9760,
    // The texture cache (FUN_004B6FA0) keys on (name, the whole 32-bit flags
    // word). CSimpleTexture::SetTexture (FUN_004859E0) loads with create mode
    // 0x17, whose bit 2 lets a square texture of 64px or less go into a shared
    // 512x512 atlas (UIFaster bit 0, on by default). Such a texture has no
    // GxTex of its own, and its renderable is the whole atlas page, so it can't
    // be sampled as a mask. Mode 3 never atlases, but with SetTexture's default
    // flags (linear, clamped) the cache would still return the atlased copy. So
    // mask loads also set this bit: m_unk16 bit 0, which the ctor zeroes and
    // only the cache compare reads. That gives them their own cache entry.
    TEXFLAGS_MASK_CACHE_KEY = 0x00010000,
    // `const char *__cdecl(HTEXTURE)`: the name it was loaded by, no
    // extension (texture+0x6C). Empty for a solid-color texture.
    FUN_TEXTURE_GET_FILENAME = 0x004B56F0,
    PTR_TEXLOAD_DESC_VTBL = 0x009E2F6C,
    FUN_TEXLOAD_DESC_DTOR = 0x0047C500,
    FUN_TEXTURE_RELEASE = 0x0047BF30,
    // HTEXTURE → renderable `__cdecl(h, int force, int *)`; force=1 is the
    // per-frame residency reference the batch renderer itself takes.
    FUN_TEXTURE_GET_RENDERABLE = 0x004B6CB0,
    // FUN_TEXTURE_LOAD_BY_PATH's BLP step, CreateBlpTexture — `HTEXTURE
    // (ECX name, EAX extension, stack: flags, CGxTexFlags)`, caller cleans.
    // Its one caller is FUN_TEXTURE_LOAD_BY_PATH (0x004B9879), which caches
    // what it returns under the name and the requested flags; on null it
    // tries the .tga, then hands back the solid placeholder. `extension`
    // points into `name` (null when the name has none to change): the step
    // writes ".blp" there, and the texture it makes cuts the name at it, so
    // the cache's name has no extension. Null when SFile has no such file.
    FUN_TEXTURE_CREATE_BLP = 0x004B8BE0,
    // TextureCreate with a texel source — `HTEXTURE __cdecl(target, width,
    // height, depth, format, dataFormat, CGxTexFlags, userArg, userFunc,
    // name, int defaultFilter)`, never cached. userFunc is `void
    // __cdecl(command, width, height, face, level, userArg, uint *stride,
    // const void **texels)`; on GXTEX_CMD_LATCH it hands over a level's
    // texels. The device uploads level 0 only for a nearest or linear
    // filter, else the whole chain from the texture-resolution skip down
    // (CGxDevice::ITexWHDStartEnd 0x006A5EF0).
    FUN_TEXTURE_CREATE_WITH_CALLBACK = 0x004B8C80,
    GXTEX_TARGET_2D = 0,
    GXTEX_FORMAT_ARGB8888 = 2,
    GXTEX_CMD_LATCH = 1,
    // CBLPFile, the engine's BLP reader, on a record of BLP_RECORD_SIZE
    // bytes: the constructor `__fastcall(rec)`; Source `int __thiscall(rec,
    // const void *file)` copies the BLP_HEADER_SIZE-byte header and keeps
    // the pointer (nonzero for 'BLP2' version 1); Lock `int __thiscall(rec,
    // PIXEL_FORMAT, uint level, uint8_t **data, uint *stride)` decodes a
    // level (palettized or DXT) into a buffer it allocates, or hands a raw
    // level back as it is; Unlock `__thiscall(rec, uint level)` frees that
    // buffer — only after a Lock that succeeded, as a failed DXT blit has
    // freed it already; Close `__fastcall(rec)`, the inlined destructor.
    FUN_BLP_CONSTRUCT = 0x004B58D0,
    FUN_BLP_SOURCE = 0x006AE900,
    FUN_BLP_LOCK = 0x006AF990,
    FUN_BLP_UNLOCK = 0x006AF6E0,
    FUN_BLP_CLOSE = 0x006AE8B0,
    BLP_RECORD_SIZE = 0x4B4,
    BLP_HEADER_SIZE = 0x494,
    OFF_BLP_WIDTH = 0x10,
    OFF_BLP_HEIGHT = 0x14,
    BLP_PIXEL_ARGB8888 = 2,

    // --- Gx device ---------------------------------------------------------
    // Render-state array at device+0x28F4 (0x18 bytes/state). Setters journal
    // the old value for FUN_GX_STATE_POP: pointer form `__thiscall(dev, state,
    // void *)` (textures, shaders), int form `__cdecl(state, int)`.
    // Journal push/pop `__fastcall(dev)` bracket a draw's state changes.
    VAR_GX_DEVICE = 0x00C5DF88,
    FUN_GX_RS_SET_PTR = 0x00685F50,
    FUN_GX_RS_SET = 0x00408BF0,
    FUN_GX_STATE_PUSH = 0x00409670,
    FUN_GX_STATE_POP = 0x00685FB0,
    // Per-texture-unit states, +unit 0..7 (D3D translation in FUN_006A4C30):
    //   texture      0x15  (pointer form)
    //   color combine 0x25, alpha combine 0x2D — preset index into
    //     DAT_00A2F9CC: 0 = MODULATE(texture, current), 3 = SELECTARG2(current)
    //   texgen       0x35  — 1 = object-space position (texgen matrix =
    //     inverse view × inverse world, built by FUN_006A4AF0)
    //   xform mode   0x3D  — 1 = texgen matrix × the unit's texture matrix
    // Same combination the spell-decal draw (FUN_007E3E80) uses on units 0/1.
    GXRS_TEXTURE0 = 0x15,
    GXRS_COLOR_COMBINE0 = 0x25,
    GXRS_ALPHA_COMBINE0 = 0x2D,
    GXRS_TEXGEN0 = 0x35,
    GXRS_TEXXFORM0 = 0x3D,
    GXRS_VERTEX_SHADER = 0x4D,
    GX_COMBINE_MODULATE = 0,
    GX_COMBINE_SELECT_CURRENT = 3,
    GX_TEXGEN_OBJECT_POS = 1,
    GX_TEXXFORM_TEXGEN_TIMES_MATRIX = 1,
    // Texture-matrix stack per unit at device+0x1008+unit*0x118: depth at +0,
    // dirty byte at +4. Push+load `__thiscall(dev, unit, const float m[16])`
    // (FUN_00616A30); the engine pops inline (FUN_007E4370): `if (depth)
    // --depth; dirty = 1`.
    FUN_GX_TEXMTX_PUSH_LOAD = 0x00616A30,
    OFF_GXDEV_TEXMTX_STACK0 = 0x1008,
    GXDEV_TEXMTX_STACK_STRIDE = 0x118,
    // Texture stages the device exposes (the D3D stage-state setters guard on it).
    OFF_GXDEV_STAGE_COUNT = 0x214,

    // --- Swing timer (src/combat/Swing.cpp, SwingRange.cpp) -----------------
    //
    // Unit descriptor fields (offsets from the descriptor base, OBJECT_FIELDs
    // included): UNIT_FIELD_FLAGS, then BASEATTACKTIME[main, off] and
    // RANGEDATTACKTIME as uint32 ms, already hasted — the fields
    // UnitAttackSpeed / UnitRangedDamage read.
    OFF_UNIT_FIELD_FLAGS = 0xD4,
    UNIT_FLAG_PLAYER_CONTROLLED = 0x8,
    UNIT_FLAG_IN_COMBAT = 0x80000,
    OFF_UNIT_FIELD_MAINHAND_ATTACK_TIME = 0xE0,
    OFF_UNIT_FIELD_OFFHAND_ATTACK_TIME = 0xE4,
    OFF_UNIT_FIELD_RANGED_ATTACK_TIME = 0xE8,
    OFF_UNIT_FIELD_COMBAT_REACH = 0xF0,

    // CGUnit_C movement flags (CGUnit_C::GetCanFly, FUN_0071B810, reads
    // `[this+0x7CC] & 0x1000000`). Bit values match the server's
    // MovementFlags.
    OFF_UNIT_MOVEMENT_FLAGS = 0x7CC,
    MOVEMENTFLAG_FORWARD = 0x1,
    MOVEMENTFLAG_STRAFE_LEFT = 0x4,
    MOVEMENTFLAG_STRAFE_RIGHT = 0x8,
    MOVEMENTFLAG_WALKING = 0x100,
    MOVEMENTFLAG_FALLING = 0x1000,

    // Item-stats cache record: weapon delay (ms, unhasted). Read by
    // SpellRec::GetCastTime (FUN_007FF180) to scale a ranged cast.
    OFF_ITEMSTATS_DELAY = 0xF4,
    ITEM_CLASS_WEAPON = 2,
    ITEM_SUBCLASS_WEAPON_THROWN = 16,
    ITEM_SUBCLASS_WEAPON_WAND = 19,

    // ATTACKROUNDINFO::Unpack — `__thiscall(ATTACKROUNDINFO *, CDataStore &)`.
    // Its only caller is the SMSG_ATTACKER_STATE_UPDATE case of the combat
    // packet handler (FUN_00756800). Fields filled:
    //   +0x00 attacker GUID, +0x08 target GUID (both unpacked), +0x10 hitInfo,
    //   +0x54 victimState (1 byte on the wire, widened).
    FUN_ATTACK_ROUND_UNPACK = 0x00755630,
    OFF_ATTACKROUND_ATTACKER = 0x00,
    OFF_ATTACKROUND_TARGET = 0x08,
    OFF_ATTACKROUND_HIT_INFO = 0x10,
    OFF_ATTACKROUND_VICTIM_STATE = 0x54,
    HITINFO_OFFHAND = 0x4,
    VICTIMSTATE_PARRY = 3,

    // CGUnit_C::SetAttacking — `__thiscall(CGUnit_C *, uint64 victimGuid)`.
    // Its only caller is the SMSG_ATTACK_START case of the same handler, run
    // on the attacker after the packet is read.
    FUN_UNIT_SET_ATTACKING = 0x00754FF0,

    // SMSG_SPELL_START / SMSG_SPELL_GO handler — `int __cdecl(void *param,
    // uint32 msgId, uint32 time, CDataStore *msg)`. The packet opens with
    // packed castItem GUID, packed caster GUID, uint8 castCount, uint32
    // spellId, uint32 castFlags; SPELL_START then carries int32 castTime (ms,
    // 0 for an instant). castCount is the client's own counter from
    // CMSG_CAST_SPELL, so it is 0 for a server-triggered cast.
    FUN_PACKET_SPELL_CAST = 0x0080FEE0,
    SMSG_SPELL_START = 0x131,
    SMSG_SPELL_GO = 0x132,
    // SpellCastTargets mask bits that carry a packed object GUID right after
    // the u32 mask: unit 0x2, enemy corpse 0x200, game object 0x800, ally
    // corpse 0x8000, minipet 0x10000 — one GUID for whichever is set
    // (SpellGetCastTargets 0x009AB9C0, `test [mask], 0x18A02`). The targets
    // follow castTime in SMSG_SPELL_START. A resurrection aimed at a released
    // player carries the corpse.
    SPELL_TARGET_FLAGS_OBJECT = 0x18A02,
    // SMSG_SPELL_FAILURE handler, same signature. Packet: packed caster GUID,
    // uint8 castCount, uint32 spellId, uint8 reason.
    FUN_PACKET_SPELL_FAILURE = 0x00809C70,
    // CDataStore size and read cursor, and the engine readers that advance it:
    // Get(uint8_t &) / Get(uint32_t &) `__thiscall(this, T *)`, and the packed
    // GUID reader `CDataStore &__cdecl(CDataStore &, uint64 *)`. A read past
    // the end sets the cursor to size + 1 (CDataStore::FetchRead).
    OFF_DATASTORE_SIZE = 0x10,
    OFF_DATASTORE_READ = 0x14,
    FUN_DATASTORE_GET_U8 = 0x0047B340,
    FUN_DATASTORE_GET_U32 = 0x0047B3C0,
    FUN_DATASTORE_GET_PACKED_GUID = 0x0076DC20,

    // Spell.dbc fields in the FUN_DBC_COPY_RECORD buffer (checked against the
    // 12340 Spell.dbc: Heroic Strike 47450 Attributes 0x00050014, Maul 48480
    // 0x00000414, Auto Shot 75 AttributesEx2 0x20, Slam 47475 InterruptFlags
    // 0xD with AttributesEx2 0x20000, Fireball 133 InterruptFlags 0xF).
    OFF_SPELL_INTERRUPT_FLAGS = 0x7C,
    OFF_SPELL_ATTRIBUTES_EX6 = 0x28,
    SPELL_ATTR_USES_RANGED_SLOT = 0x2,
    SPELL_ATTR_ON_NEXT_SWING = 0x4 | 0x400,
    SPELL_ATTR_EX2_AUTOREPEAT = 0x20,
    SPELL_ATTR_EX2_NOT_RESET_AUTO_ACTIONS = 0x20000,
    SPELL_ATTR_EX6_NO_RESET_IF_INSTANT = 0x02000000,
    SPELL_INTERRUPT_FLAG_INTERRUPT = 0x8,
    // CGUnit_C::CanAttack — `bool __thiscall(CGUnit_C *, CGUnit_C *)`.
    FUN_UNIT_CAN_ATTACK = 0x00729740,
    // Spell_C_RangeCheckSelected — `bool __cdecl(CGUnit_C *caster,
    // SpellRec *, uint64 target, uint8 *inRange, bool report,
    // PendingSpellCast *)`, what IsSpellInRange calls. Returns false when no
    // check could be made.
    FUN_SPELL_RANGE_CHECK_SELECTED = 0x00809610,
    // The player's running autorepeat spell (Auto Shot / Shoot), 0 when none.
    VAR_AUTO_REPEATING_SPELL = 0x00D397D0,

    // --- Sound (src/sound/) -------------------------------------------------
    //
    // SI2::PlaySoundKit — `int __cdecl(int soundKitID, const C3Vector *pos,
    // SE2SoundKitObject *object, SE2SoundKitProperties *props, uint advancedID,
    // uint *outSoundID, int checkDistance, int keepPlaying)`. Returns 0 when
    // the sound starts, else a reason (5 no such kit, 14 group full, 15 already
    // playing, 16 no file, 17 sound off, ...). With no object the sound never
    // loops. *outSoundID is the started sound's id (SESound::GetID), taken from
    // a counter that only goes up, so an id names one sound for the session.
    FUN_SI2_PLAY_SOUND_KIT = 0x004C6A40,
    // SI2::LookupSoundKitId — `int __cdecl(const char *name)`, 0 if unknown.
    FUN_SI2_LOOKUP_SOUND_KIT_ID = 0x004CCAA0,
    // SE2SoundKitProperties::ResetToDefaults — `__thiscall(props)`. The struct
    // is 0xE8 bytes; the fields we set:
    SOUND_KIT_PROPERTIES_SIZE = 0xE8,
    FUN_SOUND_KIT_PROPERTIES_RESET = 0x004C5990,
    OFF_SOUND_KIT_PROPS_GROUP = 0x00,
    OFF_SOUND_KIT_PROPS_VOLUME_SCALE = 0x08, // volume = kit volume * scale
    OFF_SOUND_KIT_PROPS_PRIORITY = 0x20,
    OFF_SOUND_KIT_PROPS_SUPPRESSOR_MODE = 0x24, // 2 = don't start while playing
    OFF_SOUND_KIT_PROPS_REVERB = 0x3C,
    // Channel groups (SI2::s_channelGroupNames): 0 SFX, 1 MUSIC, 2 AMBIENCE,
    // 4 SCRIPTSOUND (under the master volume only).
    SOUND_GROUP_SFX = 0,
    SOUND_GROUP_MUSIC = 1,
    SOUND_GROUP_AMBIENCE = 2,
    SOUND_GROUP_SCRIPT_SOUND = 4,
    // PlaySound's own settings (SI2::PlayUISound, FUN_004C8FC0).
    SOUND_UI_PRIORITY = 128,
    SOUND_SUPPRESSOR_NO_DUPLICATES = 2,

    // SE2::GetSoundFromID — `SESound *__cdecl(uint id, int *created)`, null
    // once the sound is released. When *created is set the SESound was made
    // for this call: Detach it and free it, as SI2::UpdateAdvancedSounds does.
    // SESound is { SESoundInternal *internal }.
    FUN_SE2_GET_SOUND_FROM_ID = 0x0087B580,
    FUN_SESOUND_IS_PLAYING = 0x00878730, // bool __thiscall(SESound *)
    FUN_SESOUND_DETACH = 0x00878270,     // void __thiscall(SESound *)
    // SESoundInternal::GetScaledVolume — `float __thiscall(internal)`: its
    // volume after fades, channel-group volumes and the volume settings.
    FUN_SESOUND_INTERNAL_GET_SCALED_VOLUME = 0x00878FD0,

    // SE2::CreateWaveData — `int __cdecl(FMOD::System *, const char *path,
    // FMOD_MODE, SESound *, SoundGroup *, SoundGroup *, bool randomStart,
    // int priority, int reverb, bool streaming, uint decodeBufferSize,
    // int software, float, float, float, const C3Vector *)`. Every file sound
    // opens here (SESound::Create2D / Create3D); 0 means it didn't, which each
    // caller already handles (PlaySoundKit returns 16).
    FUN_SE2_CREATE_WAVE_DATA = 0x0087EE60,

    // SI2::PlayItemSound — `void __cdecl(int type, int displayInfoID)`:
    // ItemDisplayInfo -> ItemGroupSounds -> m_sound[type], type 0..3.
    FUN_SI2_PLAY_ITEM_SOUND = 0x004D0090,

    // SI2::PlayVocalErrorSound — `void __cdecl(int error)`. Plays the
    // player's race/sex recording (table built at login by
    // SI2::InitVocalErrorSounds from VocalUISounds.dbc, 68 entries). Honors
    // Sound_EnableErrorSpeech and doesn't overlap itself. Only bounds-checks
    // the top, so callers keep error in 0..67.
    FUN_SI2_PLAY_VOCAL_ERROR_SOUND = 0x00986D00,
    VOCAL_ERROR_SOUND_COUNT = 68,

    // OsGetAsyncTimeMs — `uint __cdecl()`, the clock GetTime() reads.
    FUN_OS_GET_ASYNC_TIME_MS = 0x0086AE20,

    // --- ModelScene (src/model/Scene.cpp, src/model/SceneActor.cpp) -------------------------
    //
    // Every address below is a function or global of the decompiled 3.3.5 client
    // (C:\Git\wowdecomp, `// OFFSET:` tags), each checked against Wow.exe for its
    // calling convention (the `ret N` of its epilogue).
    //
    // CSimpleModel ("Model" frames, Engine/Source/Frame/CSimpleModel.cpp). The
    // object is 0x368 bytes: the CSimpleFrame part, then the fields below. Its
    // CLayoutFrame sub-object (and second vtable) sits at +0x20, which is also the
    // `this` of the layout vtable's slots (LoadXML, GetWidth, ...).
    SIMPLEMODEL_SIZE = 0x368,
    VTBL_SIMPLEMODEL = 0x00A9F208,        // 63 slots, 0x00..0xF8
    VTBL_SIMPLEMODEL_LAYOUT = 0x00A9F1B8, // 19 slots, 0x00..0x48
    VTBL_SIMPLEMODEL_SLOTS = 63,
    VTBL_SIMPLEMODEL_LAYOUT_SLOTS = 19,
    FUN_SIMPLEMODEL_CONSTRUCTOR = 0x0095F680, // __thiscall(frame, CSimpleFrame *parent), ret 4
    FUN_SIMPLEMODEL_DESTRUCTOR = 0x0095F3A0,  // __thiscall(frame): the body, no free
    FUN_SIMPLEMODEL_GET_SCENE = 0x0095F650,   // CM2Scene *__thiscall(frame): made on first use
    FUN_SIMPLEMODEL_SET_CAMERA = 0x0095F4F0,  // __thiscall(frame, CCamera *), ret 4: duplicates the handle
    // CSimpleModel::LightingCallback — `void __cdecl(CM2Model *, CM2Lighting *, frame)`:
    // the frame's fog (when SIMPLEMODEL_FOGGED) and its light (when visible).
    FUN_SIMPLEMODEL_LIGHTING_CALLBACK = 0x00960070,
    OFF_SIMPLEMODEL_CAMERA = 0x2A4,
    OFF_SIMPLEMODEL_LIGHT = 0x2B0, // a CM2Light (0x6C bytes)
    OFF_SIMPLEMODEL_FLAGS = 0x330,
    SIMPLEMODEL_FOGGED = 0x1,
    OFF_SIMPLEMODEL_FOG_COLOR = 0x334, // CImVector, bytes b g r a
    OFF_SIMPLEMODEL_FOG_NEAR = 0x338,
    OFF_SIMPLEMODEL_FOG_FAR = 0x33C,

    // Frame vtable slots (byte offsets) the ModelScene overrides.
    VTBL_FRAME_DELETING_DESTRUCTOR = 0x00, // __thiscall(this, uint flags)
    VTBL_FRAME_GET_NAME = 0x04,            // const char *__thiscall(this), null when unnamed
    VTBL_FRAME_GET_SCRIPT_META_TABLE = 0x08,
    VTBL_FRAME_GET_SCRIPT_BY_NAME = 0x0C,
    VTBL_FRAME_IS_A = 0x10,
    VTBL_FRAME_IS_A_NAME = 0x18,
    VTBL_FRAME_GET_OBJECT_TYPE_NAME = 0x1C,
    VTBL_FRAME_GET_SCRIPT_TIME = 0x58,
    VTBL_FRAME_ON_LAYER_UPDATE = 0x78,
    VTBL_FRAME_ON_FRAME_RENDER = 0x84, // __thiscall(this, CRenderBatch *, uint layer)
    VTBL_FRAME_UPDATE_ALPHA = 0xD4,
    VTBL_LAYOUT_DELETING_DESTRUCTOR = 0x00, // `this` = the layout sub-object
    VTBL_LAYOUT_LOAD_XML = 0x04,            // __thiscall(layout, XMLNode *, CStatus *)
    OFF_FRAME_LAYOUT = 0x20,
    OFF_FRAME_LAYOUT_SCALE = 0x7C, // CLayoutFrame::m_layoutScale (layout +0x5C)
    OFF_FRAME_ALPHA = 0xBC,        // uint8_t m_alpha
    OFF_FRAME_PARENT_ALPHA = 0xBD, // uint8_t m_parentAlpha
    OFF_FRAME_IS_VISIBLE = 0xE0,

    // CSimpleFrame::m_frameFlags. The engine uses bits 0x1..0x80000; the bits
    // above are ours.
    OFF_FRAME_FLAGS = 0xB4,
    // SetPropagateKeyboardInput: the frame's key-down and char slots run its
    // script and answer "not taken" (the bit 4.3.4 uses for the same thing).
    FRAME_FLAG_PROPAGATE_KEYBOARD = 0x200000,
    // CLayoutFrame::IsProtected — `uint __thiscall(layout)` (the frame's
    // layout sub-object, frame + OFF_FRAME_LAYOUT): the frame or a frame it
    // depends on is protected.
    FUN_LAYOUT_IS_PROTECTED = 0x00489BB0,
    // The key slots the top's walks (CSimpleTop::OnChar 0x00494280, OnKeyDown
    // 0x004943C0) call on each frame in a key list, top stratum first, until
    // one answers nonzero: `int __thiscall(frame, const CCharEvent / CKeyEvent
    // &)`, ret 4. A frame with an OnChar, OnKeyDown or OnKeyUp script answers
    // 1. Every frame type shares the base slots except the edit box's key down
    // (its char slot is not hooked: 4.3.4 does not propagate typed text).
    FUN_SIMPLEFRAME_ON_LAYER_CHAR = 0x0048FB10,
    FUN_SIMPLEFRAME_ON_LAYER_KEY_DOWN = 0x0048FB80,
    FUN_EDITBOX_ON_LAYER_KEY_DOWN = 0x00967760,

    // CSimpleFrame's own versions of the slots above, for the base calls.
    FUN_SIMPLEFRAME_GET_SCRIPT_BY_NAME = 0x0048E680, // __thiscall(frame, name, ScriptData *), ret 8
    FUN_SIMPLEFRAME_IS_A = 0x004926C0,               // bool __thiscall(frame, int type), ret 4
    FUN_SIMPLEFRAME_IS_A_NAME = 0x004926F0,          // bool __thiscall(frame, const char *), ret 4
    FUN_SIMPLEFRAME_GET_SCRIPT_TIME = 0x00490D80,    // __thiscall(frame, L, double *, uint *, int), ret 0x10
    FUN_SIMPLEFRAME_ON_LAYER_UPDATE = 0x00490770,    // __thiscall(frame, float elapsedSec), ret 4
    FUN_SIMPLEFRAME_ON_FRAME_RENDER = 0x00490840,    // __thiscall(frame, CRenderBatch *, uint layer), ret 8
    FUN_SIMPLEFRAME_UPDATE_ALPHA = 0x00491680,       // __thiscall(frame)
    FUN_SIMPLEFRAME_LOAD_XML = 0x004932C0,           // __thiscall(layout, XMLNode *, CStatus *), ret 8
    FUN_SIMPLEFRAME_NOTIFY_DRAW_LAYER_CHANGED = 0x00490270, // __thiscall(frame, uint layer), ret 4
    // CSimpleFrame::RegisterScriptMethods — `void __cdecl(L)`. It is the walker
    // src/frame/Methods.cpp hooks, so a table it fills also gets our Frame methods.
    FUN_SIMPLEFRAME_REGISTER_SCRIPT_METHODS = 0x0049E540,
    // CScriptObject::RegisterScriptMethods — `void __cdecl(L)`: GetObjectType,
    // IsObjectType, GetName, GetParent, each through the object's own virtuals.
    FUN_SCRIPTOBJECT_REGISTER_SCRIPT_METHODS = 0x004A8190,
    // CScriptObject::CreateName — `void __thiscall(object, const char *source,
    // char *dest, uint destSize)`, ret 0xC: "$parent" becomes the nearest named
    // ancestor's name (GetScriptObjectParent), "Top" when none.
    FUN_SCRIPTOBJECT_CREATE_NAME = 0x0048B540,
    // FrameScript_Object::CreateScriptMetaTable — `int __cdecl(L, void (*)(L))`:
    // { __index = { filled by the function } }, luaL_ref'd into the registry.
    FUN_FRAMESCRIPT_CREATE_SCRIPT_META_TABLE = 0x00816790,
    // FrameScript_Object::UnregisterScriptObject — `__thiscall(object, const
    // char *name)`, ret 4: the reverse of FUN_FRAMESCRIPT_OBJECT_SCRIPT_REGISTER.
    // At the last registration it clears the table's [0] and frees its ref;
    // with a name it also clears that global.
    FUN_FRAMESCRIPT_OBJECT_UNREGISTER = 0x008199C0,
    // CScriptObject's type id (the one its own methods resolve self with).
    VAR_SCRIPTOBJECT_OBJECT_TYPE = 0x00B4997C,
    // FrameScript_Object::RunScript — `__thiscall(object, const ScriptIx *,
    // int argCount, const char *taint)`, ret 0xC: self, then the argCount values.
    FUN_FRAMESCRIPT_OBJECT_RUN_SCRIPT = 0x0081A2C0,
    // FrameScript_CompileFunction — `int __cdecl(const char *name, const char
    // *wrapper, const char *body, CStatus *)`: the registry ref, or -1.
    FUN_FRAMESCRIPT_COMPILE_FUNCTION = 0x008190C0,
    // FrameScript_HookWrapper — the C closure HookScript chains with: upvalue 1
    // the old script, upvalue 2 the hook, both called with the same arguments.
    FUN_FRAMESCRIPT_HOOK_WRAPPER = 0x00817050,
    VAR_LUA_TAINTED = 0x00D4139C, // const char *lua_tainted
    LUAL_REF = 0x0084F6C0,        // int luaL_ref(L, t)
    LUAL_UNREF = 0x0084F7A0,      // void luaL_unref(L, t, ref)
    // The registry ref of the function seterrorhandler set (geterrorhandler
    // 0x00817420 pushes registry[ref]).
    VAR_FRAMESCRIPT_ERROR_HANDLER_REF = 0x00AF5770,
    // The registry ref of FrameScript's own error function (0x00819730), which
    // FrameScript_Initialize (0x00819BB0) makes. It turns a value that is not
    // a string into "UNKNOWN ERROR", puts the running script's name
    // (FUN_00817DE0) in place of the "*" of a "*:", then calls the
    // seterrorhandler function with the message, when one is set. The engine
    // passes it to every script it runs: securecall (0x00816F30), HookScript's
    // wrapper (FUN_FRAMESCRIPT_HOOK_WRAPPER), FrameScript_CompileFunction.
    VAR_FRAMESCRIPT_ERROR_FUNCTION_REF = 0x00AF576C,

    // FrameXML (Engine/Source/FrameXML/FrameXML.cpp).
    // FrameXML_RegisterFactory — `int __cdecl(const char *type, CSimpleFrame
    // *(__cdecl *)(CSimpleFrame *parent), bool unique)`. The factory hash lives
    // for the process (cleared only at client close), and a name already there
    // is kept, so registering again after a /reload does nothing.
    FUN_FRAMEXML_REGISTER_FACTORY = 0x00813D20,
    // FrameXML_AcquireHashNode / ReleaseHashNode — `XMLNode *__cdecl(const char
    // *name, const char *&taint, bool &locked)` / `void __cdecl(name)`: a
    // virtual top-level node by name (any tag), locked while in use.
    FUN_FRAMEXML_ACQUIRE_HASH_NODE = 0x00812CE0,
    FUN_FRAMEXML_RELEASE_HASH_NODE = 0x00812D20,
    FUN_XML_LOAD_COLOR = 0x00815C30,       // int __cdecl(XMLNode *, CImVector &, CStatus *)
    FUN_STRING_TO_DRAW_LAYER = 0x00814F60, // int __cdecl(const char *, uint &layer)
    FUN_DRAW_LAYER_TO_STRING = 0x00814FB0, // const char *__cdecl(uint layer)
    OFF_XML_NODE_BODY = 0x18,
    DRAWLAYER_ARTWORK = 2,

    // The paint reads its rect with FUN_LAYOUT_GET_RECT: CRect is {minY, minX,
    // maxY, maxX} in DDC (Engine/Source/Tempest/CRect.h).
    //
    // CRenderBatch::QueueCallback — `__thiscall(batch, void (__cdecl *)(void *),
    // void *)`, ret 8: the callback runs at the batch's place in the draw.
    FUN_RENDERBATCH_QUEUE_CALLBACK = 0x004858E0,
    // Coordinate.cpp: DDC is NDC scaled by (0.8, 0.6). A frame-unit length u is
    // u * VAR_DDC_WIDTH_SCALE * layoutScale / (VAR_ASPECT_COMPENSATION * 1024)
    // in DDC, on both axes (Script_GetLeft / GetTop / GetWidth).
    FUN_DDC_TO_NDC = 0x0047C020, // void __cdecl(float x, float y, float *ndcX, float *ndcY)
    VAR_DDC_WIDTH_SCALE = 0x00AC0CB4,
    VAR_ASPECT_COMPENSATION = 0x00AC0CBC,
    VAR_RENDER_MODEL_MIN_EXTENT = 0x009EA27C, // RenderModel's degenerate-rect test

    // The Gx device (g_theGxDevicePtr) and the transforms RenderModel saves.
    OFF_GX_DEVICE_PROJECTION = 0xF88,     // C44Matrix
    OFF_GX_DEVICE_VIEW_LEVEL = 0x1AF8,    // the view stack's level
    OFF_GX_DEVICE_VIEW_STACK = 0x1B00,    // C44Matrix[level]
    VTBL_GX_DEVICE_SET_PROJECTION = 0xA0, // __thiscall(device, const C44Matrix *)
    VTBL_GX_DEVICE_SET_VIEW = 0xA4,       // __thiscall(device, const C44Matrix *)
    // CGxDevice::DeviceWindow — `HWND __thiscall(device)`: the game window,
    // which the engine recreates with the device (OsClipboardGetString
    // 0x00872280 reads it this way on every call).
    VTBL_GX_DEVICE_WINDOW = 0x44,
    FUN_GX_XFORM_VIEWPORT = 0x00408070,   // __cdecl(float *minX, *maxX, *minY, *maxY, *minZ, *maxZ)
    FUN_GX_XFORM_SET_VIEWPORT = 0x00681F60, // __cdecl(minX, maxX, minY, maxY, minZ, maxZ)
    FUN_GX_SCENE_CLEAR = 0x006813B0,      // __cdecl(uint mask, CImVector color); 2 = depth
    FUN_SHADER_EFFECT_UPDATE_PROJ_MATRIX = 0x00872C10, // __cdecl()

    // Camera service (Engine/Source/Services/Camera.cpp). CameraCreate gives a
    // handle (one reference; HandleClose drops it). CameraSetupWorldProjection
    // builds the projection from the rect's aspect, and a view from the origin
    // toward target - eye with up = (sin yaw sin roll, -cos yaw sin roll, cos roll).
    FUN_CAMERA_CREATE = 0x004BFCA0,                 // CCamera *__cdecl()
    FUN_CAMERA_SET_COORD = 0x004C12B0,              // __cdecl(camera, uint prop, const C3Vector &, uint keepMask)
    FUN_CAMERA_SET_FLOAT = 0x004C1360,              // __cdecl(camera, uint prop, float)
    FUN_CAMERA_GET_COORD = 0x004C1290,              // __cdecl(camera, uint prop, C3Vector *)
    FUN_CAMERA_SETUP_WORLD_PROJECTION = 0x004BF0C0, // __cdecl(camera, const CRect &, uint flags)
    FUN_HANDLE_CLOSE = 0x0047BF30,                  // __cdecl(HOBJECT)
    CAMERA_PROP_FAR_CLIP = 2,
    CAMERA_PROP_NEAR_CLIP = 3,
    CAMERA_PROP_FOV = 4,
    CAMERA_PROP_ROLL = 5,
    CAMERA_PROP_YAW = 6,
    CAMERA_PROP_EYE = 7,
    CAMERA_PROP_TARGET = 8,

    // CM2Light (Engine/Source/Model2/M2Light.h). The setters are
    // __thiscall(light, value), ret 4.
    OFF_M2LIGHT_AMBIENT = 0x30, // C3Vector
    OFF_M2LIGHT_DIFFUSE = 0x3C, // C3Vector
    FUN_M2LIGHT_SET_DIRECTION = 0x00834AE0, // normalizes
    FUN_M2LIGHT_SET_LIGHT_TYPE = 0x00835640, // 0 directional, 1 point
    FUN_M2LIGHT_SET_POSITION = 0x00835690,
    FUN_M2LIGHT_SET_VISIBLE = 0x008356F0,

    // CM2Scene (Engine/Source/Model2/M2Scene.cpp), all __thiscall.
    FUN_M2SCENE_CREATE_MODEL = 0x0081F8F0, // CM2Model *(scene, const char *path, uint flags), ret 8; one reference
    FUN_M2SCENE_ADVANCE_TIME = 0x0081C9C0, // (scene, uint deltaMs), ret 4
    FUN_M2SCENE_ANIMATE = 0x00821A20,      // (scene, const C3Vector *cameraPos), ret 4
    FUN_M2SCENE_DRAW = 0x00823CB0,         // (scene, uint pass), ret 4

    // CM2Model (Engine/Source/Model2/M2Model.cpp), all __thiscall.
    FUN_M2MODEL_RELEASE = 0x00824ED0,             // (model)
    FUN_M2MODEL_IS_LOADED = 0x00824F00,           // uint (model, int wait, int recursive), ret 8
    FUN_M2MODEL_SET_ANIMATING = 0x00823F10,       // (model, int), ret 4: the scene's animate list
    FUN_M2MODEL_SET_WORLD_TRANSFORM = 0x004D8630, // (model, const C44Matrix *): the placement
    // SetBoneSequence — (model, uint boneId, uint sequenceId, uint variation,
    // uint timeMs, float speed, int blend, int primary), ret 0x1C. Sequences loop
    // by their duration; each lap's end is reported to the sequence callback.
    FUN_M2MODEL_SET_BONE_SEQUENCE = 0x00832AB0,
    FUN_M2MODEL_SET_BONE_SEQUENCE_TIME = 0x00826ED0, // (model, uint boneId, uint timeMs), ret 8
    // SetSequenceCallback — (model, callback, uint64 param), ret 0xC. The
    // callback is `void __cdecl(CM2Model *, uint boneId, uint sequenceId, int
    // interrupted, uint time, uint64 param)`, run from the model's own advance
    // (ProcessCallbacks); the root bone reports boneId 0xFFFFFFFF.
    FUN_M2MODEL_SET_SEQUENCE_CALLBACK = 0x00823FE0,
    FUN_M2MODEL_GET_BOUNDING_BOX = 0x004F5E20, // CAaBox *(model, CAaBox *out), ret 4: model space
    FUN_M2MODEL_DETACH_FROM_PARENT = 0x008274F0,
    OFF_M2MODEL_FFLAGS = 0x10, // bit 0 loaded; 0x8 and 0x10000 drawn this frame
    M2MODEL_FFLAGS_DRAWN = 0x10008,
    OFF_M2MODEL_SHARED = 0x2C,
    OFF_M2MODEL_ATTACH_PARENT = 0x48,
    OFF_M2MODEL_BONES = 0x94, // M2ModelBone[]; bone 0's sequence at +0x40
    OFF_M2MODEL_FADE_ALPHA = 0x178,
    OFF_M2MODEL_LIGHTING_CALLBACK = 0x2AC,
    OFF_M2MODEL_LIGHTING_ARG = 0x2B0,

    // Spell visual kits on an actor (src/model/SceneKit.cpp), as the engine
    // shows one on a bare model: CGlueMgr::AttachCharacterSelectVisuals
    // 0x004E2CE0, the char-select ghost, which hangs each effect column's
    // model at its attachment (ProcessAttachment 0x004E2C30) and applies the
    // tint and alpha procedures. The stores are WowClientDB's shape.
    VAR_SPELLVISUALKIT_DBC_MAX_INDEX = 0x00AD4A48,
    VAR_SPELLVISUALKIT_DBC_MIN_INDEX = 0x00AD4A4C,
    VAR_SPELLVISUALKIT_DBC_INDEX_TABLE = 0x00AD4A5C,
    VAR_SPELLVISUALEFFECTNAME_DBC_MAX_INDEX = 0x00AD4A24,
    VAR_SPELLVISUALEFFECTNAME_DBC_MIN_INDEX = 0x00AD4A28,
    VAR_SPELLVISUALEFFECTNAME_DBC_INDEX_TABLE = 0x00AD4A38,
    // SpellVisualKitRec: effect IDs head +0x0C, chest +0x10, base +0x14, left
    // hand +0x18, right hand +0x1C, breath +0x20, special[3] +0x2C (the
    // ghost's columns; the weapon columns +0x24 / +0x28 are not among them);
    // charProc[4] (int kinds) +0x44, charParamZero[4] (float) +0x54.
    OFF_SPELLVISUALKIT_HEAD_EFFECT = 0x0C,
    OFF_SPELLVISUALKIT_CHEST_EFFECT = 0x10,
    OFF_SPELLVISUALKIT_BASE_EFFECT = 0x14,
    OFF_SPELLVISUALKIT_LEFT_HAND_EFFECT = 0x18,
    OFF_SPELLVISUALKIT_RIGHT_HAND_EFFECT = 0x1C,
    OFF_SPELLVISUALKIT_BREATH_EFFECT = 0x20,
    OFF_SPELLVISUALKIT_SPECIAL_EFFECTS = 0x2C,
    OFF_SPELLVISUALKIT_PROC_KIND = 0x44,
    OFF_SPELLVISUALKIT_PROC_VALUE = 0x54,
    SPELLVISUALKIT_PROC_COUNT = 4,
    SPELLVISUALKIT_PROC_TINT = 1,   // value: 0xRRGGBB
    SPELLVISUALKIT_PROC_ALPHA = 14, // value: alpha, clamped to 0..1
    OFF_SPELLVISUALEFFECTNAME_FILE = 0x08,
    OFF_SPELLVISUALEFFECTNAME_SCALE = 0x10,
    // The ghost's attachment IDs (M2 attachment points).
    M2_ATTACH_HEAD = 20,
    M2_ATTACH_CHEST = 34,
    M2_ATTACH_BASE = 19,
    M2_ATTACH_LEFT_HAND = 21,
    M2_ATTACH_RIGHT_HAND = 22,
    M2_ATTACH_BREATH = 17,
    M2_ATTACH_SPECIAL_1 = 23,
    // A mount's seat: CGUnit_C::CreateUnitMount (0x0073D5D0) hangs the rider
    // on the mount's attachment 0, local transform 1 / the mount display's
    // CreatureModelScale.
    M2_ATTACH_MOUNT = 0,
    // CM2Model, __thiscall: HasAttachment (uint id) ret 4; AttachToParent
    // (CM2Model *parent, uint id, const C3Vector *pos, int toRoot) ret 0x10;
    // SetEmittersEnabled (int) ret 4.
    FUN_M2MODEL_HAS_ATTACHMENT = 0x008273D0,
    FUN_M2MODEL_ATTACH_TO_PARENT = 0x00831630,
    FUN_M2MODEL_SET_EMITTERS_ENABLED = 0x008279F0,
    // The model's own transform (C44Matrix); with fFlags 0x8000 an attached
    // model's is applied under the attachment (the ghost: its effect scale).
    OFF_M2MODEL_LOCAL_TRANSFORM = 0xB4,
    M2MODEL_FFLAGS_LOCAL_TRANSFORM = 0x8000,
    // An attached model is drawn while its parent is and it has 0x80, and its
    // particles run while its parent's do and it has 0x20000
    // (AnimateMTSimple 0x0082E140); AttachToParent sets both. An effect's
    // stop (CEffect::MoveToDestroyList 0x006F87C0): clear 0x80, set 0x20000,
    // emitters off. The effect is freed once 0x400 clears; each particle pass
    // sets it again while particles live.
    M2MODEL_FFLAGS_DRAWN_WITH_PARENT = 0x80,
    M2MODEL_FFLAGS_PARTICLES_WITH_PARENT = 0x20000,
    M2MODEL_FFLAGS_LIVE_PARTICLES = 0x400,
    OFF_M2MODEL_DIFFUSE_TINT = 0x180, // float r, g, b; 1 by default

    // A unit on an actor (src/model/SceneOutfit.cpp), as the engine's own
    // PlayerModel and DressUpModel show one (WoW/Source/Ui/CharacterModelBase,
    // DressUpModelFrame). CGCharacterModelBase::SetUpModel (0x005975E0):
    // ReadyModelForUI, the frame's model for the unit (vtable +0xFC: a copy
    // of the unit's world model, or DressUpModel's model of the native
    // display), WaitForLoad, RemoveVisuals, SetModel, then the hand grips.
    // DressUpModel's SetModel (0x005989E0) gives a player's model a component
    // of its own, tries on each visible item (TryOnWithVisual 0x005980D0) and
    // takes the hand lanes from the unit's virtual items.
    //
    // ReadyModelForUI — `int __cdecl(CGUnit_C *, uint flags)`: 1 when the
    // unit is drawable now; else 0, and the unit fires UNIT_PORTRAIT_UPDATE /
    // UNIT_MODEL_CHANGED (flags 3) once it is.
    FUN_READY_MODEL_FOR_UI = 0x00617A60,
    FUN_M2SCENE_DUPLICATE_MODEL = 0x0081F970, // CM2Model *__thiscall(scene, CM2Model *src, uint flags), ret 8
    FUN_M2MODEL_WAIT_FOR_LOAD = 0x00823ED0,   // __thiscall(model, int), ret 4
    // CM2Model attachments: the first child +0x58, a child's next +0x60, its
    // attachment ID +0x50. IDs 1 / 2 are the right / left hand.
    OFF_M2MODEL_ATTACH_LIST = 0x58,
    OFF_M2MODEL_ATTACH_NEXT = 0x60,
    OFF_M2MODEL_ATTACHMENT_ID = 0x50,
    M2_ATTACH_HAND_RIGHT = 1,
    M2_ATTACH_HAND_LEFT = 2,
    // CCharacterComponent statics, __cdecl. CloseFingers' hand: 0 right, 1 left.
    // AddHandItem (model, const ItemDisplayInfoRec *, invSlot 15 / 16 / 17,
    // sheatheType, bool sheathed, bool shield, bool rangedInRightHand, int
    // itemVisual): the item's model in the hand, or at its sheath point.
    // RemoveHandItem (model, invSlot, sheatheType, bool shield).
    // ValidateComponentData (ComponentData *, int context): DressUpModel's
    // context is 2.
    FUN_COMPONENT_REMOVE_VISUALS = 0x004EAF70,
    FUN_COMPONENT_CLOSE_FINGERS = 0x004E7700,
    FUN_COMPONENT_ADD_HAND_ITEM = 0x004EACD0,
    FUN_COMPONENT_REMOVE_HAND_ITEM = 0x004EB070,
    FUN_COMPONENT_VALIDATE_DATA = 0x004E9D50,
    COMPONENT_CONTEXT_DRESS_UP = 2,
    COMPONENT_DATA_ACTIVE_PLAYER = 0x2, // ComponentData flags
    FUN_COMPONENT_REMOVE_ITEM = 0x004EE460,      // __thiscall(component, ITEM_SLOT), ret 4
    FUN_COMPONENT_APPLY_GUILD_COLOR = 0x004EC1C0, // __thiscall(component, emblem, emblemColor, border, borderColor, background), ret 0x14
    // ITEM_SLOT (the component's armor slots): head 0, shoulder 1, shirt 2,
    // chest 3, waist 4, legs 5, feet 6, wrist 7, hands 8, tabard 9, back 10;
    // RemoveItem runs over 0..11.
    COMPONENT_ITEM_SLOT_TABARD = 9,
    COMPONENT_ITEM_SLOT_COUNT = 12,
    // ItemDisplayInfo: g_itemDisplayInfoDB.GetRecord — `int __thiscall(store,
    // int id, ItemDisplayInfoRec *out)`, ret 8: copies the 0x64-byte record.
    FUN_ITEMDISPLAYINFO_GET_RECORD = 0x004CFD90,
    VAR_ITEMDISPLAYINFO_DB = 0x00AD3DDC,
    ITEMDISPLAYINFO_RECORD_SIZE = 0x64,
    OFF_ITEMDISPLAYINFO_FLAGS = 0x28, // bit 0: a tabard that takes the guild's colours
    OFF_ITEMDISPLAYINFO_ITEM_VISUAL = 0x5C,
    VAR_ITEMVISUALS_DBC_MAX_INDEX = 0x00AD3F98,
    VAR_ITEMVISUALS_DBC_MIN_INDEX = 0x00AD3F9C,
    VAR_ITEMVISUALS_DBC_INDEX_TABLE = 0x00AD3FAC,
    VAR_SPELLITEMENCHANTMENT_DBC_MAX_INDEX = 0x00AD48BC,
    VAR_SPELLITEMENCHANTMENT_DBC_MIN_INDEX = 0x00AD48C0,
    VAR_SPELLITEMENCHANTMENT_DBC_INDEX_TABLE = 0x00AD48D0,
    OFF_SPELLITEMENCHANTMENT_ITEM_VISUAL = 0x3C,
    // ItemStats_C fields TryOnWithVisual reads (with OFF_ITEMSTATS_*).
    OFF_ITEMSTATS_SPELL_ID = 0x100,      // int[5]
    OFF_ITEMSTATS_SPELL_TRIGGER = 0x114, // int[5]; 6 = learn
    OFF_ITEMSTATS_SHEATHE_TYPE = 0x198,
    // Spell.dbc record copy (FUN_DBC_COPY_RECORD) fields for a recipe's item.
    OFF_SPELL_EFFECT_TRIGGER_SPELL = 0x1D0,
    OFF_SPELL_EFFECT_ITEM_TYPE = 0x1AC,
    SPELL_EFFECT_CREATE_ITEM = 24,
    SPELL_EFFECT_LEARN_SPELL = 36,
    FUN_ITEM_CAN_GO_IN_SLOT = 0x007082B0, // bool __cdecl(int itemId, uint invSlot, int)
    // CGGameUI::DisplayError — `void __cdecl(int code, ...)`.
    FUN_DISPLAY_ERROR = 0x005216F0,
    ERR_NOT_EQUIPPABLE = 21,
    // GuildGetGuildTabard — `bool __cdecl(uint guidLo, uint guidHi, int
    // guildId, callback, param, int *emblem, int *emblemColor, int *border,
    // int *borderColor, int *background)`.
    FUN_GUILD_GET_TABARD = 0x007EADA0,
    // CGPlayer_C::GetVisibleItem — `VisibleItem_C *__thiscall(player, slot)`,
    // ret 4: {int itemId, uint16 enchants[2]}, for slots 0..18.
    // VisibleItem_C::GetItemEnchantmentVisualID — `int __thiscall(item)`.
    FUN_PLAYER_GET_VISIBLE_ITEM = 0x006DE330,
    FUN_VISIBLE_ITEM_ENCHANT_VISUAL = 0x00759050,
    // CGUnit_C::GetVirtualItem — vtable +0x12C, `CGUnitVirtualItem
    // *__thiscall(unit, slot 0 main / 1 off, bool ignoreDisarm)`, ret 8. The
    // 8-byte lane: class +0, subclass +1, inventoryType +4, sheatheType +5.
    VTBL_UNIT_GET_VIRTUAL_ITEM = 0x12C,
    OFF_UNIT_WORLD_MODEL = 0xB4,
    // Unit and player descriptor fields (OFF_UNIT_DESCRIPTOR, OFF_CGPLAYER_INFO).
    OFF_UNIT_FIELD_RACE = 0x44,
    OFF_UNIT_FIELD_CLASS = 0x45,
    OFF_UNIT_FIELD_DISPLAYID = 0xF4,
    OFF_UNIT_FIELD_NATIVEDISPLAYID = 0xF8,
    OFF_PLAYER_FIELD_FLAGS = 0x08, // 0x400 helm hidden, 0x800 cloak hidden
    OFF_PLAYER_FIELD_MAX_LEVEL = 0x11AC, // PLAYER_FIELD_MAX_LEVEL
    PLAYER_FLAG_GHOST = 0x10,      // in OFF_PLAYER_FIELD_FLAGS; Script_UnitIsGhost
    OFF_PLAYER_FIELD_GUILD_ID = 0x0C,
    OFF_PLAYER_FIELD_SKIN = 0x14,
    OFF_PLAYER_FIELD_FACE = 0x15,
    OFF_PLAYER_FIELD_HAIR_STYLE = 0x16,
    OFF_PLAYER_FIELD_HAIR_COLOR = 0x17,
    OFF_PLAYER_FIELD_FACIAL_HAIR = 0x18,
    OFF_PLAYER_FIELD_SEX = 0x1C,
    PLAYER_FLAG_HIDE_HELM = 0x400,
    PLAYER_FLAG_HIDE_CLOAK = 0x800,
    OFF_M2BONE_SEQUENCE_CURRENT_TIME = 0x40, // M2ModelBoneSeq::m_currentTime
    OFF_M2BONE_SEQUENCE_INDEX = 0x48,        // M2ModelBoneSeq::m_sequenceIndex (uint16)
    OFF_M2SHARED_DATA = 0x150,               // M2Data *
    // M2Array<M2Sequence>: count, then an absolute pointer once the file is
    // loaded (GetCurrentBoundingBox 0x00825750 reads [data + 0x20] as one). The
    // decomp stores an offset from the array instead — an x64 port artifact.
    OFF_M2DATA_SEQUENCES = 0x1C,
    M2SEQUENCE_SIZE = 0x40,
    OFF_M2SEQUENCE_BOUNDS = 0x20, // CAaBox: bottom xyz, top xyz

    // Creature displays (WoW/Source/DB): WowClientDB stores, max ID +0x0C, min
    // ID +0x10, records by ID +0x20 (the ChrRaces store's shape).
    VAR_CREATUREDISPLAYINFO_DBC_MAX_INDEX = 0x00AD34C4,
    VAR_CREATUREDISPLAYINFO_DBC_MIN_INDEX = 0x00AD34C8,
    VAR_CREATUREDISPLAYINFO_DBC_INDEX_TABLE = 0x00AD34D8,
    VAR_CREATUREDISPLAYINFOEXTRA_DBC_MAX_INDEX = 0x00AD34A0,
    VAR_CREATUREDISPLAYINFOEXTRA_DBC_MIN_INDEX = 0x00AD34A4,
    VAR_CREATUREDISPLAYINFOEXTRA_DBC_INDEX_TABLE = 0x00AD34B4,
    VAR_CREATUREMODELDATA_DBC_MAX_INDEX = 0x00AD350C,
    VAR_CREATUREMODELDATA_DBC_MIN_INDEX = 0x00AD3510,
    VAR_CREATUREMODELDATA_DBC_INDEX_TABLE = 0x00AD3520,
    OFF_CREATUREDISPLAYINFO_MODEL_ID = 0x04,
    OFF_CREATUREDISPLAYINFO_EXTRA_ID = 0x0C,
    OFF_CREATUREDISPLAYINFO_SCALE = 0x10, // float CreatureModelScale
    OFF_CREATUREDISPLAYINFOEXTRA_RACE = 0x04,
    OFF_CREATUREDISPLAYINFOEXTRA_SEX = 0x08,
    OFF_CREATUREDISPLAYINFOEXTRA_SKIN = 0x0C,
    OFF_CREATUREDISPLAYINFOEXTRA_FACE = 0x10,
    OFF_CREATUREDISPLAYINFOEXTRA_HAIR_STYLE = 0x14,
    OFF_CREATUREDISPLAYINFOEXTRA_HAIR_COLOR = 0x18,
    OFF_CREATUREDISPLAYINFOEXTRA_FACIAL_HAIR = 0x1C,
    OFF_CREATUREDISPLAYINFOEXTRA_ITEMS = 0x20, // int[11] ItemDisplayInfo IDs, by ITEM_SLOT
    CREATUREDISPLAYINFOEXTRA_ITEM_COUNT = 11,
    OFF_CREATUREDISPLAYINFOEXTRA_BAKE_NAME = 0x50,
    OFF_CREATUREMODELDATA_MODEL_NAME = 0x08,

    // CCharacterComponent (WoW/Common/ComponentCore/CharacterComponent.cpp): an
    // NPC's dress, built as CGUnit_C::InitializeComponent (0x00730100) builds
    // one for a display with a CreatureDisplayInfoExtra row, once the model has
    // loaded. ComponentData is 0x178 bytes: CharacterPreferences (race, sex,
    // class, hair colour, skin, face, facial hair, hair style) at +0x00, the
    // model +0x20 (the component releases one reference), flags +0x24 (bit 0:
    // the baked NPC texture at +0x28 is the skin).
    COMPONENT_DATA_SIZE = 0x178,
    OFF_COMPONENT_PREF_RACE = 0x00,
    OFF_COMPONENT_PREF_SEX = 0x04,
    OFF_COMPONENT_PREF_CLASS = 0x08,
    OFF_COMPONENT_PREF_HAIR_COLOR = 0x0C,
    OFF_COMPONENT_PREF_SKIN = 0x10,
    OFF_COMPONENT_PREF_FACE = 0x14,
    OFF_COMPONENT_PREF_FACIAL_HAIR = 0x18,
    OFF_COMPONENT_PREF_HAIR_STYLE = 0x1C,
    OFF_COMPONENT_DATA_MODEL = 0x20,
    OFF_COMPONENT_DATA_FLAGS = 0x24,
    OFF_COMPONENT_DATA_NPC_SKIN = 0x28,
    COMPONENT_DATA_NPC_SKIN_SIZE = 260,
    OFF_M2MODEL_REFCOUNT = 0x00,
    FUN_COMPONENT_DATA_CONSTRUCTOR = 0x004DFDA0, // __thiscall(data)
    FUN_COMPONENT_ALLOC = 0x004F0980,            // CCharacterComponent *__cdecl()
    FUN_COMPONENT_FREE = 0x004F16C0,             // __cdecl(component)
    FUN_COMPONENT_INIT = 0x004F24D0,             // bool __thiscall(component, ComponentData *, const char *), ret 8
    FUN_COMPONENT_ADD_ITEM = 0x004F2830,         // __thiscall(component, ITEM_SLOT, int displayID, int visual), ret 0xC
    // RenderPrep — bool __thiscall(component, int wait), ret 4: bit 0 once the
    // composite is ready; DressUpModel shows its model only then (0x00597F40).
    FUN_COMPONENT_RENDER_PREP = 0x004F1520,
    FUN_COMPONENT_APPLY_MONSTER_GEOSETS = 0x004E7790, // __cdecl(model, CreatureDisplayInfoRec *)
    FUN_COMPONENT_REPLACE_MONSTER_SKIN = 0x004F20C0,  // __cdecl(model, display, CreatureModelDataRec *)

    // --- Cooldown (src/frame/Cooldown.cpp) -------------------------------------------------
    //
    // CGCooldown (WoW/Source/Ui/CGCooldown.{h,cpp} in the decompiled client),
    // each address checked against Wow.exe. A CSimpleFrame subclass of 0x430
    // bytes that draws its own sweep; the fields below follow the CSimpleFrame
    // part. Its two vtables have CSimpleFrame's slot counts (57 and 19).
    COOLDOWN_SIZE = 0x430,
    VTBL_COOLDOWN = 0x00A1D100,
    VTBL_COOLDOWN_LAYOUT = 0x00A1D0B0,
    VTBL_COOLDOWN_SLOTS = 57,
    VTBL_COOLDOWN_LAYOUT_SLOTS = 19,
    VTBL_LAYOUT_ON_FRAME_SIZE_CHANGED = 0x48, // __thiscall(layout, const CRect &), ret 4
    // CGCooldown::Create — `CSimpleFrame *__cdecl(CSimpleFrame *parent)`, the
    // "Cooldown" factory FUN_00521040 registers. It takes the object from the
    // class's CDataAllocator (0x00C24240), which the deleting destructor
    // (0x005EBEF0) returns it to.
    FUN_COOLDOWN_CREATE = 0x0051A380,
    FUN_COOLDOWN_CONSTRUCTOR = 0x005ECAE0, // __thiscall(frame, CSimpleFrame *parent), ret 4
    // ~CGCooldown — `__thiscall(frame)`: closes the star and edge textures,
    // then CSimpleFrame's destructor body; no free.
    FUN_COOLDOWN_DESTRUCTOR = 0x005EB040,
    FUN_COOLDOWN_LOAD_XML = 0x005EB0C0,               // __thiscall(layout, XMLNode *, CStatus *), ret 8
    FUN_COOLDOWN_RESET_VERTS = 0x005EBF20,            // __thiscall(frame)
    FUN_COOLDOWN_REGISTER_SCRIPT_METHODS = 0x005EBE10, // __cdecl(L): Frame's, then its five
    VAR_COOLDOWN_OBJECT_TYPE = 0x00C2423C,            // lazily ++VAR_SCRIPTOBJECT_TYPE_COUNTER
    // The index lists OnFrameRender draws with: the star fan (eight triangles
    // {v_k, v9, v_k+1} around the centre v9, 24 indices) and the flash and edge
    // quads ({0, 2, 1, 1, 2, 3}).
    VAR_COOLDOWN_STAR_INDICES = 0x00AD13E8,
    VAR_COOLDOWN_FLASH_INDICES = 0x00AD13DC,
    VAR_COOLDOWN_EDGE_INDICES = 0x00AD13D0,
    OFF_COOLDOWN_START_TIME = 0x29C, // uint ms, OsGetAsyncTimeMs
    OFF_COOLDOWN_DURATION = 0x2A0,   // uint ms
    OFF_COOLDOWN_ELAPSED = 0x2A4,
    OFF_COOLDOWN_FLASHING = 0x2A8,
    OFF_COOLDOWN_REVERSE = 0x2AC,
    OFF_COOLDOWN_STAR_TEXTURE = 0x2B0, // HTEXTURE
    OFF_COOLDOWN_STAR_VERTS = 0x2B4,   // C3Vector[10]
    OFF_COOLDOWN_STAR_TEXCOORDS = 0x32C, // C2Vector[10]
    OFF_COOLDOWN_STAR_COLOR = 0x37C,   // CImVector, bytes b g r a
    OFF_COOLDOWN_FLASH_VERTS = 0x380,  // C3Vector[4]
    OFF_COOLDOWN_FLASH_TEXCOORDS = 0x3B0,
    OFF_COOLDOWN_FLASH_COLOR = 0x3D0,
    OFF_COOLDOWN_EDGE_TEXTURE = 0x3D4,
    OFF_COOLDOWN_DRAW_EDGE = 0x3D8,
    OFF_COOLDOWN_EDGE_VERTS = 0x3DC,
    OFF_COOLDOWN_EDGE_TEXCOORDS = 0x40C,
    OFF_COOLDOWN_EDGE_COLOR = 0x42C,
    // CSimpleFrame's resolved rect, CRect {minY, minX, maxY, maxX} in DDC.
    OFF_FRAME_RECT = 0x64,
    // CSimpleFrame::Show / Hide — `int __thiscall(frame)`: m_isShown, then
    // ShowThis / HideThis, refused (0) for a protected frame in combat.
    FUN_SIMPLEFRAME_SHOW = 0x0048F660,
    // CSimpleFrame::m_isShown — the frame's own shown flag (Show sets it to 1
    // at 0x0048F660, Hide clears it); IsShown reads it.
    OFF_SIMPLEFRAME_IS_SHOWN = 0xDC,
    FUN_SIMPLEFRAME_HIDE = 0x0048F620,
    // CRenderBatch::Queue — `__thiscall(batch, HTEXTURE, EGxBlend, int
    // posCount, const C3Vector *, const C2Vector *, int colorCount, const
    // CImVector *, int idxCount, const uint16_t *, CGxShader *)`, ret 0x28. The
    // batch keeps the pointers, so the arrays are animated in place.
    FUN_RENDERBATCH_QUEUE = 0x004846F0,
    GXBLEND_OPAQUE = 0,
    GXBLEND_ALPHA = 2,
    GXBLEND_ADD = 3,
    // CSimpleTexture::GetImageModePixelShader — `CGxShader *__cdecl(int mode)`.
    FUN_IMAGE_MODE_PIXEL_SHADER = 0x00483290,
    DRAWLAYER_OVERLAY = 3,
    // StringToBOOL(L, index, default) — `int __cdecl`: a Lua flag argument as
    // the engine's setters read one (none = default, strings as in XML).
    FUN_LUA_TO_BOOL = 0x00815500,
    // FrameScript_Object::ScriptIx::~ScriptIx — `__thiscall(ScriptIx *)`:
    // unrefs its function.
    FUN_SCRIPTIX_DESTRUCTOR = 0x00819810,
    // TextureCreateSolid — `HTEXTURE __cdecl(const CImVector &)`.
    FUN_TEXTURE_CREATE_SOLID = 0x004B9550,

    // The Cooldown's countdown numbers: a CSimpleFontString made as
    // Script_CreateFontString (0x004A2240) makes one, then set up as
    // Script_SetFont (0x0048D5B0) and Script_SetPoint (0x0049DB10) do.
    //
    // CDataAllocator::GetData — `void *__thiscall(heap, int, const char *name,
    // int)`, ret 0xC: the font-string block, from the class's heap.
    FUN_DATA_ALLOCATOR_GET = 0x0095D110,
    VAR_FONTSTRING_HEAP = 0x00B47960,
    VAR_FONTSTRING_TYPE_NAME = 0x00AC1800, // typeid(CSimpleFontString).raw_name()
    // CSimpleFontString(frame, drawLayer, show) — `__thiscall`, ret 0xC: the
    // region joins the frame's, which destroys it with itself.
    FUN_FONTSTRING_CONSTRUCTOR = 0x00485240,
    // SetFont — `int __thiscall(fs, const char *path, float height, uint
    // flags, bool force)`, ret 0x10; on success Script_SetFont clears bit 0 of
    // the fontable flags (+0xDC), the font no longer a font object's.
    FUN_FONTSTRING_SET_FONT = 0x00483750,
    OFF_FONTSTRING_FONTABLE_FLAGS = 0xDC,
    FUN_FONTSTRING_SET_TEXT = 0x00483910, // __thiscall(fs, const char *, int), ret 8
    FUN_STRING_TO_FONT_FLAGS = 0x008151A0, // uint __cdecl(const char *): "OUTLINE", ...
    // CLayoutFrame::SetPoint — `__thiscall(layout, FRAMEPOINT, CLayoutFrame
    // *relative, FRAMEPOINT, float x, float y, int)`, ret 0x18; a region's
    // layout is region + OFF_REGION_LAYOUT. Offsets in DDC.
    FUN_LAYOUT_SET_POINT = 0x0048A260,
    FRAMEPOINT_TOPLEFT = 0,
    FRAMEPOINT_TOPRIGHT = 2,
    FRAMEPOINT_CENTER = 4,
    FRAMEPOINT_BOTTOMLEFT = 6,
    FRAMEPOINT_BOTTOMRIGHT = 8,

    // CVar::Register — `CVar *__cdecl(const char *name, const char *help, uint
    // flags, const char *value, callback, uint category, bool setCommand, void
    // *arg, bool)`. A name registered already keeps its value. Lua's
    // RegisterCVar passes (name, null, 0, value, null, 4, true, null, true).
    FUN_CVAR_REGISTER = 0x00767FC0,
    OFF_CVAR_FLOAT_VALUE = 0x2C,
    OFF_CVAR_INT_VALUE = 0x30,
    CVAR_CATEGORY_GAME = 4,

    // --- ScrollingMessageFrame (src/scrollingmessageframe/) ----------------------------------
    //
    // CSimpleMessageScrollFrame (Engine/Source/Frame/CSimpleMessageScrollFrame.{h,cpp}
    // in the decompiled client), each address checked against Wow.exe.
    //
    // The messages are a ring of `max` records. The newest is record `cur`
    // (-1 when the frame is empty), the oldest record (cur - count + 1) mod
    // max. `scroll` is the record in the bottom line. Several engine paths
    // assume a ring that is not full holds records 0..count-1 (ScrollToTop
    // goes to record 0, UpdateColorByID walks 0..count-1).
    OFF_SMF_NUM_MESSAGES = 0x2BC,
    OFF_SMF_MAX_MESSAGES = 0x2C0,
    OFF_SMF_CURRENT_LINE = 0x2C4,
    OFF_SMF_CURRENT_SCROLL = 0x2C8,
    OFF_SMF_NUM_DISPLAYED = 0x2CC,
    // m_atTop: the last layout of a shown frame reached the oldest message.
    OFF_SMF_AT_TOP = 0x2D0,
    OFF_SMF_FONT = 0x2DC,             // CSimpleFontedFrameFont *
    OFF_SMF_FONT_COLOR = 0x48,        // on the font: CImVector, the text colour AddMessage falls back to
    OFF_SMF_TIME_VISIBLE = 0x2E4,     // float
    OFF_SMF_FADE_DURATION = 0x2E8,    // float
    OFF_SMF_LINES = 0x314,            // TSGrowableArray<CSimpleMessageScrollFrameLine>::m_data
    OFF_SMF_DISPLAY_NODES = 0x324,    // TSGrowableArray<CSimpleMessageScrollFrameDisplayNode>::m_data
    // CSimpleMessageScrollFrameLine, one message record.
    SMF_LINE_STRIDE = 0x20,
    OFF_SMF_LINE_TEXT = 0x00,         // char *, SMemAlloc'd; the ring frees it when it reuses the record
    OFF_SMF_LINE_COLOR = 0x04,        // CImVector (bytes b g r a); a is the fade alpha
    OFF_SMF_LINE_VISIBLE = 0x08,      // BOOL
    OFF_SMF_LINE_TIME_LEFT = 0x0C,    // float
    OFF_SMF_LINE_FADE_LEFT = 0x10,    // float
    OFF_SMF_LINE_TYPE_ID = 0x14,
    OFF_SMF_LINE_ACCESS_ID = 0x18,
    OFF_SMF_LINE_EXTRA_DATA = 0x1C,
    // CSimpleMessageScrollFrameDisplayNode, one shown line: its font string and
    // the record it shows. The first m_numDisplayed nodes are live.
    SMF_DISPLAY_NODE_STRIDE = 0x10,
    OFF_SMF_DISPLAY_NODE_LINE = 0x0C,
    VAR_SMF_OBJECT_TYPE = 0x00DCE4A4,
    // AddMessage — `__thiscall(smf, const char *text, const CImVector &color,
    // int typeID, int addToTop, int accessID, int extraData)`, ret 0x18. Its only
    // caller is Script_AddMessage (0x00972F20).
    FUN_SMF_ADD_MESSAGE = 0x0096A9F0,
    // ScrollMessages — `__thiscall(smf, int scroll)`, ret 4: lays the lines out
    // up from record `scroll` and runs OnMessageScrollChanged when it differs from
    // the one before. Keeps each record's fade state at the bottom.
    FUN_SMF_SCROLL_MESSAGES = 0x00969FA0,
    FUN_SMF_CLEAR = 0x00969960,          // __thiscall(smf)
    // ScrollUp / ScrollDown — `int __thiscall(smf)`: one line toward the oldest
    // / newest message, 1 when it moved. At its end (ScrollUp: the top flag,
    // ScrollDown: the bottom flag) each runs RefreshMessages and returns 0.
    FUN_SMF_SCROLL_UP = 0x0096A8A0,
    FUN_SMF_SCROLL_DOWN = 0x0096A8E0,
    // PageUp / PageDown — `__thiscall(smf)`: ScrollUp / ScrollDown (inlined)
    // once for each shown line until one stops, then one step back.
    FUN_SMF_PAGE_UP = 0x0096AB50,
    FUN_SMF_PAGE_DOWN = 0x0096ABD0,
    // RefreshMessages — `__thiscall(smf)`: each shown line at full alpha and
    // shown, its display and fade times from the start.
    FUN_SMF_REFRESH_MESSAGES = 0x00969410,
    // SetInsertMode — `__thiscall(smf, int mode)`, ret 4: 0 top, 1 bottom, then
    // UpdateRect. Lines keep the anchors they were made with.
    FUN_SMF_SET_INSERT_MODE = 0x0096A9D0,
    // RemoveLinesByAccessID — `__thiscall(smf, int accessID)`, ret 4: compacts
    // the kept records forward in ring order from the oldest. Its only caller is
    // Script_RemoveMessagesByAccessID (0x00973270).
    FUN_SMF_REMOVE_LINES_BY_ACCESS_ID = 0x0096A510,
    FUN_SMF_REGISTER_SCRIPT_METHODS = 0x00972810, // __cdecl(L): Frame's, then its own
    // SetMaxLines — `__thiscall(smf, int maxLines)`, ret 4: frees every record
    // and shown line, then makes `maxLines` empty records. Callers:
    // Script_SetMaxLines and LoadXML's maxLines.
    FUN_SMF_SET_MAX_LINES = 0x009698E0,
    // OnLayerUpdate — `__thiscall(smf, float elapsed)`, ret 4, the vtable's
    // per-frame update of a shown frame: CSimpleFrame's (the OnUpdate script),
    // then the fade of the shown lines, then the hyperlink refresh.
    FUN_SMF_ON_LAYER_UPDATE = 0x00969E60,

    // --- StatusBar (src/statusbar/Fill.cpp) -------------------------------------------------
    //
    // CSimpleStatusBar (Engine/Source/Frame/CSimpleStatusBar.{h,cpp} in the
    // decompiled client), each address checked against Wow.exe. Nameplates
    // build them directly too, and CGSimpleHealthBar derives from it, so the
    // class's own functions are hooked, not its factory.
    //
    // Bits at +0x29C: 0 m_changed (lay the fill out again), 1 m_rangeSet,
    // 2 m_valueSet, 3 m_rotatesTexture.
    OFF_STATUSBAR_BITS = 0x29C,
    STATUSBAR_CHANGED = 0x1,
    STATUSBAR_RANGE_SET = 0x2,
    STATUSBAR_VALUE_SET = 0x4,
    STATUSBAR_ROTATES_TEXTURE = 0x8,
    OFF_STATUSBAR_MIN = 0x2A0,
    OFF_STATUSBAR_MAX = 0x2A4,
    OFF_STATUSBAR_BAR_TEXTURE = 0x2AC, // CSimpleTexture *
    OFF_STATUSBAR_VALUE = 0x2A8,
    OFF_STATUSBAR_ORIENTATION = 0x2B0, // 0 horizontal, 1 vertical
    VAR_STATUSBAR_OBJECT_TYPE = 0x00DCE440,
    // GetAnimValue — `float __thiscall(bar)`: the filled fraction, 0 for an empty range.
    VTBL_STATUSBAR_GET_ANIM_VALUE = 0xEC,
    FUN_STATUSBAR_GET_ANIM_VALUE = 0x00961940, // CGSimpleHealthBar keeps it
    // SetValue — `__thiscall(bar, float)`, ret 4: clamps to the range, and on a
    // change stores it, marks m_changed and runs OnValueChanged. CGSimpleHealthBar
    // overrides it (0x00990150).
    VTBL_STATUSBAR_SET_VALUE = 0xE4,
    // SetMinMaxValues — `__thiscall(bar, float min, float max)`, ret 8: on a change,
    // stores it, runs OnMinMaxChanged and applies the value again.
    FUN_STATUSBAR_SET_MIN_MAX_VALUES = 0x00961800,
    // OnLayerUpdate — `__thiscall(bar, float elapsedSec)`, ret 4: with m_changed,
    // shows the bar texture and moves its four points in by the empty part (the
    // whole image stretched over the filled part; no texture coordinates), or
    // hides it at 0.
    FUN_STATUSBAR_ON_LAYER_UPDATE = 0x00961B80,
    FUN_STATUSBAR_LOAD_XML = 0x00961E30,          // __thiscall(layout, XMLNode *, CStatus *), ret 8
    FUN_STATUSBAR_SET_BAR_TEXTURE = 0x00961720,   // __thiscall(bar, CSimpleTexture *, uint layer), ret 8
    FUN_STATUSBAR_SET_ROTATES_TEXTURE = 0x00961D70, // __thiscall(bar, int), ret 4; needs a bar texture
    FUN_STATUSBAR_REGISTER_SCRIPT_METHODS = 0x009711B0, // __cdecl(L): Frame's, then its own
    // The two ways a StatusBar dies: its deleting destructor (`__thiscall(bar,
    // uint flags)`, ret 4, the body inlined), and the body alone
    // (`__thiscall(bar)`), which CGSimpleHealthBar's destructor calls.
    FUN_STATUSBAR_DELETING_DESTRUCTOR = 0x00961A70,
    FUN_STATUSBAR_DESTRUCTOR = 0x009615C0,
    // The layout's GetSize — `__thiscall(layout, float *width, float *height,
    // int)`, ret 0xC, at layout vtable +0x30.
    VTBL_LAYOUT_GET_SIZE = 0x30,
    // A region's ShowThis — `__thiscall(region)`, after OFF_REGION_SHOWN_FLAGS'
    // REGION_SHOWN_BIT is set (the hide pair is FUN_REGION_HIDE_UPDATE).
    FUN_REGION_SHOW_UPDATE = 0x00487C40,
    // A CSimpleTexture made as SetStatusBarTexture-by-path makes one: a block
    // from the class heap, then the constructor `__thiscall(texture, CSimpleFrame
    // *frame, uint layer, int show)`, ret 0xC.
    VAR_SIMPLETEXTURE_HEAP = 0x00B4794C,
    VAR_SIMPLETEXTURE_TYPE_NAME = 0x00AC0F4C,
    FUN_SIMPLETEXTURE_CONSTRUCTOR = 0x00484470,
    FUN_SIMPLETEXTURE_SET_COLOR = 0x00481590,  // SetTexture(const CImVector &) — __thiscall, ret 4: a solid fill
    FUN_SIMPLETEXTURE_SET_SHADER = 0x00481700, // __thiscall(texture, CGxShader *), ret 4
    // CSimpleTexture::GetTexture — `int __thiscall(texture, char *buffer, uint32
    // size)`, ret 8: copies the texture's file name (Script GetTexture
    // 0x0048C670 passes 260) and returns 1, or 0 with no texture or an empty
    // name. A solid fill's name is "SolidTexture" (FillInSolidTexture
    // 0x004B6920), which a texture whose file did not decode gets too.
    FUN_SIMPLETEXTURE_GET_TEXTURE = 0x004815E0,
    OFF_SIMPLETEXTURE_SHADER = 0xDC,
    IMAGE_MODE_DESATURATE = 1,

    // --- Partial desaturation (src/texture/Desaturation.cpp) -----------------
    //
    // CRenderBatch::QueueTexture — `__thiscall(batch, CSimpleTexture *)`, ret 4:
    // a texture's draw, which queues one entry (FUN_RENDERBATCH_QUEUE) with the
    // texture's HTEXTURE, blend (+0xD8), corners, texcoords (+0x140, final once
    // it returns), colors and shader (+0xDC). It queues nothing while the
    // texture has no renderable yet.
    FUN_RENDERBATCH_QUEUE_TEXTURE = 0x004847A0,
    OFF_SIMPLETEXTURE_BLEND = 0xD8,
    OFF_SIMPLETEXTURE_TEXCOORDS = 0x140,
    // The qsort comparator CRenderBatch::Finish (0x00484450) sorts a rebuilt
    // batch's entries with — `int __cdecl(const entry *, const entry *)`: by
    // renderable (+0x04), then blend (+0x08, Alpha at least when the entry has
    // colors, +0x1C), then pixel shader address (+0x0C).
    FUN_RENDERBATCH_SORT_BY_TEXTURE = 0x00482770,
    OFF_RENDER_ENTRY_RENDERABLE = 0x04,
    OFF_RENDER_ENTRY_BLEND = 0x08,
    OFF_RENDER_ENTRY_COLORS = 0x1C,
    // CSimpleRegion's vertex colors: a count (0 = white, 1 = one for every
    // corner, 4 = one each) and 4 CImVector (BGRA), the alpha already scaled
    // by the frame's.
    OFF_REGION_COLOR_COUNT = 0xA8,
    OFF_REGION_COLORS = 0xAC,
    // CSimpleRegion::OnColorChanged — `__thiscall(region, bool changed)`, ret 4.
    // Every write of the colors goes through it (SetVertexColor, gradients,
    // the frame's UpdateAlpha 0x00491680); a fade rewrites the alphas in place
    // without rebuilding the batch, which reads them through its pointer.
    FUN_REGION_ON_COLOR_CHANGED = 0x00487D70,
    // CSimpleRegion::OnRegionChanged — `__thiscall(region)`: marks the
    // region's draw layer for a rebuild.
    FUN_REGION_ON_REGION_CHANGED = 0x00487CA0,
    // CSimpleTexture::SetTexture(fileName, wrapU, wrapV, filter, imageMode) —
    // `__thiscall`, ret 0x14. A new, non-empty file sets the shader back to the
    // image mode's (Script SetTexture passes Normal), dropping SetDesaturated.
    FUN_SIMPLETEXTURE_SET_TEXTURE_FILE = 0x004859E0,
    // CSimpleTexture::s_objectType, set lazily from VAR_SCRIPTOBJECT_TYPE_COUNTER
    // (Script_IsDesaturated 0x0048CA30).
    VAR_SIMPLETEXTURE_OBJECT_TYPE = 0x00B4793C,
    // CImVector::Set — `__thiscall(color, float a, float r, float g, float b)`,
    // ret 0x10: each channel rounded to 0..255.
    FUN_CIMVECTOR_SET = 0x0048BD20,

    // ---- SetClipsChildren (src/frame/ClipChildren.cpp) ----------------------
    //
    // Frame fields: m_parent (CScriptRegion), the layout's m_layoutFlags with
    // LAYOUT_RECT_VALID, m_hitRect (CRect {minY, minX, maxY, maxX}, DDC), and
    // m_children, a TSList of SIMPLEFRAMENODE {TSLink {prev, next}, frame}
    // whose first node is at +0x280 (a null or odd pointer ends the list).
    OFF_FRAME_PARENT = 0x94,
    OFF_FRAME_LAYOUT_FLAGS = 0x60,
    LAYOUT_RECT_VALID = 0x100,
    OFF_FRAME_HIT_RECT = 0xE4,
    OFF_FRAME_CHILDREN_HEAD = 0x280,
    OFF_FRAME_CHILD_NODE_NEXT = 0x4,
    OFF_FRAME_CHILD_NODE_FRAME = 0x8,
    // FRAME_BEING_SCROLLED: the frame is under a ScrollFrame's scroll child.
    // The level build skips it, its draw-layer notifications go to its own
    // batches (NotifyDrawLayerChanged 0x00490270, NotifyDelayedLoad 0x0048F550),
    // and the ScrollFrame draws it through FUN_SIMPLEFRAME_RENDER_SELF.
    FRAME_FLAG_BEING_SCROLLED = 0x2000,
    // SetClipsChildren (ours, above the engine's bits).
    FRAME_FLAG_CLIPS_CHILDREN = 0x400000,
    // CSimpleFrame::~CSimpleFrame — `__thiscall(frame)`: the body every frame
    // type's destructor ends with.
    FUN_SIMPLEFRAME_DESTRUCTOR = 0x00492770,
    // CSimpleFrame::GetBoundsRect (0x004913C0) grows a rect by the frame's,
    // each shown region's (REGION_SHOWN_BIT) and each shown child's
    // (OFF_SIMPLEFRAME_IS_SHOWN) bounds, a pending layout resolved first.
    // CSimpleScrollFrame's (0x0096B9D0) leaves out its scroll child.
    VAR_SCROLLFRAME_OBJECT_TYPE = 0x00DCE4BC,
    OFF_SCROLLFRAME_SCROLL_CHILD = 0x2A0,
    // The virtual itself: `bool __thiscall(frame, CRect &)`, the rect seeded
    // {FLT_MAX, FLT_MAX, 0, 0} as Script GetBoundsRect (0x0049E700) seeds it.
    VTBL_FRAME_GET_BOUNDS_RECT = 0x64,
    // CSimpleFrame::TestHitRect — `int __thiscall(frame, const C2Vector &)`,
    // ret 4 (DDC): the mouse focus walk (OnLayerTrackUpdate 0x0048F950), the
    // button's click test and the move/resize pick all go through it. A frame
    // under a scroll child also tests the ScrollFrame's hit rect.
    FUN_FRAME_TEST_HIT_RECT = 0x0048F730,
    // CFrameStrataNode::BuildBatches — `int __thiscall(node)`: for each draw
    // layer dirty in m_batchDirty, Clear the level's batch, call each frame's
    // OnFrameRender(batch, layer) (VTBL_FRAME_ON_FRAME_RENDER) unless it is
    // being scrolled, Finish the batch, and link it into the node's render list
    // when it holds anything (a queued callback counts). CSimpleTop::
    // OnLayerRender builds each stratum's levels and then draws them.
    FUN_STRATA_NODE_BUILD_BATCHES = 0x00494AF0,
    OFF_STRATA_NODE_FRAMES_LINK = 0x0C, // the frames list's link offset in a frame
    OFF_STRATA_NODE_FRAMES_HEAD = 0x14, // first frame (null or odd ends)
    OFF_STRATA_NODE_BATCHES = 0x1C,     // CRenderBatch[5], RENDER_BATCH_SIZE apart
    OFF_STRATA_NODE_BATCH_DIRTY = 0x10C,
    FRAME_DRAW_LAYER_COUNT = 5,
    // CRenderBatch: constructor `__thiscall(batch)`, Clear `__thiscall(batch)`
    // (textures, strings and callbacks), Finish `__thiscall(batch)` (sorts the
    // textures, builds the string batch). Slot 0 of its vtable is the scalar
    // deleting destructor, `__thiscall(batch, uint flags)`.
    FUN_RENDERBATCH_CONSTRUCT = 0x00485530,
    FUN_RENDERBATCH_CLEAR = 0x00485F00,
    FUN_RENDERBATCH_FINISH = 0x00484450,
    // CSimpleFrame::OnFrameRender() — `__thiscall(frame)`: rebuilds and draws
    // the frame's own batches, then each visible child the same way. The
    // ScrollFrame's callback (CSimpleScrollFrame::RenderScrollChild 0x0096B610)
    // draws its scroll child through it, inside the ScrollFrame's hit rect.
    FUN_SIMPLEFRAME_RENDER_SELF = 0x00491E00,
    // The helpers RenderScrollChild draws inside a rect with (all __cdecl):
    //   NDCToDDC(float x, float y, float *ddcX, float *ddcY)
    //   CameraSetupScreenProjection(const CRect *, const C2Vector *offset, float, int)
    //   GxXformSetProjection(const C44Matrix *), GxXformSetView(const C44Matrix *)
    FUN_NDC_TO_DDC = 0x0047BFF0,
    FUN_CAMERA_SETUP_SCREEN_PROJECTION = 0x004BEE60,
    FUN_GX_XFORM_SET_PROJECTION = 0x00408030,
    FUN_GX_XFORM_SET_VIEW = 0x00408050,

    // ---- Mouse clicks and motion (src/frame/MouseInput.cpp) -----------------
    //
    // A frame is in the top's mouse lists while its m_enabledEventsBitmask has
    // SIMPLE_EVENT_MOUSE (EnableMouse, `enableMouse` in XML). Both go through
    // CSimpleFrame::EnableEvent `__thiscall(frame, CSimpleEventType, int
    // priority)`, ret 8, and DisableEvent `__thiscall(frame, type)`, ret 4.
    OFF_FRAME_ENABLED_EVENTS = 0xD8,
    SIMPLE_EVENT_MOUSE = 2,
    FUN_SIMPLEFRAME_ENABLE_EVENT = 0x0048F6A0,
    FUN_SIMPLEFRAME_DISABLE_EVENT = 0x0048F6F0,
    // Our click / motion bits, above the engine's.
    FRAME_FLAG_CLICKS_OFF = 0x800000,
    FRAME_FLAG_MOTION_OFF = 0x1000000,
    FRAME_FLAG_PROPAGATE_CLICKS = 0x2000000,
    FRAME_FLAG_CLICKS_NEVER_PROPAGATE = 0x4000000, // propagateMouseInputMask="Clicks"
    FRAME_FLAG_PROPAGATE_MOTION = 0x8000000,
    FRAME_FLAG_MOTION_NEVER_PROPAGATE = 0x10000000, // propagateMouseInputMask="Motion"
    // The top's mouse handlers, `int __cdecl(const EVENT_DATA_MOUSE *, CSimpleTop
    // *)`, 0 when the UI took the event:
    //   OnMouseDown — the target is m_mouseCapture, else m_mouseFocus; it is
    //     raised, becomes m_mouseCapture and gets OnLayerMouseDown(evt, null).
    //   OnMouseUp — m_mouseCapture gets OnLayerMouseUp(evt, null); with no
    //     button left down the capture is cleared.
    //   OnMouseMove — the capture gets OnLayerTrackUpdate (its drag test), then
    //     the mouse lists are walked top stratum first and the first frame
    //     whose OnLayerTrackUpdate answers nonzero becomes m_mouseFocus, with
    //     OnLeave / OnEnter. CSimpleTop::OnLayerUpdate runs it again with
    //     &m_mousePosition while m_checkFocus is set.
    FUN_SIMPLETOP_ON_MOUSE_DOWN = 0x00495470,
    FUN_SIMPLETOP_ON_MOUSE_UP = 0x004947A0,
    FUN_SIMPLETOP_ON_MOUSE_MOVE = 0x004945A0,
    OFF_SIMPLE_TOP_MOUSE_FOCUS = 0x78,
    OFF_SIMPLE_TOP_MOUSE_CAPTURE = 0x7C,
    OFF_SIMPLE_TOP_CHECK_FOCUS = 0x120C,
    // m_eventqueue[NUM_SIMPLE_EVENTS][9 strata]: CSimpleSortedArray<FRAMEPRIORITY
    // *> {TSGrowableArray (data at +8), count at +0x10, ...}, 0x1C bytes; a
    // FRAMEPRIORITY starts with its frame.
    OFF_SIMPLE_TOP_EVENT_QUEUES = 0xD20,
    EVENT_QUEUE_STRIDE = 0x1C,
    OFF_EVENT_QUEUE_DATA = 0x8,
    OFF_EVENT_QUEUE_COUNT = 0x10,
    FRAME_STRATA_COUNT = 9,
    // m_eventqueue's iteration cursor: OnMouseMove's walk keeps its index here,
    // and removing a frame from the queue (FUN_SIMPLETOP_UNREGISTER_FOR_EVENT)
    // moves it back, so a walk survives scripts taking frames out.
    OFF_EVENT_QUEUE_CURSOR = 0x18,
    // OnLayerTrackUpdate — `int __thiscall(frame, const CMouseEvent &)`, ret 4:
    // starts a pending drag, then answers the hit test.
    VTBL_FRAME_ON_LAYER_TRACK_UPDATE = 0x7C,
    // OnLayerCursorEnter `__thiscall(frame, int motion)`, ret 4, and
    // OnLayerCursorExit `__thiscall(frame, int motion, int removal)`, ret 8: the
    // OnEnter / OnLeave scripts get `motion`.
    VTBL_FRAME_ON_ENTER = 0x90,
    VTBL_FRAME_ON_LEAVE = 0x94,
    // CSimpleTop::OnMouseMove (Frame::MotionFocus reproduces it):
    //   evt = CMouseEvent from the data, id EVENT_MOUSE_MOVE
    //   motion = data != &m_mousePosition (OnLayerUpdate's re-check passes it)
    //   with motion: unchanged x, y (NDC, data +0x14 / +0x18) returns 0; else
    //     VAR_MOUSE_EVENT_TIME = data time (+0x20)
    //   m_mousePosition = data
    //   m_movingFrame (StartMoving / StartSizing): MoveFrame(top, evt'), 0
    //     (evt' is filled the same way with id 0xFFFFFFFF)
    //   m_mouseMoveCallback `int __cdecl(const CMouseEvent *)` nonzero: 0
    //   the capture's OnLayerTrackUpdate (its drag test); the walk; the commit
    //     (m_mouseFocus, then OnLeave(motion, 0) / OnEnter(motion)); returns
    //     whether no frame took the move.
    OFF_SIMPLE_TOP_MOUSE_DATA = 0x1210, // m_mousePosition, the whole EVENT_DATA_MOUSE
    OFF_SIMPLE_TOP_MOVING_FRAME = 0xD0C,
    // m_moveResizeReason: why m_moveResizeFrame moves. LAYOUT (the Ctrl/Alt
    // layout drag) and TITLE (a title region) start on a press; OnMouseUp then
    // only stops the move. SCRIPT is StartMoving / StartSizing.
    OFF_SIMPLE_TOP_MOVE_RESIZE_REASON = 0xD10,
    MOVE_RESIZE_REASON_LAYOUT = 1,
    MOVE_RESIZE_REASON_TITLE = 2,
    OFF_SIMPLE_TOP_MOUSE_MOVE_CALLBACK = 0x123C,
    FUN_SIMPLETOP_MOVE_FRAME = 0x00493CE0, // __thiscall(top, const CMouseEvent *), ret 4
    VAR_MOUSE_EVENT_TIME = 0x00B499A4,
    OFF_MOUSE_DATA_X = 0x14,
    OFF_MOUSE_DATA_Y = 0x18,
    OFF_MOUSE_DATA_TIME = 0x20,
    // CSimpleTop::UnregisterForEvent `__thiscall(top, frame, CSimpleEventType,
    // int reposition)`, ret 0xC: takes the frame out of the queue. For the
    // mouse, unless repositioning: clears the capture if it is the frame, and
    // when it is m_mouseFocus clears it, sets m_checkFocus and, unless the
    // frame is being destroyed (object state 3), calls OnLeave(0, 1).
    FUN_SIMPLETOP_UNREGISTER_FOR_EVENT = 0x00495900,
    OFF_FRAME_OBJECT_STATE = 0xAC,
    FRAME_OBJECT_STATE_DESTROYING = 3,
    // OnLayerMouseDown / OnLayerMouseUp — `int __thiscall(frame, const
    // CMouseEvent &, const char *button)`, ret 8; a null button is the
    // event's own (and arms or ends a drag).
    VTBL_FRAME_ON_LAYER_MOUSE_DOWN = 0xAC,
    VTBL_FRAME_ON_LAYER_MOUSE_UP = 0xB0,
    // CMouseEvent: CEvent {vtable, refcount, m_id, m_param}, then MouseEventData
    // (EVENT_DATA_MOUSE's layout: mode, button bit, buttons still down, meta,
    // flags, x, y, wheel, time). The handlers build it from the EVENT_DATA_MOUSE
    // with VTBL_MOUSE_EVENT, refcount 0, param 0, then FUN_MOUSE_EVENT_FILL
    // (`CMouseEvent &__thiscall(event, const EVENT_DATA_MOUSE *)`, ret 4), which
    // copies the data and turns x, y from NDC into DDC: the hit tests read DDC.
    VTBL_MOUSE_EVENT = 0x009EAA04,
    FUN_MOUSE_EVENT_FILL = 0x00480DE0,
    OFF_MOUSE_EVENT_ID = 0x8,
    OFF_MOUSE_EVENT_DATA = 0x10,
    MOUSE_EVENT_DATA_SIZE = 0x24,
    OFF_MOUSE_DATA_MODE = 0x0,
    MOUSE_MODE_RELATIVE = 1, // mouse-look: the cursor hidden, moves as deltas
    OFF_MOUSE_DATA_BUTTON = 0x4,
    OFF_MOUSE_DATA_BUTTONS_DOWN = 0x8,
    EVENT_MOUSE_DOWN = 0x400500C8,
    EVENT_MOUSE_UP = 0x400500C9,
    EVENT_MOUSE_MOVE = 0x400500CA,

    // --- Soft targeting (src/target/, src/cursor/Hover, src/unit/Token*) ------------------
    //
    // The 3.80.2 Classic client's soft targeting on 3.3.5's own inputs. Verified
    // in the decompiled client and the disassembly; research notes in
    // ClassicAPI's docs/notes/soft-targeting-3802.md.

    // Objects. The object resolver (FUN_OBJECT_RESOLVE_BY_GUID) is null-safe out
    // of the world; the enumerator (FUN_CLNT_OBJ_MGR_ENUM_VISIBLE_OBJECTS) is not.
    OBJ_FLAGS_OBJECT = 0x01,
    OFF_CGOBJECT_TYPE_ID = 0x14, // 3 unit, 4 player, 5 game object
    OBJECT_TYPE_UNIT = 3,
    OBJECT_TYPE_PLAYER = 4,
    OBJECT_TYPE_GAMEOBJECT = 5,
    OBJECT_TYPE_CORPSE = 7,
    // Virtuals, all `__thiscall`: facing `float()`, the true render scale
    // (display scale times the object's) `float()`, CanHighlight `bool()` (the
    // world cursor's gate), the model `CM2Model *()` (a mounted unit's mount).
    OFF_CGOBJECT_VTBL_GET_FACING = 0x34,
    OFF_CGOBJECT_VTBL_GET_TRUE_SCALE = 0x7C,
    OFF_CGOBJECT_VTBL_CAN_HIGHLIGHT = 0xA4,
    OFF_CGOBJECT_VTBL_GET_MODEL = 0xD4,
    // CM2Model -> CM2Shared (+0x2C) flags (+0x08) bit 0: loaded. The bounding
    // box read (FUN_M2MODEL_GET_BOUNDING_BOX) waits for a load otherwise.
    OFF_M2MODEL_SHARED_PTR = 0x2C,
    OFF_M2SHARED_FLAGS = 0x08,
    M2SHARED_LOADED = 0x1,

    // Unit descriptor fields, relative to `[unit + OFF_UNIT_DESCRIPTOR]`.
    OFF_UNIT_FIELD_TARGET = 0x30,
    OFF_UNIT_FIELD_STAND_STATE = 0x110, // u8, 7 = dead
    OFF_UNIT_FIELD_DYNAMIC_FLAGS = 0x124,
    OFF_UNIT_FIELD_PVP_FLAGS = 0x1D1, // u8, UNIT_FIELD_BYTES_2 byte 1
    UNIT_STAND_STATE_DEAD = 7,
    UNIT_DYNFLAG_DEAD = 0x20,
    UNIT_FLAG_PET_IN_COMBAT = 0x800,
    UNIT_FLAG_POSSESSED = 0x01000000,
    UNIT_FLAG_NOT_SELECTABLE = 0x02000000,
    UNIT_PVP_FLAG_PVP = 0x1,
    UNIT_PVP_FLAG_FFA = 0x4,
    // CGUnit_C members: the creature cache record (type flags +0x0C, boss 0x4),
    // and the unit's melee victim (nonzero while it swings).
    OFF_UNIT_CREATURE_CACHE = 0x964,
    OFF_CREATURE_CACHE_TYPE_FLAGS = 0x0C,
    CREATURE_TYPE_FLAG_BOSS = 0x4,
    OFF_UNIT_MELEE_VICTIM = 0xA20,
    // CGPlayerData (`[player + OFF_CGPLAYER_INFO]`): duel arbiter, flags, team.
    OFF_PLAYER_DATA_DUEL_ARBITER = 0x00,
    OFF_PLAYER_DATA_FLAGS = 0x08,
    OFF_PLAYER_DATA_DUEL_TEAM = 0x20,
    PLAYER_FLAG_PVP_DESIRED = 0x200,
    PLAYER_FLAG_PVP_TIMER = 0x40000,
    // The player, or the vehicle the player drives (CGUnit_C::s_activeMover).
    VAR_ACTIVE_MOVER_GUID = 0x00CA1238,

    // Relations, all `__thiscall` on the asking unit: CanAssist(other, bool
    // ignoreFlags) ret 8; UnitReaction(other) ret 4 (>= 4 friendly);
    // IsDuelingWith(other) ret 4; IsInMeleeRange(other) ret 4 (both reaches +
    // 4/3, at least 5); FindRootVehicle(stop) ret 4 (the top vehicle, or null).
    // CanAttack is FUN_UNIT_CAN_ATTACK.
    FUN_UNIT_CAN_ASSIST = 0x007293D0,
    FUN_UNIT_REACTION = 0x007251C0,
    FUN_UNIT_IS_DUELING_WITH = 0x0071F5C0,
    FUN_UNIT_IS_IN_MELEE_RANGE = 0x0071B820,
    FUN_UNIT_FIND_ROOT_VEHICLE = 0x0074C650,
    // CGGameUI::IsInParty / IsPartyMember (party or raid) — `BOOL __cdecl(const
    // uint64 *)`; both answer true for the player too.
    FUN_IS_IN_PARTY = 0x005129F0,
    FUN_IS_IN_PARTY_OR_RAID = 0x00512A00,
    // CreatureType.dbc, pointer-anchored (g_creatureTypeDB 0x00AD3590 + 0x18;
    // read via FUN_DBC_GET_RECORD_PTR): flags +0x08, bit 0 = never
    // tab-targeted (critters).
    VAR_CREATURETYPE_DBC_ANCHOR = 0x00AD35A8,
    OFF_CREATURETYPE_FLAGS = 0x08,
    CREATURETYPE_FLAG_NO_TAB_TARGET = 0x1,

    // Camera. The world frame, its camera (position +0x08, near clip +0x38,
    // vtable +0x04 forward / +0x08 second row, both `__thiscall(cam, C3Vector
    // *out)` ret 4) and its view-projection, applied to (point - camera, 0).
    // C4Vector *__cdecl(out, v, m) transforms by it.
    VAR_WORLD_FRAME = 0x00B7436C,
    OFF_WORLD_FRAME_CAMERA = 0x7E20,
    OFF_WORLD_FRAME_VIEW_PROJECTION = 0x340,
    OFF_CAMERA_POSITION = 0x08,
    OFF_CAMERA_NEAR_CLIP = 0x38,
    VTBL_CAMERA_FORWARD = 0x04,
    VTBL_CAMERA_LEFT = 0x08,
    FUN_C44_TRANSFORM = 0x004C2270,
    // World::Intersect — `bool __cdecl(const C3Vector *start, const C3Vector
    // *end, C3Vector *hit, float *t /* in 1.0 */, uint flags, void *debug)`,
    // true on a hit. The result is in AL only (callers `test al, al`): the
    // rest of EAX is left over. The line-of-sight mask is 3.80.2's 0x900151
    // (FUN_1405f4940) on 3.3.5's bits: WORLD_QUERY_COLLISION_MASK (M2 and
    // WMO collision 0x1 / 0x10, terrain 0x100, object collision 0x100000)
    // and WMO_CAMERA 0x40, which skips faces flagged no-camera-collide.
    // 3.80.2's 0x800000 has no known meaning in 3.3.5 and is left out.
    FUN_WORLD_INTERSECT = 0x0077F310,
    WORLD_TRACE_LOS = 0x100151,

    // CGGameUI statics: the mouseover object (any kind), the open interaction
    // (the "npc" unit), the target.
    VAR_MOUSEOVER_GUID = 0x00BD07A0,
    VAR_INTERACT_TARGET_GUID = 0x00BD07A8,
    VAR_TARGET_GUID = 0x00BD07B0,

    // The world cursor's verdict. CGWorldFrame's per-type classifiers, all
    // `void __stdcall(object)`, read only the object and the player and end in
    // one of the three setters: CursorSetMode `void __cdecl(mode)`,
    // CursorResetMode `void __cdecl()`, CursorSetFromName `int __cdecl(path)`
    // (a named image, mode CURSOR_MODE_NAMED). A game object's mode comes
    // from CanChangeCursor `uint __thiscall(go)` (0 none). Unable forms are
    // mode + CURSOR_UNABLE_OFFSET.
    FUN_CURSOR_SET_MODE = 0x00616800,
    FUN_CURSOR_RESET_MODE = 0x00616920,
    FUN_CURSOR_SET_FROM_NAME = 0x00616830,
    FUN_CURSOR_TRACK_UNIT = 0x004F7A50,
    FUN_CURSOR_TRACK_CORPSE = 0x004F8000,
    FUN_GAMEOBJECT_CAN_CHANGE_CURSOR = 0x0070CE10,
    // CGGameObject_C::GetCursorFile — `__thiscall(go, char *buf, uint size)`.
    FUN_GAMEOBJECT_GET_CURSOR_FILE = 0x0070CEC0,
    CURSOR_MODE_POINT = 1,
    CURSOR_MODE_CAST = 2,
    CURSOR_MODE_ATTACK = 4,
    CURSOR_UNABLE_OFFSET = 26,
    CURSOR_MODE_NAMED = 0x35,

    // Script_GetGUIDFromToken's suffix walk — `bool __cdecl(const char *rest,
    // uint64 *guid, CGPlayer_C *player)`: `target` / `-target` / `pet` hops.
    // A known token naming nobody answers this sentinel, not false.
    FUN_PARSE_TRAILING_TOKENS = 0x0060AAA0,
    GUID_EMPTY_UNIT_TOKEN_LO = 0xFFFFFFFE,
    GUID_EMPTY_UNIT_TOKEN_HI = 0xFFFFFFFF,

    // A unit's field-change events (UNIT_HEALTH, …) need a nonzero watch mask
    // (unit + 0xA90): RegisterScript / UnregisterScript `__thiscall(unit, uint
    // bits)` ret 4 set and clear bits; UpdateScriptRegistration `__thiscall
    // (unit)` recomputes the mask from the engine's own reasons and drops
    // other bits. 0x10000 is free.
    FUN_UNIT_REGISTER_SCRIPT = 0x007158C0,
    FUN_UNIT_UNREGISTER_SCRIPT = 0x00715900,
    FUN_UNIT_UPDATE_SCRIPT_REGISTRATION = 0x00720960,
    UNIT_SCRIPT_REG_SOFT = 0x10000,

    // The interact path. CGGameUI::ClosestObjectMatch — `uint64 __cdecl(const
    // char *name, uint typeMask, int targetType, BOOL exact, float maxDist,
    // BOOL ignoreHostileTotems)`: the token resolver first, then a name.
    // OnSpriteRightClick — `int __cdecl(lo, hi)`: targets the object, then its
    // OnRightClick. ShowBlockedActionFeedback — `void __cdecl(object, type)`.
    FUN_CLOSEST_OBJECT_MATCH = 0x00520190,
    FUN_ON_SPRITE_RIGHT_CLICK = 0x005277B0,
    FUN_SHOW_BLOCKED_ACTION_FEEDBACK = 0x00513530,

    // CGUIBindings::LoadBinding — `void __thiscall(bindings, const char *file,
    // XMLNode *node, CStatus *status)`, ret 0xC. Reads the node's body once,
    // and ignores a name already defined.
    FUN_BINDINGS_LOAD_BINDING = 0x00564470,

    // --- Soft-target visuals (src/target/Soft*Highlight|Name|Circle|Icon) -----------------

    // The interface shown (SetUIVisibility, 0x00517C20), and the
    // `unitHighlights` cvar (int at OFF_CVAR_INT_VALUE). The engine lights the
    // target and the mouseover while either is on (0x00513CF0).
    VAR_UI_VISIBLE = 0x00AC80A8,
    VAR_CVAR_UNIT_HIGHLIGHTS = 0x00BD09DC,

    // CGUnit_C::ShouldShowNamePlate — `BOOL __thiscall(unit, CGWorldFrame *,
    // C3Vector *position)`, ret 8: whether the unit has a nameplate this
    // frame (PostAnimate 0x0072B350 binds or releases it). A friendly unit
    // needs the nameplateShowFriends cvar (int at OFF_CVAR_INT_VALUE of the
    // cvar at VAR_CVAR_NAMEPLATE_SHOW_FRIENDS); the per-kind, critter and
    // distance tests follow.
    FUN_UNIT_SHOULD_SHOW_NAMEPLATE = 0x0072B060,
    VAR_CVAR_NAMEPLATE_SHOW_FRIENDS = 0x00BD09C8,

    // CGObject_C::ShowHighlight / HideHighlight — `__thiscall(object, char
    // type)`: set / clear bit (type + 24) of +0xBC and light the model's
    // emissive in the highlight colour; the emissive goes dark only once no
    // bit is left. The engine uses type 0 (target) and 1 (mouseover).
    FUN_CGOBJECT_SHOW_HIGHLIGHT = 0x00743C70,
    FUN_CGOBJECT_HIDE_HIGHLIGHT = 0x00743BC0,
    HIGHLIGHT_SOFT_INTERACT = 2,

    // CGUnit_C::ShouldRenderName — `uint __thiscall(unit, uint unitNameMask)`
    // (vtable +0xD0). The target's branch: CanSelect (vtable +0xA8), and no
    // name while the interface shows and the unit has a nameplate (+0xC38) or
    // a chat bubble (+0xC3C); then 1 unless the unit is the active player.
    FUN_CGUNIT_SHOULD_RENDER_NAME = 0x00729C70,
    OFF_CGOBJECT_VTBL_CAN_SELECT = 0xA8,
    OFF_UNIT_NAMEPLATE = 0xC38,
    OFF_UNIT_CHAT_BUBBLE = 0xC3C,

    // CGWorldFrame's tracked-object draw — `void __fastcall(worldFrame)`,
    // inside RenderWorld (0x004F8EA0): the target's circle through its vtable
    // +0x6C (CGUnit_C::RenderTargetSelection 0x00725980), then clears the
    // slots. That draw: GetPosition `__thiscall(object, C3Vector *)`, radius
    // unit +0xB0C, colour vtable +0x78 `__thiscall(object, CImVector *)`, the
    // yaw matrix `__thiscall(object, C44Matrix *, const C3Vector *)`, the
    // ring's state `int __thiscall(object)` (0 = no texture), and the decal
    // `void __cdecl(const CAaBox *, const CImVector *, const C44Matrix *,
    // float 0.5, uint 0x200122, int 1, float 0.4)`, between the device's
    // push / pop `__thiscall(device)`.
    FUN_WORLDFRAME_RENDER_TRACKED = 0x004F6F90,
    FUN_CGOBJECT_GET_POSITION = 0x007446C0,
    OFF_UNIT_SELECTION_RADIUS = 0xB0C,
    OFF_CGOBJECT_VTBL_SELECTION_COLOR = 0x78,
    FUN_CGOBJECT_YAW_MATRIX = 0x00744150,
    FUN_SELECTION_CIRCLE_STATE = 0x00744EB0,
    // CGObject_C::s_selectionTexture (Textures\UnitSelectTexture.blp): the
    // HTEXTURE the ring's state binds as Texture0, read each time it runs.
    VAR_SELECTION_TEXTURE = 0x00CA12C4,
    FUN_DRAW_DECAL = 0x007E4370,
    DECAL_SELECTION_FLAGS = 0x200122,
    FUN_GX_PUSH = 0x00409670,
    FUN_GX_POP = 0x00685FB0,

    // The world icon's place. CGWorldFrame::GetScreenCoordinates —
    // `bool __thiscall(worldFrame, const C3Vector *world, float out[3],
    // uint *flags)`: layout units from the world frame's BOTTOMLEFT (a
    // nameplate's TOP goes there, 0x00725890), false off screen. The name
    // position is vtable +0x20 `__thiscall(object, C3Vector *)`. The raid
    // marker above it: the name (when the model's draw callback is the name
    // draw, its argument is the name record: text +0x08, height +0x30) plus
    // ObjectNameScale `float __cdecl(object)` x 0.2 (0x007E5640). The marker's
    // index `uint __cdecl(lo, hi)` (8+ none) and whether it draws `int
    // __thiscall(object, uint index)`.
    FUN_WORLDFRAME_GET_SCREEN_COORDS = 0x004F6D20,
    OFF_CGOBJECT_VTBL_GET_NAME_POSITION = 0x20,
    OFF_MODEL_DRAW_CALLBACK = 0x1BC,
    OFF_MODEL_DRAW_CALLBACK_ARG = 0x1C0,
    FUN_NAME_DRAW = 0x007E6090,
    OFF_NAME_RECORD_TEXT = 0x08,
    OFF_NAME_RECORD_HEIGHT = 0x30,
    FUN_OBJECT_NAME_SCALE = 0x007E5420,
    FUN_RAID_TARGET_INDEX = 0x005728C0,
    FUN_SHOULD_DRAW_RAID_MARKER = 0x007E5340,

    // The world cursors' names, by mode (1 .. CURSOR_MODE_NAMED - 1), as
    // `Interface\Cursor\%s.blp`. Quest modes have no soft-target icon.
    VAR_CURSOR_NAMES = 0x00AD2808,
    CURSOR_MODE_QUEST = 23,
    CURSOR_MODE_QUEST_TURN_IN = 25,

    // A texture region from C++: CSimpleTexture::SetTexture's filter default
    // (CSimpleFrame's textures, 0x00485AF0), CLayoutFrame::ClearAllPoints
    // `__thiscall(layout)`, and the layout's SetWidth / SetHeight at vtable
    // +0x1C / +0x20 `__thiscall(layout, float)`.
    VAR_TEXTURE_FILTER_DEFAULT = 0x00AC0F00,
    FUN_LAYOUT_CLEAR_ALL_POINTS = 0x0048A510,
    VTBL_LAYOUT_SET_HEIGHT = 0x20,
    FRAMEPOINT_TOP = 1,
    FRAMEPOINT_BOTTOM = 7,

    // --- Soft-target tooltip (src/target/SoftTargetTooltip, src/unit/TokenExtensions) ----

    // CGGameUI::m_gameTooltip (GameTooltip) and m_UISimpleParent (UIParent).
    // The world mouseover (CGGameUI::HandleObjectTrackChange 0x0051F790)
    // shows a unit with SetDefaultAnchor (`void __thiscall(tooltip)`: runs
    // OnTooltipSetDefaultAnchor) then SetUnit (`int __thiscall(tooltip, const
    // WOWGUID *guid, BOOL showHealth = 1, const WOWGUID *healthGuid = 0, BOOL
    // hideOffline = 0)`), and a game object with SetOwner (`void
    // __thiscall(tooltip, CSimpleFrame *owner, int anchor, float x, float
    // y)`: UIParent at the cursor) when its FloatingTooltip virtual (`int
    // __thiscall(object)`) answers nonzero, else SetDefaultAnchor, then
    // FUN_GAMETOOLTIP_BUILD_GAMEOBJECT.
    VAR_GAMETOOLTIP = 0x00BD0774,
    VAR_UI_SIMPLE_PARENT = 0x00BD0778,
    FUN_TOOLTIP_SET_DEFAULT_ANCHOR = 0x005143F0,
    FUN_TOOLTIP_SET_UNIT = 0x00621070,
    FUN_TOOLTIP_SET_OWNER = 0x0061EA00,
    OFF_CGOBJECT_VTBL_FLOATING_TOOLTIP = 0xAC,
    TOOLTIP_ANCHOR_CURSOR = 8,

    // Script_GetTokenFromGUID — `const char *__cdecl(const WOWGUID *guid)`:
    // the one token GameTooltip:GetUnit (0x0061DAD0) answers. Its order:
    // player, vehicle, pet, partyN / partypetN, raidN / raidpetN, arenaN /
    // arenapetN, bossN, target, focus, npc, mouseover; else null.
    FUN_SCRIPT_GET_TOKEN_FROM_GUID = 0x0060B0B0,
    VAR_FOCUS_GUID = 0x00BD07D0,

    // --- AnyTarget fallbacks (src/target/AnyTargetFallback) -----------------------------

    // CGPetInfo::SendPetAction — `void __cdecl(const PetAction *action, const
    // WOWGUID *target, BOOL useGiven)`: every pet action — the pet bar,
    // CastPetAction, PetAttack, and pet spells from the spellbook or
    // CastSpellByName. Without useGiven, a target of 0 falls back to the
    // target. The attack order runs each pet's VerifyAttackIconPressed with
    // the same useGiven: with 0 the pet attacks the target (a friendly one:
    // the nearest enemy, through TargetNearestEnemy); with 1 it attacks the
    // unit given, and selects nothing (only the player's check selects).
    FUN_PET_SEND_PET_ACTION = 0x005D4210,
    // Script_DoEmote — `int __cdecl(lua_State *)`: the emote goes to the
    // target unless arg 2 is a name (not empty, not starting with '%'),
    // through CGPlayer_C::SendTextEmote — `void __thiscall(player, const
    // EmotesTextRec *, WOWGUID target)`, ret 0xC, its only caller.
    FUN_SCRIPT_DO_EMOTE = 0x00500980,
    FUN_PLAYER_SEND_TEXT_EMOTE = 0x006DD9E0,

    // --- Target reasons (src/target/Reason, nameplate/Alpha, AutoTarget) ----------------

    // CGGameUI::Target — `void __cdecl(WOWGUID guid)` (by value, 8 bytes). 0
    // saves the target as the last one and clears it; any other GUID: the
    // taint, charm and awaiting-spell gates (Spell_C_IsTargeting `bool
    // __cdecl()`: the click binds the spell instead), nothing for the same
    // target, then last = target (also when it is 0), ClearTarget(old, 0),
    // the new target, PLAYER_TARGET_CHANGED through FrameScript_SignalEvent
    // `void __cdecl(int index, const char *format, ...)`, and the melee
    // attack carried to it. It lights the new target (highlight type 0)
    // while the interface shows or unitHighlights is on.
    FUN_GAMEUI_TARGET = 0x00524BF0,
    FUN_SPELL_IS_TARGETING = 0x007FD620,
    FUN_FRAMESCRIPT_SIGNAL_EVENT_VARARGS = 0x0081B530,
    VAR_LAST_TARGET_GUID = 0x00BD07B8,
    HIGHLIGHT_TARGET = 0,

    // CGGameUI::ClearTarget — `void __cdecl(WOWGUID guid, BOOL send)`: clears
    // the target when it is `guid` (or for 0); with `send` it also tells the
    // server and fires PLAYER_TARGET_CHANGED. Target calls it with 0 before
    // it sets the new one; every other clear (ClearTarget, a deselect click,
    // a party or raid member leaving, an object going away) sends.
    FUN_GAMEUI_CLEAR_TARGET = 0x005241B0,

    // TargetAttacker — `void __cdecl(const WOWGUID *attacker)`: the engine's
    // own auto-target, Target(attacker) while there is no target. Called when
    // a unit attacks the player or starts a spell on them.
    FUN_TARGET_ATTACKER = 0x00755020,

    // Script_ClearTarget — `int __cdecl(lua_State *)`: clears the target and
    // returns 1, or nil when there was none.
    FUN_SCRIPT_CLEAR_TARGET = 0x00525FC0,

    // CGGameUI::HandleSpriteClick — `int __cdecl(const CSpriteClickEvent *)`:
    // a mouse click on an object in the world, handed to OnSpriteLeftClick
    // (0x005274F0) or OnSpriteRightClick (FUN_ON_SPRITE_RIGHT_CLICK), both of
    // which can target it. The Interact Key calls OnSpriteRightClick itself.
    FUN_GAMEUI_HANDLE_SPRITE_CLICK = 0x00527870,

    // TargetNearestEnemy — `void __cdecl(BOOL reverse, UNIT_TARGET_TYPE
    // type)`: the engine's tab search. Every TargetNearest* script runs it,
    // and so does the melee attack with no target (0x0072C136). It refuses
    // while lua_tainted is set (blocked-action feedback, no target).
    FUN_TARGET_NEAREST_ENEMY = 0x00524FC0,
    // UnitMatchesTargetType — the search's predicate, register-called: ECX
    // the searcher, EDX the unit, EAX the type; returns int in EAX. Enemy:
    // attackable, alive, not shown or lying dead. Friend: assistable, health
    // above 0. The player types add the player test; party and raid ask the
    // group; any other type matches.
    FUN_UNIT_MATCHES_TARGET_TYPE = 0x00518E40,
    UNIT_TARGET_ANY = 0,
    UNIT_TARGET_ENEMY = 1,
    UNIT_TARGET_ENEMY_PLAYER = 2,
    UNIT_TARGET_FRIEND = 3,
    UNIT_TARGET_FRIEND_PLAYER = 4,
    UNIT_TARGET_PARTY_MEMBER = 5,
    UNIT_TARGET_RAID_MEMBER = 6,

    // The target's circle, CGUnit_C::RenderTargetSelection —
    // `void __thiscall(unit)` (vtable +0x6C), drawn by
    // FUN_WORLDFRAME_RENDER_TRACKED for the target only.
    FUN_UNIT_RENDER_TARGET_SELECTION = 0x00725980,

    // CGNamePlateFrame::OnLayerUpdate — `void __thiscall(plate, float
    // elapsedSec)`: first the plate's frame level, then its alpha through
    // CSimpleFrame::SetFrameAlpha `void __thiscall(frame, uint8_t)`: 0xFF
    // with no target or for the target's plate, else 0x7F. Then the frame's
    // own OnLayerUpdate, which runs the plate's Lua OnUpdate. The plate's
    // unit GUID is at +0x2A8.
    FUN_NAMEPLATE_ON_LAYER_UPDATE = 0x0098E9F0,
    // Its frame level is one direct call: `SetFrameLevel(plate, target's ?
    // 20 : 10, 1)`, the E8 at SITE_NAMEPLATE_UPDATE_LEVEL.
    SITE_NAMEPLATE_UPDATE_LEVEL = 0x0098EA22,
    FUN_FRAME_SET_FRAME_ALPHA = 0x0048EA10,
    OFF_NAMEPLATE_GUID = 0x2A8,
    NAMEPLATE_ALPHA_DIM = 0x7F,
    NAMEPLATE_ALPHA_FULL = 0xFF,

    // --- Action targeting (src/target/SoftCast, SoftAttack, AutoTarget) ---------------

    // Spell_C_CastSpell — `bool __cdecl(CGUnit_C *caster, int spellId,
    // CGItem_C *item, WOWGUID target, PendingSpellCast *cast, bool
    // confirmed)`, the GUID by value (8 bytes). Every cast request goes
    // through it: action buttons, CastSpellByName / CastSpellByID, the
    // spellbook, item use, pet spells (the pet as caster). A Lua call with no
    // unit hands it the target (Script_GetGUIDFromToken's nil-token answer);
    // 0 also falls back to the target inside (the range check and the arm).
    // A request it re-enters with its own `cast` (a delayed trajectory cast)
    // carries the GUID the first pass resolved.
    FUN_SPELL_C_CAST_SPELL = 0x0080CCE0,
    // CGActionBar::HasValidTarget — `BOOL __cdecl(uint slot, WOWGUID target,
    // int *inRange)`, the GUID by value: IsActionInRange's answer (its only
    // caller). With no unit (0) it takes the macro's unit, then runs
    // FUN_SPELL_RANGE_CHECK_SELECTED for the player (or the pet, for a pet
    // spell) once, where 0 is the target.
    FUN_ACTIONBAR_HAS_VALID_TARGET = 0x005A94C0,
    // Spell.dbc Targets cast-flags dword in the copied record, and its
    // TARGET_FLAG_DEST_LOCATION bit (a ground-targeted spell).
    OFF_SPELL_TARGETS = 0x40,
    SPELL_TARGET_FLAG_DEST_LOCATION = 0x40,

    // CGUnit_C::VerifyAttackIconPressed — `int __thiscall(CGUnit_C *, WOWGUID
    // *target, BOOL useGiven, int checkRange, bool autoTarget, bool
    // showErrors)`, ret 0x14. The melee attack's target check, called by
    // OnAttackIconPressed (AttackTarget, StartAttack, a melee-starting spell's
    // swing) and by the cast request for spells that start combat. Without
    // useGiven: no GUID takes the target; a friendly unit is dropped and
    // (autoTarget) the nearest enemy is targeted; any other unit is selected
    // and read back. Then, for the player, the unit is selected again, and
    // the state, range and CanAttack tests run. Nonzero when `*target` holds
    // a unit to attack.
    FUN_UNIT_VERIFY_ATTACK = 0x0072BDB0,
    // CGPlayer_C::MeleeModeEnter — `void __thiscall(CGPlayer_C *, const
    // WOWGUID *target)`, ret 4. Starts the swing (CMSG_ATTACKSWING) after the
    // check: reached from CombatModeEnter (OnAttackIconPressed), from the
    // cast request for a spell that starts the attack, and from the
    // auto-ranged handler. It selects the unit (CGGameUI::Target at
    // 0x006E2780) before sending the swing.
    FUN_PLAYER_MELEE_MODE_ENTER = 0x006E2610,
    // CGPlayer_C::AutoCombatModeEventHandler — `int __cdecl(const void *,
    // void *)`, the EVENT_ID_IDLE step CombatModeEnter registers while the
    // auto-ranged attack is on: it enters melee in melee range, else casts
    // the auto-ranged spell. Its unit is the target, read once by
    // `mov ecx,[VAR_TARGET_GUID+4]` (0x006E2C0D, 8B 0D) and
    // `mov eax,[VAR_TARGET_GUID]` (0x006E2C13, A1); the OPERAND_ addresses
    // are those loads' 4-byte absolute operands.
    FUN_PLAYER_AUTO_COMBAT_STEP = 0x006E2BE0,
    OPERAND_AUTO_COMBAT_TARGET_HI = 0x006E2C0F,
    OPERAND_AUTO_COMBAT_TARGET_LO = 0x006E2C14,

    // --- Clipboard (src/clipboard/) ------------------------------------------
    //
    // The Win32 clipboard pair the edit box's Ctrl+C / Ctrl+V reach, through
    // the OsClipboardGetString (0x00872280) / OsClipboardPutString (0x008722A0)
    // wrappers that pass the device window. Both `__cdecl`:
    //   char *IOsClipboardGetString(HWND window) — an SMemAlloc'd UTF-8 copy,
    //       or null; the caller frees it with SMemFree (OsClipboardFreeString).
    //   int IOsClipboardPutString(const char *utf8, HWND window) — 1 on success.
    // The engine goes through CF_TEXT in the ANSI code page, so text outside
    // that code page reads back as '?'.
    FUN_OS_CLIPBOARD_GET_STRING_IMPL = 0x008726F0,
    FUN_OS_CLIPBOARD_PUT_STRING_IMPL = 0x008727E0,
    FUN_OS_CLIPBOARD_PUT_STRING = 0x008722A0, // int __cdecl(const char *utf8)

    // GxuFontStripEscapeCodes — `const char *__cdecl(const char *text, uint
    // length, uint mask, char *out, uint outSize)`. Copies `length` bytes of
    // `text` into `out` with the escape codes `mask` selects removed; never
    // lengthens, always terminates `out`. CSimpleEditBox::CopyToClipboard
    // (0x009632D0) strips with GXU_STRIP_MASK_COPY, as 3.80.2's CopyToClipboard
    // does with removeMarkup.
    FUN_GXU_FONT_STRIP_ESCAPE_CODES = 0x006BDC50,
    GXU_STRIP_MASK_COPY = 0x1500,

    // --- Nameplates (src/nameplate/) -------------------------------------------
    //
    // The engine's shown plates are a TSList<CGNamePlateFrame> at 0x00ADAA80
    // (s_namePlates); its first node is the terminator's next pointer,
    // VAR_NAMEPLATE_LIST_HEAD, and a node pointer with bit 0 set (or null)
    // ends the walk. Each frame links to the next at OFF_NAMEPLATE_LINK_NEXT
    // and carries its unit's GUID at OFF_NAMEPLATE_GUID; the unit points back
    // at OFF_UNIT_NAMEPLATE. NamePlateClearAll (0x00727130) walks the list
    // this way. Hidden frames sit on s_unusedNamePlates (0x00ADAA8C) and are
    // reused, never freed.
    // (OFF_NAMEPLATE_GUID and OFF_UNIT_NAMEPLATE are defined with the
    // soft-target offsets above.)
    VAR_NAMEPLATE_LIST_HEAD = 0x00ADAA88,
    OFF_NAMEPLATE_LINK_NEXT = 0x2A0,
    // CGUnit_C::DestroyNamePlate — `void __thiscall(unit)`: hides the unit's
    // plate and moves it to the unused list; returns at once for a unit with
    // none. The unit-per-frame update (PostAnimate 0x0072B350) calls it when
    // a unit stops showing its plate. NamePlateClearAll and the unit's
    // destructor release plates inline instead.
    FUN_UNIT_DESTROY_NAMEPLATE = 0x00725840,
    // The square of the farthest a unit's plate shows from the camera's
    // target, in yards: 1681 (41 yards). A plain .data float that only
    // ShouldShowNamePlate (FUN_UNIT_SHOULD_SHOW_NAMEPLATE, at 0x0072B331)
    // reads; it skips the test on arena maps.
    VAR_NAMEPLATE_MAX_DISTANCE_SQ = 0x00ADAA7C,
    // CGNamePlateFrame::Initialize — `void __thiscall(plate, CGUnit_C *)`,
    // ret 4: binds a plate to its unit each time the unit acquires it
    // (NamePlateAddOrUpdate 0x007256C0). It sizes the plate from two .data
    // floats in layout units, width 0.1 and height 0.025, read by nothing
    // else, and lays the engine's own regions out from them; it empties the
    // cast bar, which the acquire then fills again with
    // CGUnit_C::UpdateSpellCastBars `void __thiscall(unit, uint32_t timeMs)`
    // (OsGetAsyncTimeMs's clock).
    FUN_NAMEPLATE_INITIALIZE = 0x0098F390,
    VAR_NAMEPLATE_WIDTH = 0x00B2DA74,
    VAR_NAMEPLATE_HEIGHT = 0x00B2DA70,
    FUN_UNIT_UPDATE_SPELL_CAST_BARS = 0x00720E50,
    // CGUnit_C::SetNamePlateFocus (0x007271D0) picks the plate under the
    // cursor for the world frame's hover and clicks: the nearest plate, not
    // the locked target's, whose layout's CLayoutFrame::PtInFrameRect
    // `int __thiscall(layout, const C2Vector *ddc)` holds the point. That
    // test is the direct call at SITE_NAMEPLATE_FOCUS_HIT_TEST (an E8 rel32
    // at the address, so the operand is the next 4 bytes). The plate is the
    // layout - OFF_FRAME_LAYOUT.
    SITE_NAMEPLATE_FOCUS_HIT_TEST = 0x0072722D,
    FUN_LAYOUT_PT_IN_FRAME_RECT = 0x00489270,
    // FrameScript event index of DISPLAY_SIZE_CHANGED.
    EVENT_DISPLAY_SIZE_CHANGED = 0x1C1,
    // The per-kind cvars ShouldShowNamePlate reads (int at OFF_CVAR_INT_VALUE)
    // for a unit a player owns (its charmer, else its creator, is a player):
    // a totem (creature type 11), else a guardian (a creator and no
    // summoner), else a pet, each for its side. CGGameUI::RegisterGameCVars
    // (0x0051D9B0) points these globals at nameplateShowEnemyPets /
    // Guardians / Totems and nameplateShowFriendlyPets / Guardians / Totems on
    // every UI load, before UIBindings::Initialize.
    VAR_CVAR_NAMEPLATE_SHOW_ENEMY_PETS = 0x00BD09BC,
    VAR_CVAR_NAMEPLATE_SHOW_ENEMY_GUARDIANS = 0x00BD09C0,
    VAR_CVAR_NAMEPLATE_SHOW_ENEMY_TOTEMS = 0x00BD09C4,
    VAR_CVAR_NAMEPLATE_SHOW_FRIENDLY_PETS = 0x00BD09CC,
    VAR_CVAR_NAMEPLATE_SHOW_FRIENDLY_GUARDIANS = 0x00BD09D0,
    VAR_CVAR_NAMEPLATE_SHOW_FRIENDLY_TOTEMS = 0x00BD09D4,
    // CGUnit_C::CanCooperate — `bool __thiscall(unit, CGUnit_C *other)`.
    // ShouldShowNamePlate takes a player as friendly when the active player
    // can cooperate with it, any other unit when the active player cannot
    // attack it (FUN_UNIT_CAN_ATTACK).
    FUN_UNIT_CAN_COOPERATE = 0x00729B30,
    // CGUnit_C::UnitNameplatesReposition — `void __cdecl(CGWorldFrame *)`:
    // CGWorldFrame's render calls it while the reposition flag (bit 0 of
    // OFF_WORLD_FRAME_NAMEPLATE_FLAGS, set by SetNamePlateUpdate `__thiscall
    // (worldFrame)` whenever a plate's point moves) is set, and clears the
    // flag after. Each shown plate's TOP goes to its point at
    // OFF_NAMEPLATE_POSITION (C3Vector: layout x, y from the world frame's
    // BOTTOMLEFT, then depth) with FUN_LAYOUT_SET_POINT(plate layout, TOP,
    // world frame layout, BOTTOMLEFT, x, y, 1) and CSimpleFrame::SetFrameDepth
    // `__thiscall(frame, float depth, int force)` ret 8 (depth = z - the world
    // frame layout's depth at OFF_FRAME_LAYOUT_DEPTH); nameplateAllowOverlap
    // 0 (cvar at VAR_CVAR_NAMEPLATE_ALLOW_OVERLAP) uses the never-overlapping
    // grid instead. Then CLayoutFrame::ResizePending `void __cdecl()`.
    FUN_UNIT_NAMEPLATES_REPOSITION = 0x00725890,
    FUN_WORLDFRAME_SET_NAMEPLATE_UPDATE = 0x004F5D80,
    OFF_WORLD_FRAME_NAMEPLATE_FLAGS = 0xB10,
    OFF_NAMEPLATE_POSITION = 0x2E0,
    FUN_FRAME_SET_FRAME_DEPTH = 0x0048F5D0,
    OFF_FRAME_LAYOUT_DEPTH = 0x80, // CLayoutFrame::m_layoutDepth (layout +0x60)
    FUN_LAYOUT_RESIZE_PENDING = 0x004898B0,
    VAR_CVAR_NAMEPLATE_ALLOW_OVERLAP = 0x00BD09D8,
    // SmartScreenRectPositionFrame — `void __cdecl(int grid, CSimpleFrame
    // *frame, CSimpleFrame *parent, const C3Vector *position, int center)`:
    // the never-overlapping seat. It measures the frame with its layout's
    // GetWidth / GetHeight (`float __thiscall(layout)`, VTBL_LAYOUT_GET_*),
    // moves the rect off every rect already in the grid, clamps it onto the
    // screen (x within half the width of each side, the top within half the
    // height of the bottom and the top), adds it to the grid and anchors the
    // frame's TOP (CENTER with `center`) there. CGWorldFrame's render empties
    // the plates' grid before each UnitNameplatesReposition. The grids are
    // TSGrowableArray<CRect> from VAR_SMART_SCREEN_RECT_GRIDS, a rect being
    // {top, left, bottom, right}; FUN_SMART_SCREEN_RECT_GRID_NEW `CRect
    // *__thiscall(grid)` appends a zeroed one.
    FUN_SMART_SCREEN_RECT_POSITION_FRAME = 0x00615E10,
    VAR_SMART_SCREEN_RECT_GRIDS = 0x00C25CAC,
    SMART_SCREEN_RECT_GRID_STRIDE = 0x10,
    SRECTGRID_NAMEPLATES = 0,
    FUN_SMART_SCREEN_RECT_GRID_NEW = 0x00615660,
    VTBL_LAYOUT_GET_WIDTH = 0x28,
    VTBL_LAYOUT_GET_HEIGHT = 0x2C,
    // CGNamePlateFrame's vtable, which its constructor (0x0098F790) writes: a
    // plate is a CSimpleFrame, so its Lua object takes the Frame methods.
    VTBL_NAMEPLATE = 0x00AA36F8,
    // CGUnit_C::GetCreatureClassification — `uint32 __thiscall(unit)`: the
    // index UnitClassification names (1 elite, 2 rareelite, 3 worldboss), 0
    // for a pet or a unit with no creature record. A boss is the creature
    // record's CREATURE_TYPE_FLAG_BOSS (CGUnit_C::IsBossMob, 0x00715D70).
    FUN_UNIT_GET_CREATURE_CLASSIFICATION = 0x00718A00,
    // The plate's name text (CSimpleFontString at OFF_NAMEPLATE_NAME_TEXT)
    // takes its colour through CSimpleRegion::SetVertexColor `void
    // __thiscall(region, const CImVector *)`, ret 4, which returns at once
    // when the colour is the one it holds. The plate writes white in
    // Initialize, in OnLoseFocus `void __thiscall(plate)` and when its damage
    // feedback ends; yellow in OnGainFocus (0x0098E910) while it holds the
    // mouse focus (CGUnit_C::s_namePlateFocus, VAR_NAMEPLATE_FOCUS, still the
    // plate while its OnLoseFocus runs); red for 5000 ms in
    // TriggerDamageFeedback (0x0098E5B0), the time left at
    // OFF_NAMEPLATE_FEEDBACK_MS. The feedback's end is in OnLayerUpdate: while
    // the time left was >= 0 it counts down, and on reaching <= 0 the plate
    // calls FUN_NAMEPLATE_SET_NAME_RGBA `void __thiscall(fontString, float r,
    // float g, float b, float a)`, ret 0x10, its only caller, with yellow
    // while the glow shows and white otherwise. Initialize leaves the time
    // at 0, so the plate's first update writes that colour too.
    FUN_REGION_SET_VERTEX_COLOR = 0x00487A10,
    FUN_NAMEPLATE_ON_LOSE_FOCUS = 0x0098E980,
    FUN_NAMEPLATE_SET_NAME_RGBA = 0x0098E850,
    VAR_NAMEPLATE_FOCUS = 0x00CA1204,
    OFF_NAMEPLATE_NAME_TEXT = 0x2D0,
    OFF_NAMEPLATE_FEEDBACK_MS = 0x2F0,
    // CGNamePlateFrame::UpdateColorDisplay — `void __thiscall(plate,
    // CGUnit_C *unit)`, ret 4: colours the health bar by the unit's reaction
    // to the player (class colour for a hostile player under
    // ShowClassColorInNameplate). Initialize ends with it, and the engine
    // calls it again whenever the unit's reaction can change
    // (CGUnit_C::UpdateUnitNameColor 0x00715530, the plate refresh flag in
    // NamePlateAddOrUpdate). Its class colours are a CImVector (BGRA) table
    // indexed by class ID; IDs 0 and 10 hold black.
    FUN_NAMEPLATE_UPDATE_COLOR_DISPLAY = 0x0098EE30,
    VAR_NAMEPLATE_CLASS_COLORS = 0x00B2DA20,
    NAMEPLATE_CLASS_COLOR_COUNT = 12,
    // Script_UnitIsFriend("player", unit) is the player's
    // CGUnit_C::IsFriendly `bool __thiscall(unit, CGUnit_C *other)`, ret 4
    // (reaction to `other` at least friendly), or CGGameUI::IsRaidMemberOrPet
    // `BOOL __cdecl(const WOWGUID *)` (the player, the player's pet, a party
    // or raid member or its pet). Script_UnitInParty is CGPartyInfo::IsMember
    // `BOOL __cdecl(const WOWGUID *)`: the player or a member of the party.
    FUN_UNIT_IS_FRIENDLY = 0x00514050,
    FUN_GAMEUI_IS_RAID_MEMBER_OR_PET = 0x00512A30,
    FUN_PARTY_IS_MEMBER = 0x0052C680,

    // ---- Ground spells at the cursor or a unit (src/spell/GroundTarget.cpp) -
    //
    // The script functions that take a unit token at argument 2 and read it
    // with Script_GetGUIDFromToken, which refuses "cursor": CastSpellByName,
    // CastSpellByID, UseItemByName, UseInventoryItem (`int __cdecl(lua_State
    // *)`).
    FUN_SCRIPT_CAST_SPELL_BY_NAME = 0x00540310,
    FUN_SCRIPT_CAST_SPELL_BY_ID = 0x0053E060,
    FUN_SCRIPT_USE_ITEM_BY_NAME = 0x0051CD00,
    FUN_SCRIPT_USE_INVENTORY_ITEM = 0x005EA630,
    // The spell waiting for a target (PendingSpellCast *, its spell ID at
    // OFF_PENDING_CAST_SPELL_ID) and the targets it still needs
    // (TARGET_FLAG_*: 0x20 source location, 0x40 dest location are ground).
    VAR_SPELL_TARGETING_CAST = 0x00D3F4E4,
    VAR_SPELL_NEED_TARGETS = 0x00D3F4E0,
    OFF_PENDING_CAST_SPELL_ID = 0x20,
    // CGInputControl::UpdateMouseMode — `void __thiscall(input, BOOL force)`.
    // Spell_C_CastSpell (0x0080CCE0) sets VAR_SPELL_TARGETING_CAST, adds the
    // spell-targeting mouse mode (0x10) and calls it. Every clear of the cast
    // drops that mode and calls it at once: the send once the target is
    // chosen (Spell_C::SendPendingCast 0x0080AC90, two sites) and the
    // failed-or-go path a cancel and a failure take (0x007FECC0). Only
    // Spell_C_Initialize clears it without the call.
    FUN_INPUT_CONTROL_UPDATE_MOUSE_MODE = 0x005FA890,
    // The effects of an enchant, oil or stone: ENCHANT_ITEM,
    // ENCHANT_ITEM_TEMPORARY and ENCHANT_ITEM_PRISMATIC.
    SPELL_EFFECT_ENCHANT_ITEM = 53,
    SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY = 54,
    SPELL_EFFECT_ENCHANT_ITEM_PRISMATIC = 156,
    // What an item must be to take the enchant, as the item click
    // (CGGameUI::CastItemSpell 0x005210D0) reads them from the spell's
    // record: EquippedItemClass, EquippedItemSubClassMask (bit per subclass;
    // 0 = any), EquippedItemInventoryTypeMask (bit per INVTYPE; 0 = any), and
    // each effect's EffectMiscValueB. For an enchant effect a non-zero misc B
    // names an ITEM_CLASS_TRADE_GOODS subclass (a vellum) that takes the
    // enchant whatever the masks say. A charter (ITEM_FLAG_PETITION, in
    // OFF_ITEMSTATS_FLAGS) takes none.
    OFF_SPELL_EQUIPPED_ITEM_CLASS = 0x110,
    OFF_SPELL_EQUIPPED_ITEM_SUBCLASS_MASK = 0x114,
    OFF_SPELL_EQUIPPED_ITEM_INV_TYPE_MASK = 0x118,
    OFF_SPELL_EFFECT_MISC_VALUE_B = 0x1C4,
    ITEM_CLASS_TRADE_GOODS = 7,
    ITEM_FLAG_PETITION = 0x2000,
    // The level test the cast makes before it sends an item target —
    // `bool __cdecl(const PendingSpellCast *, const SpellRec *, uint32 guidLo,
    // uint32 guidHi, int32 *reason)` (AL). For each enchant effect: the
    // item's required level, else its item level, must reach the spell's
    // BaseLevel (unless the spell allows a low-level target), and the item
    // level must not exceed the spell's MaxLevel where the cast applies one
    // (0x007FFAC0). True when the item's stats are not cached. Writes only
    // `reason`.
    FUN_SPELL_CHECK_ITEM_REQUIREMENT = 0x007FFB60,
    SPELL_NEED_TARGETS_GROUND = 0x60,
    // Spell_C_HandleTerrainClick — `bool __cdecl(const CTerrainClickEvent *)`
    // (AL): binds the event's point {WOWGUID transport, C3Vector point, int
    // button} to the first ground target the spell needs, and sends the cast
    // when it needs nothing more. Spell_C_StopTargeting — `void __cdecl()`:
    // cancels the spell waiting for a target, unreported. Spell_C_CancelSpell
    // — `void __cdecl(PendingSpellCast *, bool stopRecast, bool notifyServer,
    // int reason)`: reports `reason` (SPELL_FAILED_NOT_HERE "You can't do that
    // here") unless it is SPELL_FAILED_DONT_REPORT.
    FUN_SPELL_HANDLE_TERRAIN_CLICK = 0x0080C340,
    FUN_SPELL_STOP_TARGETING = 0x00809A60,
    FUN_SPELL_CANCEL_SPELL = 0x00806200,
    SPELL_FAILED_NOT_HERE = 60,
    // CGWorldFrame::SetupDefaultAction — `int __thiscall(worldFrame)`: the
    // pick a click would use, at the mouse: HIT_NONE 0, HIT_GROUND 1,
    // HIT_OBJECT 2, HIT_WORLD_OBJECT 3, into the world frame's
    // HITTESTRESULT at OFF_WORLD_FRAME_HIT {WOWGUID, C3Vector point, float
    // distance, C3Segment ray}. While a spell waits for a ground target only
    // the ground is picked. It picks nothing while the cursor is hidden:
    // CGInputControl (pointer at VAR_INPUT_CONTROL) mouse-mode bit
    // INPUT_MOUSE_MODE_CURSOR_ON at OFF_INPUT_CONTROL_MOUSE_MODE.
    FUN_WORLDFRAME_SETUP_DEFAULT_ACTION = 0x004FA570,
    OFF_WORLD_FRAME_HIT = 0x2E0,
    OFF_HIT_POINT = 0x08,
    OFF_HIT_RAY_START = 0x18,
    HIT_NONE = 0,
    HIT_GROUND = 1,
    HIT_WORLD_OBJECT = 3,
    VAR_INPUT_CONTROL = 0x00C24954,
    OFF_INPUT_CONTROL_MOUSE_MODE = 0x58,
    INPUT_MOUSE_MODE_CURSOR_ON = 0x1,
    // Spell_C::GetSpellRange — `void __cdecl(CGUnit_C *caster, int spellID,
    // float *min, float *max, CGObject_C *target)`.
    FUN_SPELL_GET_RANGE = 0x00802C30,

    // ---- Macro conditionals (src/macro/Conditions.cpp) ---------------------
    //
    // MacroCondition::Parse (0x005F0040) looks the option's name up in
    // s_conditionNames, `const char *[MACRO_CONDITION_COUNT]` (index 0 is "",
    // matched by nothing), and keeps the index as the condition's type; a name
    // it does not find reports ERR_UNKNOWN_MACRO_OPTION_S. The table is read
    // at OPERAND_MACRO_CONDITION_NAMES (`mov edx, [esi*4 + names]`) and the
    // count is the imm8 of the loop's `cmp esi, 0x21` at
    // SITE_MACRO_CONDITION_COUNT_LOOP and of the not-found test at
    // SITE_MACRO_CONDITION_COUNT_UNKNOWN. MacroConditions::Evaluate
    // (0x005EF5C0) calls s_conditionFuncs[type] (`mov eax, [eax*4 + funcs]` at
    // OPERAND_MACRO_CONDITION_FUNCS), each `int __cdecl(const WOWGUID *unit,
    // const TSGrowableArray<MacroSubstring> *args)`: args {alloc, count,
    // MacroSubstring *data} at +0/+4/+8, a substring {start, end} (not
    // terminated). Nothing else reads either table or the count.
    VAR_MACRO_CONDITION_NAMES = 0x00AD14D8,
    VAR_MACRO_CONDITION_FUNCS = 0x00AD1560,
    MACRO_CONDITION_COUNT = 33,
    OPERAND_MACRO_CONDITION_NAMES = 0x005F00A5,
    SITE_MACRO_CONDITION_COUNT_LOOP = 0x005F00D6,
    SITE_MACRO_CONDITION_COUNT_UNKNOWN = 0x005F00E2,
    OPERAND_MACRO_CONDITION_FUNCS = 0x005EF639,
    // CGInputControl::IsVehicleSeatFlagSet — `int __thiscall(inputControl,
    // uint flag)` ret 4 (CGInputControl at VAR_INPUT_CONTROL), as
    // Script_CanExitVehicle (0x005FB9C0) asks it for VEHICLE_SEAT_FLAG_CAN_EXIT.
    FUN_INPUT_IS_VEHICLE_SEAT_FLAG_SET = 0x005FB560,
    VEHICLE_SEAT_FLAG_CAN_EXIT = 0x2000000,
    // CGPlayerData flags (OFF_PLAYER_DATA_FLAGS), as Script_IsResting
    // (0x0060DD40) reads it.
    PLAYER_FLAG_RESTING = 0x20,
    // CGActionBar::m_tempPageActiveFlags: the temporary pages that put the
    // action bar on bonus bar 5 (CGActionBar::UpdateBonusBar 0x005A83C0).
    // ACTIONBAR_TEMP_PAGE_PET: you control a possessed unit or a vehicle seat
    // that shows its abilities (CGPetInfo::UpdatePetTempBar 0x005D4AD0);
    // _SHAPESHIFT: your form has preset spells (UpdateShapeShiftBar
    // 0x005ABAC0); _OVERRIDE_SPELLS: an OverrideSpellData set is active
    // (UpdateOverrideSpellBar 0x005ABB40).
    VAR_ACTIONBAR_TEMP_PAGES = 0x00C1E5A0,
    ACTIONBAR_TEMP_PAGE_PET = 0x1,
    ACTIONBAR_TEMP_PAGE_SHAPESHIFT = 0x2,
    ACTIONBAR_TEMP_PAGE_OVERRIDE_SPELLS = 0x4,
    // The updates that set those flags, all `void __cdecl()`, and
    // CGPetInfo::SetPossessedSpell — `void __cdecl(int spellID)`, which stores
    // VAR_PET_POSSESS_SPELL and fires UPDATE_BONUS_ACTIONBAR when it changes.
    // UpdateOverrideSpellBar reads the player's override set ID, a signed
    // int16 in the player data (`[player + OFF_CGPLAYER_INFO]`) at
    // OFF_PLAYER_DATA_OVERRIDE_SPELLS_ID (PLAYER_FIELD_BYTES2's low half).
    FUN_PETINFO_UPDATE_PET_TEMP_BAR = 0x005D4AD0,
    FUN_ACTIONBAR_UPDATE_OVERRIDE_SPELL_BAR = 0x005ABB40,
    FUN_PETINFO_SET_POSSESSED_SPELL = 0x005D30E0,
    OFF_PLAYER_DATA_OVERRIDE_SPELLS_ID = 0x10E4,

    // CGPlayer_C::GetLanguageSkill — `int __thiscall(player, uint language,
    // uint *skill)`: the active player's skill in a Languages.dbc language
    // (0 when it is not known). CGChat::TranslateMessage shows a message as
    // sent for language 0 or skill LANGUAGE_SKILL_FULL and up, and garbles it
    // otherwise.
    FUN_PLAYER_GET_LANGUAGE_SKILL = 0x006E0640,
    LANGUAGE_SKILL_FULL = 300,

    // ---- Loss of control (src/lossofcontrol/Info.cpp) ----------------------
    //
    // Spell.dbc, in the record copy Spell::Lookup::CopyRecord fills: the
    // spell's mechanic, each effect's mechanic (int[3]) and the school mask.
    OFF_SPELL_MECHANIC = 0x0C,
    OFF_SPELL_EFFECT_MECHANIC = 0x14C,
    OFF_SPELL_SCHOOL_MASK = 0x284,
    SPELL_EFFECT_COUNT = 3,
    // The aura types that take control away.
    SPELL_AURA_MOD_POSSESS = 2,
    SPELL_AURA_MOD_CONFUSE = 5,
    SPELL_AURA_MOD_CHARM = 6,
    SPELL_AURA_MOD_FEAR = 7,
    SPELL_AURA_MOD_STUN = 12,
    SPELL_AURA_MOD_PACIFY = 25,
    SPELL_AURA_MOD_ROOT = 26,
    SPELL_AURA_MOD_SILENCE = 27,
    SPELL_AURA_MOD_PACIFY_SILENCE = 60,
    SPELL_AURA_MOD_DISARM = 67,
    SPELL_AURA_MOD_DISARM_OFFHAND = 254,
    SPELL_AURA_MOD_DISARM_RANGED = 278,
    // Packet_SMSG_SPELL_COOLDOWN — `int __cdecl(void *param, int msgId,
    // uint time, CDataStore *msg)`: WOWGUID (8 bytes, not packed), uint8
    // flags, then {uint32 spellID, uint32 cooldownMs} to the end. An
    // interrupt's school lockout arrives as one of these for the player with
    // every spell of the locked schools and one duration
    // (Player::ProhibitSpellSchool on the server).
    FUN_PACKET_SPELL_COOLDOWN = 0x00806DD0,

    // ---- Which spells an effect blocks (src/lossofcontrol/Info.cpp) --------
    //
    // CGUnit_C's cast check (Unit_C.cpp 15911..15970): a stun, fear or
    // confuse fails every spell without its AttributesEx5 allow bit or
    // AttributesEx7 NO_CLIENT_FAIL_WHILE_STUNNED_FLEEING_CONFUSED; a silence
    // or pacify the spells of that PreventionType; a charm every spell; each
    // unless the spell would end the effect: Spell_C_Cancels* `bool
    // __cdecl(const CGUnit_C *, const SpellRec *, int *reason)` (AL).
    OFF_SPELL_ATTRIBUTES_EX5 = 0x24,
    OFF_SPELL_ATTRIBUTES_EX7 = 0x2C,
    OFF_SPELL_PREVENTION_TYPE = 0x258,
    SPELL_ATTR5_ALLOW_WHILE_STUNNED = 0x8,
    SPELL_ATTR5_ALLOW_WHILE_FLEEING = 0x20000,
    SPELL_ATTR5_ALLOW_WHILE_CONFUSED = 0x40000,
    SPELL_ATTR7_NO_CLIENT_FAIL_WHILE_CONTROLLED = 0x100000,
    SPELL_PREVENTION_TYPE_SILENCE = 1,
    SPELL_PREVENTION_TYPE_PACIFY = 2,
    FUN_SPELL_CANCELS_STUN = 0x00804590,
    FUN_SPELL_CANCELS_SILENCE = 0x008045C0,
    FUN_SPELL_CANCELS_PACIFY = 0x00804610,
    FUN_SPELL_CANCELS_FEAR = 0x00804660,
    FUN_SPELL_CANCELS_CONFUSE = 0x00804690,
    FUN_SPELL_CANCELS_CHARM = 0x008046C0,

    // ---- The per-spell view (src/lossofcontrol/SpellCooldown.cpp) ---------
    //
    // CGActionBar::GetSpell — `int __cdecl(uint slot, int *petSpell)`: the
    // spell an action slot (0-based, under NUM_ACTION_SLOTS) casts: its
    // spell, its macro's spell, its item's spell or its pet action, 0 for
    // anything else. Spell_C_GetSpellCooldown — `bool __cdecl(int spellID,
    // int petSpell, uint *duration, uint *start, uint *enable)` (AL), ms on
    // the GetTime() clock.
    FUN_ACTIONBAR_GET_SPELL = 0x005A8C30,
    NUM_ACTION_SLOTS = 144,
    FUN_SPELL_GET_COOLDOWN = 0x00809000,

    // ---- C_ActionBar (src/action/) -----------------------------------------
    //
    // CGActionBar's per-slot state, 0-based slots under NUM_ACTION_SLOTS
    // (1..120 the bars, 121..132 the temporary page, 133..144 multicast):
    // the slot's action word (the tag in the top nibble, ACTION_TAG_*), and
    // the caches UpdateUsable (0x005AA470) and UpdateItem (0x005AA5C0) keep
    // for IsUsableAction (0x005A7E60) and GetActionCount (0x005A7D10).
    VAR_ACTIONBAR_SLOTS = 0x00C1E358,          // uint32[144]
    VAR_ACTIONBAR_SLOT_USABLE = 0x00C1DED8,    // int[144]
    VAR_ACTIONBAR_SLOT_NO_MANA = 0x00C1DC98,   // int[144]
    VAR_ACTIONBAR_SLOT_ITEM_COUNT = 0x00C1E118, // int[144]
    ACTION_TAG_MASK = 0xF0000000,
    ACTION_TAG_SPELL = 0x00000000,
    ACTION_TAG_PET_ACTION = 0x10000000,
    ACTION_TAG_EQUIPMENT_SET = 0x20000000,
    ACTION_TAG_MACRO = 0x40000000,
    ACTION_TAG_ITEM = 0x80000000,
    // The macro ID and set ID of a word: the word with its tag bit cleared.
    ACTION_MASK_MACRO_ID = 0xBFFFFFFF,
    // The 0-based action bar page ChangeActionBarPage (0x005A7F60) sets, and
    // the bonus bar offset UpdateBonusBar (0x005A83C0) sets: 0 none, 1..4 a
    // stance or form bar, 5 the temporary page.
    VAR_ACTIONBAR_CURRENT_PAGE = 0x00C1E598,
    VAR_ACTIONBAR_BONUS_BAR_OFFSET = 0x00C1E59C,
    NUM_ACTIONBAR_PAGES = 6,
    EVENT_ACTIONBAR_PAGE_CHANGED = 0xAF,
    // The two refreshes of the usable caches that signal
    // ACTIONBAR_UPDATE_USABLE, both `void __cdecl()` and the event's only
    // fire sites: UpdateUsable recomputes every slot's pair (UpdateUsableAction
    // 0x005A9E20), UpdateUsablePower only the no-mana flag of usable slots.
    // Each stores the changed pairs, then fires the event once if any changed.
    FUN_ACTIONBAR_UPDATE_USABLE = 0x005AA470,
    FUN_ACTIONBAR_UPDATE_USABLE_POWER = 0x005A8D30,
    EVENT_ACTIONBAR_UPDATE_USABLE = 0xB2,
    // CGActionBar functions, all `__cdecl(uint slot)` on a 0-based slot.
    // BOOLs set all of EAX (the Script_ callers test EAX). Every one but
    // HasAction bounds the slot itself.
    //   GetItem: the item ID of an item action, or of the item a macro's
    //     #showtooltip shows; 0 otherwise.
    //   HasAction: the word is set, a macro's macro still exists, and a pet
    //     action has a mode, order or spell.
    //   GetTexture: `const char *`, the icon path, null for an empty slot
    //     (a static buffer for an item).
    //   ActionHasRange: the slot's spell has a minimum or maximum range for
    //     its caster (the pet for a pet spell).
    //   IsAttackAction: the spell's first effect is ATTACK.
    //   IsRangedAttackAction: the spell uses the ranged slot and repeats.
    //   IsAutoRepeatAction: the spell is the one repeating now.
    //   IsCurrentAction: the item is in use, attack is on, the pet's mode or
    //     order is the one set, or the spell is cast or awaits a target.
    //   IsEquippedAction: the item is equipped.
    //   IsConsumableAction: the item is ammo, thrown or runs out of charges,
    //     or the spell takes reagents.
    //   IsStackableAucItem: the item stacks past 1.
    //   GetEquipmentSetID: the set ID of an equipment set word.
    FUN_ACTIONBAR_GET_ITEM = 0x005A8070,
    FUN_ACTIONBAR_HAS_ACTION = 0x005A8160,
    FUN_ACTIONBAR_GET_TEXTURE = 0x005A97F0,
    FUN_ACTIONBAR_HAS_RANGE = 0x005A95E0,
    FUN_ACTIONBAR_IS_ATTACK = 0x005A96D0,
    FUN_ACTIONBAR_IS_RANGED_ATTACK = 0x005A9760,
    FUN_ACTIONBAR_IS_AUTO_REPEAT = 0x005A9470,
    FUN_ACTIONBAR_IS_CURRENT = 0x005AA240,
    FUN_ACTIONBAR_IS_EQUIPPED = 0x005A88B0,
    FUN_ACTIONBAR_IS_CONSUMABLE = 0x005A9360,
    FUN_ACTIONBAR_IS_STACKABLE = 0x005A8470,
    // CGActionBar::GetAttackTexture / GetRangedTexture — `const char
    // *__cdecl()`, a path (the weapon's in a static buffer), null with no
    // player. Attack: the shapeshift form's attack icon, else
    // "Interface\Buttons\Spell-Reset" when disarmed or with nothing in the main
    // hand, else the main-hand weapon's icon. Ranged: the ranged-slot weapon's
    // icon, null when ranged-disarmed or for a thrown weapon.
    // CGSpellBook::GetSpellTexture (0x0053DC20) returns the first for a spell
    // whose first effect is SPELL_EFFECT_ATTACK, the second (when not null) for
    // one with SPELL_ATTR_USES_RANGED_SLOT and SPELL_ATTR_EX2_AUTOREPEAT, else
    // its SpellIcon path.
    FUN_ACTIONBAR_GET_ATTACK_TEXTURE = 0x005A84D0,
    FUN_ACTIONBAR_GET_RANGED_TEXTURE = 0x005A85E0,
    FUN_ACTIONBAR_GET_EQUIPMENT_SET_ID = 0x005A7950,
    // CGUIMacros::GetMacroByID — `MACRONODE *__cdecl(uint macroID)`, null for
    // a deleted macro; the name is char[64] at +0x20. CGEquipmentManager::
    // GetSetByID — `const EQUIPMENT_SET *__cdecl(int setID)`, null for none;
    // the name is char[128] at +0x114. Both as Script_GetActionText
    // (0x005A7D90) reads them.
    FUN_MACRO_BY_ID = 0x00566AA0,
    OFF_MACRO_NAME = 0x20,
    FUN_EQUIPMENT_SET_BY_ID = 0x005AE5C0,
    OFF_EQUIPMENT_SET_NAME = 0x114,
    // CGPetInfo::GetPetSpellAction — `uint32 *__cdecl(int spellID)`: the pet
    // bar's PetAction word for a pet spell, null when the bar has none. Its
    // top bit says autocast is allowed, the next that it is on
    // (Script_GetActionAutocast 0x005A9290).
    FUN_PET_SPELL_ACTION = 0x005D3410,
    PET_ACTION_AUTOCAST_ALLOWED = 0x80000000,
    PET_ACTION_AUTOCAST_ENABLED = 0x40000000,
    // CGPetInfo::m_possessSpell: the spell you possess a unit with, 0 for
    // none. Script_IsPossessBarVisible (0x005A8820) shows the possess bar for
    // one that does not have SPELL_AURA_CONTROL_VEHICLE, tested on a copied
    // Spell.dbc record by SpellRec::HasAura — `bool __cdecl(record, aura)` (AL).
    VAR_PET_POSSESS_SPELL = 0x00C234E0,
    FUN_SPELL_RECORD_HAS_AURA = 0x007FDE50,
    SPELL_AURA_CONTROL_VEHICLE = 236,
    // CGGameUI::CanPerformAction — `BOOL __cdecl(uint action)`: false, after
    // the blocked-action feedback, when tainted code asks for a protected
    // action it may not take now. UI_ACTION_ACTION_MANIPULATION is blocked in
    // combat (ChangeActionBarPage's check).
    FUN_GAMEUI_CAN_PERFORM_ACTION = 0x005191C0,
    UI_ACTION_ACTION_MANIPULATION = 14,
    // ItemStats_C spell slots (OFF_ITEMSTATS_SPELL_ID / _TRIGGER) and the
    // trigger of a spell the item gives while equipped.
    ITEMSTATS_SPELL_SLOTS = 5,
    ITEM_SPELLTRIGGER_ON_EQUIP = 1,
    // CGActionBar::GetCooldown — `void __cdecl(int slot, uint *start, uint
    // *duration, uint *enable)`: an item's cooldown for a slot with an item
    // (GetItem), else Spell_C_GetSpellCooldown for its spell; ms on the
    // GetTime() clock. It writes enable only when it finds an item or a spell.
    FUN_ACTIONBAR_GET_COOLDOWN = 0x005A8E40,
    // GetPetAction — `uint32 *__cdecl(uint index)`: the pet bar's PetAction
    // word at a 0-based index under NUM_PET_ACTION_SLOTS (CGPetInfo::m_actions,
    // 0x00C23508), null while you have no pet.
    FUN_PET_ACTION_AT = 0x005A79A0,
    NUM_PET_ACTION_SLOTS = 10,
    // A PetAction word's ID and kind, without the autocast bits.
    PET_ACTION_MASK_ACTION = 0x3FFFFFFF,
    // s_shapeshiftSpells: the stance and form bar, a TSGrowableArray of
    // {int spellID; uint8 usable, noMana; pad} that GetNumShapeshiftForms
    // (0x0053C0B0) counts and GetShapeshiftFormInfo (0x0053DE90) reads.
    VAR_SHAPESHIFT_SPELL_COUNT = 0x00BE8E28,
    VAR_SHAPESHIFT_SPELL_DATA = 0x00BE8E2C,
    SHAPESHIFT_SPELL_STRIDE = 8,

    // ---- Spell cooldowns (src/spell/Cooldown.cpp) --------------------------
    //
    // SpellHistory s_spellHistory[2], the player's then the pet's,
    // SPELL_HISTORY_STRIDE apart: a TSList of SPELLHISTORY nodes, head at +0x8,
    // each node's next at +0x4. SpellHistory::GetSpellCooldown (0x00807980,
    // FUN_SPELL_GET_COOLDOWN's body) walks it and keeps the leg that ends last
    // (ties go to the later leg), node by node:
    //   spell leg     spell and item match and (recovery time or on hold):
    //                 ends at recovery time + (on hold ? now + 1 : recovery
    //                 start); reports (on hold ? 1 : recovery time) from
    //                 (on hold ? now : recovery start); enable = !on hold.
    //   category leg  (node category is the spell's Category and not 0, or the
    //                 node's SpellCategory has COOLDOWN_IS_GLOBAL) and a
    //                 category time: ends at category time + (on hold ? now :
    //                 category start); reports it from that start; enable as
    //                 above.
    //   GCD leg       node start-recovery category is the spell's and a
    //                 start-recovery time: ends at that time + recovery start;
    //                 reports it from recovery start.
    //   rune leg      a spell with a RuneCostID: the rune cooldown of a spell
    //                 sharing a rune type (CGRuneInfo).
    // enable only goes from 1 to 0. It returns false (enable 1, nothing
    // reported) for a spell whose first effect is ATTACK or TRADE_SKILL.
    VAR_SPELL_HISTORY = 0x00D3F5AC,
    SPELL_HISTORY_STRIDE = 0x18,
    OFF_SPELL_HISTORY_HEAD = 0x08,
    OFF_SPELL_HISTORY_NEXT = 0x04,
    OFF_SPELL_HISTORY_SPELL = 0x08,
    OFF_SPELL_HISTORY_ITEM = 0x0C,
    OFF_SPELL_HISTORY_RECOVERY_START = 0x10,
    OFF_SPELL_HISTORY_RECOVERY_TIME = 0x14,
    OFF_SPELL_HISTORY_CATEGORY = 0x18,
    OFF_SPELL_HISTORY_CATEGORY_START = 0x1C,
    OFF_SPELL_HISTORY_CATEGORY_TIME = 0x20,
    OFF_SPELL_HISTORY_ON_HOLD = 0x24, // uint8
    OFF_SPELL_HISTORY_START_RECOVERY_CATEGORY = 0x28,
    OFF_SPELL_HISTORY_START_RECOVERY_TIME = 0x2C,
    // Spell.dbc record fields the walk reads (in the FUN_DBC_COPY_RECORD
    // buffer; file fields 1, 205 and 226, checked against Spell.dbc: Blink
    // 1953 is category 44 and start-recovery category 133, Death Coil 47541
    // has rune cost 422), and the effects it refuses.
    OFF_SPELL_CATEGORY = 0x004,
    OFF_SPELL_START_RECOVERY_CATEGORY = 0x234,
    OFF_SPELL_RUNE_COST_ID = 0x288,
    SPELL_EFFECT_ATTACK = 78,
    SPELL_EFFECT_TRADE_SKILL = 47,
    // SpellCategory.dbc store, and its flags column (+0x4) bit that makes a
    // category's cooldown count for every spell.
    VAR_SPELLCATEGORY_DBC_MAX_INDEX = 0x00AD4778,
    VAR_SPELLCATEGORY_DBC_MIN_INDEX = 0x00AD477C,
    VAR_SPELLCATEGORY_DBC_INDEX_TABLE = 0x00AD478C,
    OFF_SPELLCATEGORY_FLAGS = 0x4,
    SPELL_CATEGORY_FLAG_COOLDOWN_IS_GLOBAL = 0x2,
    // The start-recovery category of the global cooldown.
    SPELL_CATEGORY_GLOBAL_COOLDOWN = 133,
    // GetSpellSlot — `int __cdecl(int spellID, int petSpell)`: the spell's
    // 0-based slot in the player's (or pet's) spellbook, -1 when not in it.
    FUN_SPELLBOOK_GET_SPELL_SLOT = 0x0053B4E0,

    // ---- Camera field of view (src/camera/Fov.cpp) --------------------------
    //
    // CGCamera::CGCamera — `CGCamera *__thiscall(CGCamera *)`: the world
    // camera, made by CGWorldFrame's constructor only. Its CSimpleCamera
    // base takes HALF_PI as the field of view (radians, at
    // OFF_CAMERA_FIELD_OF_VIEW), which nothing else in the world changes
    // (the commentator view excepted).
    FUN_CGCAMERA_CONSTRUCTOR = 0x00606B30,
    OFF_CAMERA_FIELD_OF_VIEW = 0x40,

    // ---- Camera indirect visibility (src/camera/IndirectVisibility.cpp) ---
    //
    // CGCamera::CollideCameraWithWorld — `uint __thiscall(camera, const
    // C3Vector *target, float *distance, float *height, const C3Vector
    // *offset, float liquid, float *extent)` ret 0x18: the follow camera's
    // collision. It raises the eye `height` above `target` (shortened by a
    // ceiling: CAMERA_STATE_HEIGHT_COLLISION), sweeps from there back along
    // the camera's forward row to the wanted distance (the larger of
    // OFF_CAMERA_DISTANCE and its smoothing target) and shortens `distance`
    // to a hit (CAMERA_STATE_DISTANCE_COLLISION), then caps it at
    // OFF_CAMERA_DISTANCE. CGCamera::GetCameraPosition — `C3Vector
    // *__thiscall(camera, C3Vector *out, const C3Vector *target, float
    // distance, const C3Vector *offset)` ret 0x10: the eye `distance` back
    // from `target` plus `offset`. CGCamera::GetCollisionQueryFlags — `uint
    // __cdecl()`: the World::Intersect mask the camera sweeps with. The
    // camera's rows come from its vtable, `C3Vector *__thiscall(camera,
    // C3Vector *out)`: VTBL_CAMERA_LEFT (the second row) and VTBL_CAMERA_UP.
    FUN_CAMERA_COLLIDE_WITH_WORLD = 0x00605D60,
    FUN_CAMERA_GET_POSITION = 0x00601D60,
    FUN_CAMERA_GET_COLLISION_FLAGS = 0x005FEC50,
    VTBL_CAMERA_UP = 0x0C,
    OFF_CAMERA_DISTANCE = 0x118,
    OFF_CAMERA_TARGET_GUID = 0x88,
    CAMERA_STATE_DISTANCE_COLLISION = 0x10000,
    CAMERA_STATE_HEIGHT_COLLISION = 0x20000,
    OFF_OBJECT_FIELD_SCALE_X = 0x10, // in the object fields at OFF_OBJECT_DESCRIPTORS

    // ---- Loot rolls (src/loot/History.cpp) --------------------------------
    //
    // The group-loot packet handlers, each `int __cdecl(CDataStore *msg)`
    // (msg at [ebp+8], plain RET), dispatched from FUN_006D84F0:
    //   LootRollRolled    SMSG_LOOT_ROLL:        lootGuid u64, slot u32,
    //       roller u64, itemId u32, randomSuffix u32, randomPropertyId u32,
    //       rollNumber u8, rollType u8, autoPass u8
    //   LootRollWon       SMSG_LOOT_ROLL_WON:    lootGuid u64, slot u32,
    //       itemId u32, randomSuffix u32, randomPropertyId u32, winner u64,
    //       rollNumber u8, rollType u8
    //   LootRollAllPassed SMSG_LOOT_ALL_PASSED:  lootGuid u64, slot u32, ...
    // LootRollCalculateReasons — `void __cdecl(PendingLootRoll *roll, const
    // ItemStats_C *stats)`: the start of a roll once its item is cached. Its
    // only callers are LootRollStart (0x006FB2C0, item already cached) and
    // that handler's item-cache callback StartCallback (0x006FB1F0); both then
    // signal START_LOOT_ROLL.
    FUN_LOOT_ROLL_ROLLED = 0x006FAE40,
    FUN_LOOT_ROLL_WON = 0x006FBB10,
    FUN_LOOT_ROLL_ALL_PASSED = 0x006FB600,
    FUN_LOOT_ROLL_CALCULATE_REASONS = 0x006FA7A0,
    // PendingLootRoll: m_id (the rollID START_LOOT_ROLL carries), the loot
    // object, the slot, the item and its random property / suffix.
    OFF_LOOTROLL_ID = 0x08,
    OFF_LOOTROLL_LOOT_GUID = 0x10,
    OFF_LOOTROLL_SLOT = 0x18,
    OFF_LOOTROLL_ITEM_ID = 0x1C,
    OFF_LOOTROLL_RANDOM_PROPERTY_ID = 0x20,
    OFF_LOOTROLL_RANDOM_SUFFIX = 0x24,
    // CGRaidInfo::m_members: CGRaidMember *[40], the first VAR_RAID_NUM_MEMBERS
    // filled in roster order, the member's GUID at +0 (IsGuidInMyRaid
    // 0x005726F0).
    VAR_RAID_MEMBERS = 0x00BEB568,
    RAID_MEMBER_SLOTS = 40,
    // CGTooltip::GetItemHyperlinkString(itemId, quality, enchant,
    // randomPropertyId, seed) — `const char *__cdecl`, into a static buffer.
    // The loot-roll chat lines build their links with it, passing
    // (itemId, quality, 0, randomPropertyId, randomSuffix).
    FUN_ITEM_HYPERLINK_FROM_ID = 0x0061E360,

    // ---- Threat (src/unit/Threat.cpp) -------------------------------------
    //
    // CGUnit_C::m_highestThreatGuid (u64, 0 = none) and m_threats, the mob's
    // TSHashTable<UnitThreat, CHashKeyGUID> filled from SMSG_THREAT_UPDATE /
    // SMSG_HIGHEST_THREAT_UPDATE: its full list's link offset and the head
    // (terminator m_next; low bit set = end). Next entry = *(entry +
    // linkoffset + 4). As CalculateThreat (0x007374C0) and UpdateThreatStatus
    // (0x00737620) read them.
    OFF_UNIT_HIGHEST_THREAT_GUID = 0xFD8,
    OFF_UNIT_THREAT_LINK_OFFSET = 0xFE4,
    OFF_UNIT_THREAT_HEAD = 0xFEC,
    // UnitThreat: the unit's GUID (the hash key), its status (0 none, 1 low,
    // 2 high, 3 tanking insecurely, 4 tanking securely; UnitThreatSituation
    // answers it minus one) and its raw threat (i32).
    OFF_UNITTHREAT_GUID = 0x20,
    OFF_UNITTHREAT_STATUS = 0x28,
    OFF_UNITTHREAT_THREAT = 0x2C,

    // ---- Source locations (src/frame/SourceLocation.cpp) ------------------
    //
    // The XML frame builder — `CSimpleFrame *__cdecl(XMLNode *, CSimpleFrame
    // *parent, CStatus *)`: makes the node's frame type and loads the node
    // (CSimpleFrame::LoadXML, then OnLoad) inside. Script_CreateFrame
    // (0x0081BB20) builds its request node through it, after every check that
    // can raise; that call returns to RET_CREATE_FRAME_BUILD. The XML file
    // loader, the <Frames> child loader and one more call it too.
    FUN_XML_FRAME_BUILD = 0x00812FA0,
    RET_CREATE_FRAME_BUILD = 0x0081BDE2,
    // Frame:CreateFontString([name, layer, inherits]) — `int __cdecl(L)`;
    // pushes the new region object, as FUN_SCRIPT_CREATE_TEXTURE does.
    FUN_SCRIPT_CREATE_FONTSTRING = 0x004A2240,
    // CSimpleRegion::~CSimpleRegion — `__thiscall(region)`: the body the
    // texture (0x00483010) and font string (0x00485600) destructors end with.
    FUN_SIMPLEREGION_DESTRUCTOR = 0x004881D0,
    // CScriptRegion::m_parent: a texture's or font string's frame, at the
    // same offset as a frame's parent (OFF_FRAME_PARENT); the region
    // destructor detaches it from there.
    OFF_REGION_PARENT = 0x94,
    // CSimpleTexture::LoadXML / CSimpleFontString::LoadXML — `__thiscall(
    // layout, XMLNode *, CStatus *)`, ret 8, `this` the region's layout
    // (region + OFF_REGION_LAYOUT). Each loads its `inherits` template first,
    // through the same virtual, inside its own call. Xml::RegionLoad
    // (src/xml/RegionLoad.cpp) hooks both.
    FUN_SIMPLETEXTURE_LOAD_XML = 0x00485F40,
    FUN_SIMPLEFONTSTRING_LOAD_XML = 0x004873E0,

    // ---- XML node lines (src/xml/NodeLine.cpp) ----------------------------
    //
    // FrameXML_ProcessFile — `int __cdecl(const char *filename, const char
    // *wrapper, MD5_CTX *, CStatus *)`: one file of a TOC (FUN_TOC_EXECUTOR)
    // or an <Include> (itself); a .lua file runs, an XML file is parsed and
    // its top-level nodes built inside the call.
    FUN_FRAMEXML_PROCESS_FILE = 0x00813EE0,
    // XMLTree_Load — `XMLTree *__cdecl(const char *data, uint32 size)`: the
    // whole document in one XML_Parse on the shared expat parser.
    FUN_XMLTREE_LOAD = 0x00814D90,
    // expat's start handler (begin_element) — `void __cdecl(XMLTree *, const
    // char *name, const char **atts)`: builds the node and makes it the tree's
    // current node (XMLTree {m_root, m_current}). Start tags arrive in document
    // order.
    FUN_XMLTREE_BEGIN_ELEMENT = 0x00814B50,
    OFF_XMLTREE_CURRENT = 0x4,
    // XMLNode::Recycle — `__thiscall(node)`: returns the node, its siblings and
    // children (through itself) to the free list that begin_element reuses.
    // XMLNode::~XMLNode — `__thiscall(node)`: the same, freeing them.
    FUN_XMLNODE_RECYCLE = 0x00814CE0,
    FUN_XMLNODE_DESTRUCTOR = 0x00814960,

    // ---- Frame stack (src/tooltip/FrameStack.cpp) --------------------------
    //
    // CSimpleTop::m_frames, every frame: the first at OFF_SIMPLE_TOP_FRAMES_HEAD
    // (null or odd ends), the next at OFF_FRAME_FRAMES_NEXT. CSimpleTop is a
    // CLayoutFrame at +0, so FUN_LAYOUT_GET_RECT on the top gives the screen.
    OFF_SIMPLE_TOP_FRAMES_HEAD = 0xCD4,
    OFF_FRAME_FRAMES_NEXT = 0x288,
    // CSimpleFrame::m_regions, the frame's textures and font strings, as
    // Script GetRegions (0x004A1F10) walks it: the first at
    // OFF_FRAME_REGIONS_HEAD, the next at `*(region + [frame +
    // OFF_FRAME_REGIONS_LINK] + 4)`.
    OFF_FRAME_REGIONS_LINK = 0x20C,
    OFF_FRAME_REGIONS_HEAD = 0x214,
    // The strata (GetFrameStrata 0x0049E830) and level (GetFrameLevel
    // 0x0049E980). Strata 0 is the world frame's, which FrameStrataToString
    // (`const char *__cdecl(int)`) does not name.
    OFF_FRAME_STRATA = 0xD0,
    OFF_FRAME_LEVEL = 0xD4,
    FRAME_STRATA_WORLD = 0,
    FUN_FRAME_STRATA_TO_STRING = 0x00814E90,
    // A texture's or font string's IsVisible bit in OFF_REGION_SHOWN_FLAGS
    // (Script IsVisible 0x0048C5B0 / 0x0048D240).
    REGION_VISIBLE_BIT = 0x20,
    // CLayoutFrame's anchor points, as Script GetPoint (0x0049D950) reads them:
    // a pointer per FRAMEPOINT slot from layout + OFF_LAYOUT_POINTS, null when
    // unset. A point is {float x, y offsets in DDC; CLayoutFrame *relative;
    // uint32 flags}: the low byte the relative point, LAYOUT_POINT_NO_RELATIVE
    // when GetPoint gives no relative frame, LAYOUT_POINT_UNUSED for a slot
    // GetPoint skips. A relative of the top itself is the screen; any other is
    // a region's layout (region + OFF_REGION_LAYOUT). FramePointToString is
    // `const char *__cdecl(int)`.
    OFF_LAYOUT_POINTS = 0xC,
    LAYOUT_POINT_COUNT = 9,
    OFF_LAYOUT_POINT_RELATIVE = 0x8,
    OFF_LAYOUT_POINT_FLAGS = 0xC,
    LAYOUT_POINT_NO_RELATIVE = 0x100,
    LAYOUT_POINT_UNUSED = 0x800,
    FUN_FRAME_POINT_TO_STRING = 0x00814F20,
    // CGTooltip::ClearTooltip — `__thiscall(tooltip)`. AddLine — `__thiscall(
    // tooltip, const char *left, const char *right, const CImVector *leftColor,
    // const CImVector *rightColor, int wrap)`, ret 0x14: one line, either side
    // optional; the tooltip makes more lines as it needs them.
    FUN_TOOLTIP_CLEAR = 0x0061C620,
    FUN_TOOLTIP_ADD_LINE = 0x0061FEC0,
    // OnTooltipSetFrameStack's script slot (FUN_GAMETOOLTIP_SCRIPT_RESOLVER).
    OFF_TOOLTIP_ON_SET_FRAME_STACK = 0x51C,

    // ---- Held keys (src/input/KeyState.cpp) --------------------------------
    //
    // ParseKeyNameToKeyCode — the name in ESI, the KEY code (or -1) in EAX.
    // One character above a space is that character; then LSHIFT..RALT (0..5),
    // SPACE, the NUMPAD names, NUMPAD<c>, ESCAPE..NUMLOCK, PRINTSCREEN, and
    // F<n> as KEY_F1 - 1 + n. Case-insensitive, except the `F`.
    FUN_PARSE_KEY_NAME = 0x007DBC70,
    // StringToMouseButton — the name in ESI, the button's bit in EAX (0 for
    // none): LeftButton 1, MiddleButton 2, RightButton 4, Button4..Button31
    // 8..0x40000000. Case-insensitive.
    FUN_STRING_TO_MOUSE_BUTTON = 0x007DC010,
    // GetMouseButtonName — the button's bit in EAX, its name in EAX:
    // "LeftButton", "MiddleButton", "RightButton", "Button4".."Button31", or
    // "UNKNOWN". The name OnClick, OnMouseDown and OnMouseUp receive.
    FUN_MOUSE_BUTTON_TO_STRING = 0x0096F530,
    // CGGameUI::IsKeyDown — `int __cdecl(KEY)`: while a key binding runs
    // (CGUIBindings::m_keyStateOverride), a modifier (0..5) reads the
    // binding's held-modifier mask, so the binding's own modifiers read up;
    // otherwise EventIsKeyDown. EventIsKeyDown — `int __cdecl(KEY)`: whether
    // the key is held. EventIsButtonDown — `bool __cdecl(MOUSEBUTTON)`, in AL.
    FUN_GAMEUI_IS_KEY_DOWN = 0x00512D20,
    FUN_EVENT_IS_KEY_DOWN = 0x0047D230,
    FUN_EVENT_IS_BUTTON_DOWN = 0x0047D1D0,
};

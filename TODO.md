# WrathClassicAPI — TODO

The full backlog, from a gap survey done on 2026-12-11. It compares this repo
with two references:

- **ClassicAPI** (`C:\Git\ClassicAPI`, the 1.12.1 sibling): everything it
  ports that this repo does not have yet.
- **3.80** (the Wrath Titan client, the modern-API reference): APIs for game
  systems that exist in 3.3.5 but not in 1.12. ClassicAPI can never port these;
  this repo can.
- **Tsoukie's ClassicAPI** (`C:\Git\TsoukieClassicAPI`, a pure-Lua 3.3.5 compat
  addon): its functions were diffed too. The items it adds that 3.80 also has are
  folded into the sections below. Its inventions (`C_UIDropDownMenu`,
  `C_EasyMenu`, the `C_Unit*` shape variants, the old pool names,
  `SpellIsSelfBuff` and friends) are not, because 3.80 does not have them.

Rules that apply to every item:

- 3.80 fidelity. When 3.80 has the API, match its name, shape, usage errors and
  events. ClassicAPI-only inventions rank lower.
- Before you derive a port from the 3.80 decompile, check ClassicAPI's
  `git log` for an "as 3.80.2 has it" port, and port that instead.
- Keep the APIs this repo already ships that 3.80 does not have.
- Do not port what stock 3.3.5 already has in the same shape.
- Prefer features that 3.3.5 addons cannot provide themselves.

**Tags.** `[C]` means ClassicAPI has a port (its source path follows).
`[W]` means a 3.80 API for a Wrath system that 1.12 lacks. `[L]` means pure Lua
in the embedded addon. `[N]` means native code. ★ marks high value. Sizes:
**S** is under a day or a thin wrapper, **M** is a few days or a new engine hook,
**L** is a new subsystem.

---

## 0. Fix first (found during the survey)

- [x] `SOUNDKIT` is never defined, so `src/embed/!!!WrathClassicAPI/Util/LinkUtil.lua:164`
      raises an error (only `GetURLIndexAndLoadURLWithSound` reaches it). This is
      fixed by the `SOUNDKIT` item in §4.1.
- [x] The README says the embedded addon has `ItemUtil`, but `Util/ItemUtil.lua`
      holds only the `Item`/`ItemMixin` object API. Either port the real
      `ItemUtil` table (§4.1) or fix the README. Fixed by the `ItemUtil` port
      in §4.1; the `Item` object API is now `Util/Item.lua`.
- [x] `C_GossipInfo.ForceGossip`: `gossip/Info.cpp` already has
      `NpcForcesGossip()`, but nothing registers it. Also add
      `Enum.GossipOptionStatus`.
- [ ] `CombatLogGetCurrentEventInfo` is this repo's function, so it should match
      3.80 exactly. 3.80 adds `isOffHand` after `missType` in `_MISSED` (a value
      in the middle, so ported code reads `amountMissed` from the wrong
      position), `isOffHand` at the end of `_DAMAGE`, `overEnergize` in
      `_ENERGIZE`, and `recapID` and `unconsciousOnDeath` on
      `UNIT_DIED`/`UNIT_DESTROYED`. The off-hand bit is in the
      SMSG_ATTACKERSTATEUPDATE hit flags. `[C]` `combatlog/*`. S–M.
- [ ] **Running beside Tsoukie's `!!!ClassicAPI`.** Its `Util/WidgetAPI.lua`
      assigns methods onto the widget metatables unconditionally, and its C_
      files do the same (`function C_Item.GetItemInfo …`). It loads after our
      embedded addon, so it replaces our native methods with its Lua versions.
      Some of those are stubs: `AddMaskTexture`, `GetMaskTexture` and `SetMask`
      become no-ops, `SetClipsChildren` becomes a ScrollFrame workaround, and
      `SetDesaturation`, the Cooldown and FontString methods, `C_Item.*` and
      `C_Spell.*` are replaced too. Its `C_Timer` is guarded and is fine. Decide:
      ask upstream to guard each method with an "already exists" check, detect it
      and warn, or document "do not run both".
- [x] `AddOns/TableInspector` (ClassicAPI's old inspector) is gone, replaced by
      the retail TableInspector (§6.4).

---

## 1. Decisions needed before some items can start

| # | Decision | Blocks |
|---|---|---|
| D1 | **uiMapID scheme.** 3.80 uses UiMap.db2 IDs, which Questie, HereBeDragons and TomTom hard-code. ClassicAPI uses AreaTable IDs. Matching 3.80 needs a static WorldMapArea + floor → uiMapID table built from 3.80 data. Do not copy ClassicAPI's X/Y swap. | all of §9; `C_GossipInfo.GetPoi*`; `C_DeathInfo.Get*Position`; `UiMapPoint`; quest-map calls |
| D2 | **mountID / petID scheme.** 3.80 uses Mount.db2 IDs; ClassicAPI uses the spellID as the mountID. Companion pets (speciesID/petID) need the same choice. | §10 |
| D3 | **specID.** In 3.80 a Wrath "specialization" is a talent tab. It is not known yet whether `specId` is a TalentTab.dbc ID or a ChrSpecialization ID. Role, description and primary stat need a static table. | §8.2 |
| D4 | **Difficulty IDs.** 3.3.5 uses difficulty indexes; 3.80 uses DifficultyIDs (1/2 for dungeons; 3, 4, 5, 6 for 10N, 25N, 10H, 25H). One shared map is needed. | §8.1, Calendar, LFG, raid locks |
| D5 | **Same name, different shape.** 3.80 changed these, and changing them breaks stock 3.3.5 FrameXML and 3.3.5 addons. Suggested default: keep the native shape, add only safe appends, and patch FrameXML callers only if a 3.80 shape is wanted. The list is below. | each item |
| D6 | **Widget IDs.** 3.80 uses UiWidget.db2 IDs; an emulation would naturally use WorldStateUI.dbc IDs. | §8.12 |
| D7 | **Settings.** Port the full 3.80 Settings window (L; needs atlas, XML attributes, ScrollBox, Menu), or put `Settings.*` registration on top of 3.3.5's native `InterfaceOptionsFrame` (S–M; works without the rest). | §6.3 |
| D8 | **GamePad.** About 2.7k lines of ClassicAPI's port use SDL and port almost as-is, but need the SDL and GamepadMotionHelpers submodules. About 3.8k lines (around 125 offsets) must be derived again for 3.3.5. | §12 |
| D9 | **Estimates as API.** 3.3.5 servers send no heal-prediction or absorb amounts. `UnitGetIncomingHeals`/`UnitGetTotalAbsorbs` could only estimate. Is an estimate acceptable under the 3.80 name? A third option, which Tsoukie uses: feed `UnitGetIncomingHeals` and `UNIT_HEAL_PREDICTION` from LibHealComm-3.0. Its data is real (shared over addon messages by healers who run it), but only covers those healers. | §8.13 |

**D5 conflicts (3.3.5 shape → 3.80 shape):**

- `GetActionInfo`: 3.3.5 returns 2 = spellbook slot and 4 = spellID; 3.80 returns 2 = spellID.
- `UNIT_SPELLCAST_*`: `unit, spellName, rank, lineID, spellID` → `unit, castGUID, spellID`.
  (`UNIT_SPELLCAST_RETICLE_TARGET`/`RETICLE_CLEAR` are safe to add.)
- `EQUIPMENT_SWAP_PENDING`/`FINISHED`: set name → setID.
- `GetSpellInfo`, `GetSpellLink`, `UnitCastingInfo`/`UnitChannelInfo`,
  `UnitAura`/`UnitBuff`/`UnitDebuff`, `UnitClassBase`, `GetPetActionInfo`:
  the 3.80 return order differs.
- `GetWeaponEnchantInfo`: 6 values → 12.
- `GameTooltip:GetSpell`: `name, rank, id` → `name, id`.
- `GetInstanceInfo` `difficultyID` numbering (appending values 8–10 is safe).
- `UnitGroupRolesAssigned`: 3 booleans → `"TANK"`/`"HEALER"`/`"DAMAGER"`/`"NONE"`.
- `GetQuestLogTitle`: 3.80 drops `suggestedGroup` and replaces `isDaily` with `frequency`.
- `UNIT_ENTERED_VEHICLE`/`UNIT_ENTERING_VEHICLE` payloads.
- `QUEST_WATCH_UPDATE`: questIndex → questID.
- `GetCurrencyListInfo`/`GetBackpackCurrencyInfo` (`extraCurrencyType` removed),
  `GetGlyphSocketInfo` (`glyphTooltipIndex` inserted at position 3).
- LFG globals: a new first argument, `LE_LFG_CATEGORY`.
- `BARBER_SHOP_SUCCESS` → `BARBER_SHOP_RESULT(success)`.
- `CURRENCY_DISPLAY_UPDATE`, `PLAYER_GUILD_UPDATE`, `INSPECT_ACHIEVEMENT_READY`
  fire with no payload in 3.3.5 (adding a payload is safe, but needs native code).

Tsoukie works around these conflicts with prefixed variants (`C_UnitCastingInfo`,
`C_UnitChannelInfo`, `C_UnitRace`, `C_UnitGroupRolesAssigned`, `C_UnitInRange`).
Those names are not in 3.80, so they are not an option here. They do show which
conflicts addons hit most.

**Safe appends (do them with the owning item):** `GetTotemInfo` gains `modRate, spellID`,
`UnitClass` gains classID, `UnitInRange` gains `checkedRange`,
`GetAchievementInfo`, `GetSavedInstanceInfo` (`numEncounters`, `instanceID`),
`GetGuildRosterInfo` (`guid`),
`GetMirrorTimerInfo` gains spellID, `CONFIRM_SUMMON` and `PARTY_INVITE_REQUEST`
gain payload fields, `GROUP_*` gain `partyGUID` (always nil).

---

## 2. Quick wins: thin wrappers and small natives (mostly S)

### 2.1 Namespaced wrappers of 3.3.5 globals

- [ ] ★ **`C_AddOns`**, the rest of 3.80's 29 functions: `GetNumAddOns`,
      `GetAddOnInfo` (6 values), `GetAddOnName/Title/Notes/Security`,
      `GetAddOnMetadata`, `GetAddOnEnableState(name [, character])` (argument
      order reversed from the global), `Enable/DisableAddOn`,
      `Enable/DisableAllAddOns`, `SaveAddOns`, `ResetAddOns`,
      `ResetDisabledAddOns`, `IsAddOnDefaultEnabled`, `IsAddOnLoadOnDemand`,
      `IsAddOnLoadable`, `LoadAddOn` (returns `loaded, reason`),
      `DoesAddOnHaveLoadError`, `DoesAddOnExist`, `GetAddOnDependencies`,
      `GetAddOnInterfaceVersion`, `IsAddonVersionCheckEnabled`,
      `SetAddonVersionCheck`, `GetScriptsDisallowedForBeta`,
      `Enum.AddOnEnableState`, `Enum.AddOnSecurityStatus`. Also the extra
      `GetAddOnMetadata` keys (`IconTexture`, `IconAtlas`,
      `AddonCompartmentFunc`, `Category`, `Group`). `[C]` `addons/*`. S–M.
- [ ] ★ **`C_ChatInfo`**: `RegisterAddonMessagePrefix`,
      `IsAddonMessagePrefixRegistered`, `GetRegisteredAddonMessagePrefixes`,
      `SendAddonMessage`, `SendAddonMessageLogged`, `SendChatMessage`,
      `PerformEmote`, `GetChannelShortcut`, `GetNumActiveChannels`,
      `GetChatTypeName` and the rest of 3.80's list. S.
- [x] **`C_ActionBar`**: the per-slot reads, cooldowns, pages and bonus bar
      calls. `src/action/BarReads.cpp`, `src/action/Page.cpp`,
      `src/spell/Cooldown.cpp`. `[C]` `action/*`. S.
- [x] **`C_Item`**: 3.80's table except transmog, specs, artifact power,
      creation context and child info. `src/item/*`,
      `FrameXML/Deprecated_Item.lua`. `[C]` `item/*`.
- [ ] ★ **`C_Spell`**: `IsSpellUsable`, `IsCurrentSpell`,
      `SpellHasRange`, `IsSpellInRange`, `IsSpellPassive`, `GetSchoolString`,
      `GetSpellCastCount`, `IsAutoAttackSpell`, `IsRangedAutoAttackSpell`,
      `GetSpellCharges` (nil; 3.3.5 has no charges),
      `GetSpellIDForSpellIdentifier`, `GetSpellLevelLearned`,
      `IsSpellDataCached`/`RequestLoadSpellData` +
      `SPELL_DATA_LOAD_RESULT` (spell data is local, so this is trivial), the
      `CancelSpellByName` global. `[C]` `spell/*`. S each.
- [ ] **`C_SpellBook`**: `IsSpellKnown`, `IsSpellInSpellBook`, `HasPetSpells`,
      `GetSpellBookItemInfo/Name/Texture`, `PickupSpellBookItem`,
      `FindBaseSpellByID`/`FindSpellOverrideByID` (return the input; 3.3.5 has
      no overrides), flyouts return nil, `Enum.SpellBookSpellBank`,
      `Enum.SpellBookItemType`. S.
- [ ] **`C_PartyInfo` / `C_PvP` / `C_SummonInfo` / `C_TradeInfo` / `C_StableInfo` /
      `C_PetInfo` / `C_Minimap` / `C_Seasons`**: wrappers of 3.3.5 globals.
      Examples: `InviteUnit`, `UninviteUnit`, `PromoteToLeader`, loot method as
      an enum, `IsGUIDInGroup`, `GetActiveCategories`, `SetPVP`/`TogglePVP`,
      `GetZonePVPInfo`, `IsSubZonePVPPOI`, `GetPetTalentTree`,
      `GetNumStablePets`. `C_Seasons` is a false/nil stub. Mostly `[L]`. S.
- [ ] **`C_CreatureInfo`**: `GetClassInfo` (★, plus the `GetClassInfo` global),
      `GetRaceInfo`, `GetFactionInfo`, `GetCreatureFamilyInfo`,
      `GetCreatureFamilyIDs`, `GetCreatureTypeInfo`, `GetCreatureTypeIDs`,
      `GetCreatureID`. The DBCs are loaded. `[C]` `creature/Info.cpp`. S–M.
- [ ] **Other small namespaces**: `C_ClassColor.GetClassColor` `[L]`;
      `C_CurrencyInfo.GetCoinText`/`GetCoinTextureString`;
      `C_Reputation.SetWatchedFactionByIndex`; `C_KeyBindings.GetBindingIndex`/
      `GetBindingByKey`/`GetCustomBindingType` + `Enum.BindingSet`;
      `C_MerchantFrame.GetBuybackItemID`; `C_Glue.IsFirstLoadThisSession`;
      `C_Cursor.GetCursorItem`; `C_FriendList` rest (`AddFriend`, `RemoveFriend`,
      `RemoveFriendByIndex`, `AddIgnore`, `DelIgnore`, `DelIgnoreByIndex`,
      `GetIgnoreName`, `GetNumIgnores`, `IsOnIgnoredList`, `SendWho`,
      `SetWhoToUi`, `GetNumWhoResults`, `GetWhoInfo`, `AddOrRemoveFriend`, …);
      `C_UI.Reload`; `C_CVar.ResetTestCVars`; `C_PvP.IsWarModeDesired` (false)
      and `IsRatedBattleground` (false); `C_Macro` (`RunMacroText`, `GetMacroName`,
      `GetNumIcons`, `GetSelectedMacroIcon`); `C_InstanceEncounter`
      (`IsEncounterInProgress` and 3 more). S.

### 2.2 Group and unit

- [ ] ★ `GetNumGroupMembers`, `GetNumSubgroupMembers`, `UnitIsGroupLeader`
      (105 calls in the 3.80 UI), `UnitIsGroupAssistant`, `UnitInAnyGroup`,
      `UnitLeadsAnyGroup`, `UnitInSubgroup`. S.
- [ ] `UnitIsInteractable`, `UnitIsGameObject`, `UnitIsMinion`,
      `UnitIsOtherPlayersPet`, `UnitSpellHaste` (+ `UNIT_SPELL_HASTE`),
      `CanBeRaidTarget`, `RemoveRaidTargets`, `UnitPartialPower`,
      `UnitHasPowerType`, `UnitPowerDisplayMod`, `UnitGroupRolesAssignedEnum`,
      `UnitGetAvailableRoles`. `[C]` `unit/*`. S each.
- [ ] From Tsoukie, all in the 3.80 binary: `UnitFullName`,
      `UnitIsTapDenied`, `UnitPhaseReason`/`UnitInPhase` (3.3.5 has phasing),
      `UnitInOtherParty`, `UnitShouldDisplayName`. S each.
- [ ] Vehicle-frame helpers: `UnitHasVehiclePlayerFrameUI`, `UnitVehicleSkinType`
      and three more. `[W]` S.
- [x] Threat lead: `UnitThreatPercentageOfLead`, `UnitThreatLeadSituation`
      (3.3.5 holds the full threat list). `[W]` S–M. `src/unit/Threat.cpp`.
- [ ] `C_PlayerInfo.GUIDIsPlayer`, `GetDisplayID`, `GetNativeDisplayID`,
      `IsDisplayRaceNative`; the PlayerLocation accessors (`GetName`, `GetClass`,
      `GetRace`, `GetSex`, `IsConnected`; they need `PlayerLocation.lua`, §4.1).
      S.
- [ ] Totems: `GetTotemDuration`, `GetNumTotemSlots`, `GetTotemCannotDismiss`,
      and the `GetTotemInfo` append (spellID from the totem's created-by-spell
      field). `[W]` S.

### 2.3 Events

- [x] ★ `QUEST_ACCEPTED` gains questID as its 2nd value. `src/quest/LogEvents.cpp`.
- [x] ★ `PLAYER_INTERACTION_MANAGER_FRAME_SHOW`/`HIDE(interactionType)` +
      `Enum.PlayerInteractionType` + `IsInteractingWithNpcOfType`.
      `src/interaction/Manager.cpp`.
- [ ] The rest of `C_PlayerInteractionManager`: `ClearInteraction`,
      `ConfirmationInteraction`, `IsValidNPCInteraction`, `ReopenInteraction`,
      `IsReplacingUnit`, and the spirit healer (18) and binder (20)
      interactions (`CONFIRM_XP_LOSS`, `CONFIRM_BINDER`). Plan in ClassicAPI
      `docs/notes/player-interaction-3802.md`. S–M.
- [x] ★ `INSPECT_READY(inspecteeGUID)`. `src/inspect/Ready.cpp`.
- [x] ★ `GLOBAL_MOUSE_DOWN`/`GLOBAL_MOUSE_UP`. `src/input/GlobalMouse.cpp`.
- [x] `PLAYER_IN_COMBAT_CHANGED`, `PLAYER_LEVEL_CHANGED`, `UI_SCALE_CHANGED`,
      `PVP_TIMER_UPDATE`, `LEARNED_SPELL_IN_SKILL_LINE`,
      `PLAYER_MOUNT_DISPLAY_CHANGED`, `UNIT_TARGETABLE_CHANGED`.
      `src/unit/InCombatChanged.cpp`, `LevelChanged.cpp`, `Targetable.cpp`,
      `src/ui/Scale.cpp`, `src/pvp/Timer.cpp`, `src/spell/Learn.cpp`,
      `src/player/MountDisplay.cpp`.
- [x] `ADDONS_UNLOADING(closingClient)`, `UNIT_CONNECTION(unit, isConnected)`,
      `COMBO_TARGET_CHANGED`. `src/addons/Unloading.cpp`,
      `src/group/Connection.cpp`, `src/target/ComboTarget.cpp`.
- [ ] `PLAYER_STARTED/STOPPED_MOVING`, `…_TURNING`, `…_LOOKING`,
      `NEW_RECIPE_LEARNED`, `PLAYER_SPECIALIZATION_CHANGED` (§8.2).
      `[C]` paths in ClassicAPI `docs/api/Events.md`. S each.
- [x] `ENCHANT_SPELL_SELECTED`, `UPDATE_SPELL_TARGET_ITEM_CONTEXT`, as the
      Forever client fires them (3.80 never does). `src/spell/ItemContext.cpp`.
      With them, as Forever has them: `C_Spell.TargetSpellIsEnchanting`,
      `C_Spell.GetTargetSpellID`, `C_Item.DoesItemMatchTargetEnchantingSpell`.
      Not ported: `WEAPON_ENCHANT_CHANGED`. Neither 3.80 nor Forever fires it.
- [ ] ★ `UNIT_IN_RANGE_UPDATE`, `UNIT_DISTANCE_CHECK_UPDATE` (raid frames).
      `[C]` `unit/InRangeEvent.cpp`, `DistanceCheck.cpp`. M.

### 2.4 Global functions and Lua

- [x] `IsKeyDown(keyOrMouseName [, excludeCurrentBindingState])`. `input/KeyState.cpp`.
- [ ] `GetMaxPlayerLevel` `[L]`, `StopSound`, `PlaySoundFile` channel
      argument + `willPlay, soundHandle` returns, `GetPhysicalScreenSize`,
      `GetMonitorCount`/`GetMonitorName`/`GetMonitorAspectRatio`,
      `IsDualWielding`, `GetMerchantItemID`, `ClosestGameObjectPosition`,
      `GetFonts`/`GetFontInfo`, `Ambiguate`, `GetNormalizedRealmName`,
      `GetTimePreciseSec`, `IsVeteranTrialAccount`. S each.
- [ ] Enums: `Enum.ItemQuality`, `InventoryType`, `ItemClass`, `BagIndex`,
      `PowerType`, `AddOnSecurityStatus`, `SpellBookSpellBank`,
      `SpellBookItemType`, `BindingSet`; `LE_UNIT_STAT_*`. S.

### 2.5 Small region methods (modern code calls these and errors today)

- [ ] ★ `Frame:SetResizeBounds`/`GetResizeBounds`,
      `Texture:SetSnapToPixelGrid`/`SetTexelSnappingBias` (no-ops) +
      `IsSnappingToPixelGrid`/`GetTexelSnappingBias`,
      `Button:ClearNormal/Pushed/Disabled/HighlightTexture`. `[C]`
      `frame/Modern.cpp`, `texture/Snapping.cpp`. S.
- [ ] ★ Points: `GetScaledRect`, `IsRectValid`, `GetPointByName`,
      `AdjustPointsOffset`, `ClearPointsOffset`, `SetPointsOffset`, `ClearPoint`,
      `GetUnscaledWidth/Height/Size`. `[C]` `frame/Points.cpp`. S–M.
- [x] `GetDebugName` on frames, textures and font strings. `frame/DebugName.cpp`.
- [ ] `GetDebugName` on animations, `GetParentKey`/`SetParentKey`/
      `ClearParentKey` (regions and animations), `DesaturateHierarchy`,
      `GetFontHeight([calculated])`/`SetFontHeight` (font strings and Font
      objects), font string `GetAlphaGradient`/`ClearAlphaGradient`,
      `SetAttributeNoHandler`/`ClearAttribute(s)`/`ExecuteAttribute`,
      `SetHighlightLocked`/`IsHighlightLocked` on every frame,
      `GetWidth/GetHeight/GetSize(ignoreRect)`. `[C]` `frame/*`. S each.
- [x] `IsForbidden` on frames, textures and font strings (always `false`),
      `CanAccessObject`. `frame/Forbidden.cpp`, `DebugTools/DebugObjectUtil.lua`.
- [x] `C_Widget.IsWidget`, `IsFrameWidget`, `IsRenderableWidget`. `ui/Widget.cpp`.
- [ ] `IsForbidden` on animations, animation groups and Font objects;
      `SetForbidden`. `SimpleHTML:GetContentHeight`, `GameTooltip:GetLeftLine`/
      `GetRightLine`, `GameTooltip:SetSpellBookItem` (3.80's name for
      `SetSpell`), `Model:SetTransform`/`ClearTransform`. S each.
- [ ] EditBox: `ClearHighlightText`, `HasText`, `Set/GetHighlightColor`,
      `Enable`/`Disable`/`IsEnabled`/`SetEnabled`, `OnArrowPressed`; 3.80 extras
      `GetDisplayText`, `GetNumLines`, `Set/GetVisibleTextByteLimit`,
      `SetSecureText`, `ResetInputMode`, `SetAlphabeticOnly`,
      `SetNumericFullRange`. `[C]` `editbox/Methods.cpp`. S–M.
- [x] Tooltips: `GameTooltip:AddSpellByID`. `tooltip/AddSpell.cpp`.
- [x] `GameTooltip:SetFrameStack(showHidden, showRegions,
      highlightIndexChanged)`: regions, the highlight, anchors, source and the
      `OnTooltipSetFrameStack` argument. `tooltip/FrameStack.cpp`.

---

## 3. Addon loading

- [ ] ★ Flavor TOC selection: `<Name>_Wrath.toc`, `-Wrath.toc`, `_WOTLKC.toc`,
      `-WOTLKC.toc`, `_Classic.toc`, `-Classic.toc` win over `<Name>.toc`, and
      the same for `Bindings*.xml`. Multi-flavor addons that ship only these
      files do not appear today. Hooks exist (`addons/TocRewrite.cpp`,
      `Rescan.cpp`). M.
- [ ] TOC directives still missing: `[ExcludeLoadGameType]`,
      `[AllowLoadEnvironment]`, `[LoadIntoEnvironment]`, directives on `##`
      lines (`## SavedVariables: DB_[Game]`), on XML `<Include file>` /
      `<Script file>`, and the whole-addon `## AllowLoadGameType:` /
      `## AllowLoad:` keys (with `WRONG_GAME_TYPE`). S–M.
- [ ] TOC keys `## AlwaysUpToDate`, `## OnlyBetaAndPTR`, `## LoadManagers`, and
      boolean values (`Y`, `true`, `on`, `enabled`). `[C]` `addons/LoadManagers.cpp`. S–M.
- [ ] Stub addons `Blizzard_SharedXML`, `Blizzard_StaticPopup`,
      `Blizzard_MicroMenu`, so `## Dependencies:` on them resolves. The embed
      registry must carry more than one addon. S.
- [ ] Verify only: whether 3.3.5 already resolves `<Script file>` relative to the
      XML file's folder.
- [ ] (ClassicAPI-only, low) SavedVariables `.tmp`/`.bak` safe write.

---

## 4. Embedded Lua (`!!!WrathClassicAPI`)

### 4.1 Pure Lua, no native work

- [x] `SOUNDKIT` (3.80's `Blizzard_SharedXML/Wrath/SoundKitConstants.lua`). `Util/SoundKitConstants.lua`.
- [ ] ★ `BackdropTemplate`, `BackdropTemplateMixin`, `BACKDROP_*`. ClassicAPI's
      approach transfers (mixin state, the engine draws).
- [ ] ★ `GameTooltip_*` helpers: `SetTitle`, `AddNormalLine`, `AddColoredLine`,
      `AddBlankLineToTooltip`, `AddInstructionLine`, `AddErrorLine`,
      `AddHighlightLine`, `AddDisabledLine`, `AddColoredDoubleLine`,
      `ShowDisabledTooltip`, `SuppressAutomaticCompareItem`.
- [ ] ★ `TimeUtil` (`SecondsFormatter`, `ConvertSecondsToUnits`, `SECONDS_PER_*`),
      `AuraUtil` (`ForEachAura`, `FindAura`, `FindAuraByName`,
      `UnpackAuraData`, filters), the `ItemUtil` table (`IterateBagSlots`,
      `IteratePlayerInventory`, `GetItemDetails`, `Transform*ToItems`,
      `FilterOwnedItems`, …) + `ItemButtonUtil`. The `ItemUtil` table, with
      `ItemTransmogInfoMixin` and `Constants.Transmog`, is done
      (`Util/ItemUtil.lua`, `src/item/TransmogConstants.cpp`). `ItemButtonUtil`
      and `ItemUtil.DoesAnyItemSlotMatchItemContext` are not.
- [ ] ★ `DataProvider`, `IndexRangeDataProvider`, `TreeListDataProvider`,
      `FrameFactory`, `TemplateInfoCache` (ScrollBox needs these first).
- [ ] `ColorPickerFrame:SetupColorPickerAndShow`/`GetColorAlpha`/
      `GetExtraInfo`/`GetPreviousValues`; `GetMoneyString` 3.80 arguments +
      `Constants.MoneyFormattingConstants`.
- [x] `CvarUtil` (`CVarCallbackRegistry`, `CVarAccessorMixin`) and
      `CVAR_UPDATE` on every cvar change, deferred and coalesced.
      `Util/CvarUtil.lua`, `src/cvar/Update.cpp`. `[C]` `cvar/Update.cpp`.
- [ ] `CallbackRegistrantMixin`, `BindingUtil`, `PlayerLocation`, `SecureTypes`,
      `ProxyUtil`, `TaggableObject`, `Flags`, `ObjectUpdater`, `CircularBuffer`,
      `Interpolator`, `EasingUtil`, `ScriptAnimationUtil`, `SmoothStatusBar`,
      `TypeUtil`, `StringUtil`, `ExportUtil`, `Vector4D`, `ColorSwatchTemplate`,
      `SelectableButton`, `ButtonGroup`.
- [ ] Compat forwards (`C_AddOns.*`, `C_KeyBindings.*`, `issecure*`,
      `C_RestrictedActions.IsAddOnRestrictionActive`, …). Overlaps with §2.1.
- [ ] 3.80 FrameXML helpers Tsoukie ships: `PartyUtil`,
      `GetGroupMemberCountsForDisplay`, `GetDisplayedAllyFrames`,
      `GetTexCoordsForRoleSmallCircle`,
      `CompactUnitFrame_UtilShouldDisplayDebuff`, `GameLimitedMode_IsActive`,
      `PlayerInteractionFrameManagerMixin` (with the §2.3 events).
- [ ] Font objects `GameFontNormalMed1` and `GameFontHighlightHuge` (a missing
      font object breaks the load), `SharedTooltipTemplate`,
      `InsecureActionButtonTemplate`.
- [x] Small missing functions: TableUtil `CollectTableDifferences`,
      `tInvertToArray`, `SafeCountTable`; `CreateSecureMixinCopy`; Pools
      `CheckAllowReleaseObject`; `GetSpellInfoFromHyperlink`; Constants
      extras (`MOONKIN_FORM`, `FACTION_LABELS`, the panel and role-icon
      constants). `Pool_HideAndSetToDefaults` moved to the `SetToDefaults`
      item in §5, which it needs; `AddSourceLocationExclude` came with
      `GetSourceLocation`.

### 4.2 Lua that waits on small natives (§2.4, §2.5)

- [ ] `FormattingUtil` (`FormatLargeNumber`, `FormatPercentage`, …), `PixelUtil`
      (★ nameplate, glow and bar addons), `FrameUtil.*` (event registration,
      `SpecializeFrameWithMixins`, `DoesAncestryInclude`, `FitToParent`, …),
      `RegionUtil`, `AnchorUtil` (base for ScrollBox), `GridLayoutUtil`,
      `LayoutFrame` family, `ButtonStateBehaviorMixin`, `MixinUtil`,
      `TableBuilder`, `AddOnUtil`, `Spell`/`SpellMixin`, `Event.lua`.

---

## 5. Engine UI extensions `[N]`

- [x] XML `parentArray` on frames, textures and font strings. `xml/ParentArray.cpp`.
- [x] XML `relativeKey` on `<Anchor>` (`xml/RelativeKey.cpp`) and
      `inherit="prepend|append"` on frame `<Scripts>` handlers
      (`xml/ScriptInherit.cpp`). Animation script handlers do not take
      `inherit` yet.
- [x] XML `scale`, `registerForDrag` (`xml/NativeSetters.cpp`), `useParentLevel`
      (+ `SetUsingParentLevel`/`IsUsingParentLevel`, `frame/UseParentLevel.cpp`),
      `desaturated` (`texture/Desaturation.cpp`), `<Color color="GLOBAL"/>`
      (`xml/Color.cpp`), `<MaskTexture>` / `<MaskedTextures>` (`xml/Layers.cpp`),
      `mask=` (`texture/Mask.cpp`), `hWrapMode`/`vWrapMode` with `SetTexture`'s
      wrap and filter arguments (`texture/Wrap.cpp`), `intrinsic` with
      `CreateFrame` of an intrinsic type (`xml/Intrinsics.cpp`), the script
      binding types for `GetScript`/`HookScript` (`frame/ScriptBindings.cpp`),
      and the bundled `EventFrame`, `EventButton`, `EventEditBox`,
      `EventScrollFrame`.
- [ ] ★ XML attributes: `textureSubLevel` (needs draw sublevels: 3.3.5's
      `SetDrawLayer` has none).
      `[C]` `xml/*`. M.
- [ ] ★ Modern animation on top of 3.3.5's native system:
  - targeting: `SetTarget`, `SetTargetName`, `SetChildKey`, `SetTargetKey`,
    `SetTargetParent`, `GetTarget`; XML `target`/`targetKey`/`childKey` (108
    3.80 XML files). M–L.
  - `Alpha:SetFromAlpha/SetToAlpha` + XML `fromAlpha`/`toAlpha`; `Scale` from/to.
    S–M.
  - group controls: `Play(reverse, offset)`, `Restart`, `SetPlaying`,
    `IsReverse`, `GetElapsed`, speed multiplier, `SetToFinalAlpha` (+ XML),
    `RemoveAnimations`, XML `parentArray`. M.
  - `Path:SetCurveType`/`GetMaxControlPointOrder` aliases;
    `Animation:Restart`/`SetPlaying`; the `recomputeGroupDuration` argument. S.
  - new types: `FlipBook`, `VertexColor`, `TextureCoordTranslation`; later
    `LineTranslation`/`LineScale` (needs Lines). M–L.
- [ ] ★ Slider: `SetEnabled`, `Set/GetObeyStepOnDrag`, `Set/GetStepsPerPage`,
      `IsDraggingThumb`, `SetValue(v, treatAsMouseEvent)`,
      `OnValueChanged(self, value, userInput)`. `[C]` `slider/Value.cpp`. M.
- [ ] `RegisterEventCallback` family (`C_EventUtils.IsCallbackEvent`,
      `Register/UnregisterEventCallback`, `…UnitEventCallback`, frame forms).
      `[C]` `event/Callback.cpp`. M.
- [ ] `SetIgnoreParentAlpha` (+ XML), per-region `SetScale`/`GetEffectiveScale`
      on textures and font strings (+ `SetIgnoreParentScale`), frame
      `SetAlphaGradient`/`ClearAlphaGradient`/`HasAlphaGradient`,
      `SetToDefaults` (with Pools' `Pool_HideAndSetToDefaults`). M each.
      `GetSourceLocation` with `AddSourceLocationExclude` is done
      (`src/frame/SourceLocation.cpp`, `src/xml/NodeLine.cpp`).
- [ ] Textures: `GetRotation` + pivot `SetRotation`,
      `ResetTexCoord`, `SetSpriteSheetCell`, `SetVertexOffset`/`GetVertexOffset`/
      `ClearVertexOffsets`, textures larger than 1024. S–M.
- [x] `Texture:GetTextureFilePath`, `GetTextureInfo`, `TextureInfoGeneratorMixin`.
      `texture/FilePath.cpp`, `Util/TextureUtil.lua`,
      `DebugTools/TextureInfoGenerator.lua`.
- [ ] Font string `SetRotation`/`GetRotation` (+ XML), `ClearText`,
      `GetUnboundedStringWidthForText`, `SetTextScale`. M.
- [ ] Lines: `CreateLine`, start and end points, thickness, XML `<Line>`. L.
- [ ] Textures and font strings as mouse targets (scripts, mouse input,
      propagation, `GetMouseFoci` returning regions). Builds on
      `frame/MouseInput.cpp`. L.
- [x] ScrollingMessageFrame 3.80 mixin methods: `TransformMessages`,
      `RemoveMessagesByPredicate`, `BackFillMessage`, `AdjustMessageColors`,
      the scroll and fade methods, `AddOnDisplayRefreshedCallback`,
      `SetOnScrollChangedCallback`. Existing methods keep their 3.3.5 shape
      (`GetMessageInfo`, `GetInsertMode`). `src/scrollingmessageframe/*`.
      Left out: `ForEachMessage` (takes 3.80's internal entries),
      `SetScrollAllowed` (3.80 uses it only on ScrollBox and ScrollBar), text
      selection and copy (`SetTextCopyable`, the copied and right-click
      callbacks).
- [ ] Cooldown leftovers: `SetEdgeScale`, `SetUseCircularEdge`,
      `SetCooldownFromDurationObject`, `SetCooldownUNIX`, `SetCountdownFont`,
      `SetTexCoordRange`, `Set/GetUseAuraDisplayTime`. S.
- [ ] `C_DurationUtil.CreateDurationTextBinding` (+ methods),
      `CreateManualClock`. M.

---

## 6. Big UI stacks (in order)

### 6.1 Atlas + nine-slice `[N]` L

- [ ] ★ `SetAtlas`/`GetAtlas`, atlas names in the button texture setters,
      `Set*Atlas`, XML `atlas=`/`useAtlasSize`, `C_Texture.GetAtlasInfo`,
      `C_Texture.GetAtlasExists`, `CreateAtlasMarkupWithAtlasSize`,
      `CreateAtlasMarkup`, `|A…|a` markup, the atlas table and its art
      (ClassicAPI embeds 55 BLPs; this repo embeds 1). `[C]` `texture/Atlas.cpp`,
      `AtlasData.h`, `frame/StateAtlas.cpp`, `src/embed/Textures/`. It unlocks
      almost everything in §6. Tsoukie does `SetAtlas` in Lua (an atlas info
      table + about 60 shipped textures, `Util/AtlasInfo.lua`). That covers
      Lua calls, but not XML `atlas=` or the button setters inside templates,
      so do it natively. Tsoukie's atlas table is a useful data source.
      `GetTextureInfo` (`Util/TextureUtil.lua`) then gets back its atlas lookup.
- [ ] Nine-slice: `Set/GetTextureSliceMargins`, `Set/GetTextureSliceMode`,
      `ClearTextureSlice`, `Enum.UITextureSliceMode`; then `NineSliceUtil` +
      layouts `[L]`. `[C]` `texture/Slice.cpp`. M–L.
- [ ] Then the templates `[L]`: panel templates (`ButtonFrameTemplate`,
      `PortraitFrameTemplate*`, `InsetFrameTemplate`, `SimplePanelTemplate`, …),
      `InputBoxInstructionsTemplate`/`SearchBoxTemplate`,
      `MinimalCheckboxTemplate`, `ThreeSliceButtonTemplate` family,
      `BasicFrameTemplate(WithInset)`, `TranslucentFrameTemplate`,
      `DialogBorder*Template`, `GlowBoxTemplate`, `UIPanelSquareButton`,
      `CapProgressBarTemplate`, `MagicButtonTemplate`, `TruncatedButtonTemplate`
      (Tsoukie has Lua and XML for most of these),
      `MinimalSliderWithSteppersTemplate`, `MinimalTabTemplate`, the
      `EventFrame`/`EventButton`/`EventEditBox`/`EventScrollFrame` intrinsics,
      `VisibleWhilePlayingAnimGroupTemplate`, `ModelSceneControlFrameTemplate`.

### 6.2 ScrollBox `[L]` L

- [ ] ★ `ScrollBox` with its views, `ScrollController`, `ScrollUtil`,
      `ScrollBar`, `WowScrollBoxList`, `WowTrimScrollBar`, `MinimalScrollBar`,
      `ScrollingEditBox`/`ScrollingFont`. About 6.8k lines from ClassicAPI
      `FrameXML/Scroll/*`. Needs §4.1 data providers, §4.2 AnchorUtil, §5 XML
      attributes, §6.1 atlas.

### 6.3 Menu, then Settings `[L]` L

- [ ] ★ `Blizzard_Menu`: `MenuUtil`, `Menu`, `Compositor`, the `DropdownButton`
      intrinsic and the `WowStyle*` dropdown templates. Needs ScrollBox,
      ButtonStateBehavior, SecureTypes/ProxyUtil, `intrinsic`, atlas.
- [ ] ★ Settings: `Settings.RegisterCanvasLayoutCategory`,
      `RegisterVerticalLayoutCategory`, `RegisterAddOnCategory`, `OpenToCategory`,
      `RegisterAddOnSetting`/`RegisterProxySetting`, `CreateCheckbox`/
      `CreateSlider`/`CreateDropdown`, `C_SettingsUtil` + `SETTINGS_LOADED` /
      `SETTINGS_PANEL_OPEN`. See D7 for the cheaper InterfaceOptions-backed
      version.

### 6.4 Developer tools `[L]`

- [x] Modern `/fstack`: highlight and anchor boxes, Alt to move the highlight,
      `fsobj`, its arguments, the `fstack_*` cvars and
      `FRAMESTACK_VISIBILITY_UPDATED`, `KeyCommand`, `StringToBoolean`.
      `DebugTools/FrameStack.lua`, `tooltip/FrameStackSettings.cpp`.
- [x] `/fstack` Shift (texture information) and Ctrl-C (copy the texture path).
- [x] The retail TableInspector: `/tinspect`, `DisplayTableInspectorWindow`,
      `TableAttributeDisplay`, `/fstack`'s Ctrl. Its scroll frame, filter box
      and list border are stand-ins (`DebugTools/TableInspector.xml`) until
      ScrollBox, `SearchBoxTemplate` and `TooltipBorderBackdropTemplate` exist.
- [ ] Modern `/etrace` (`Blizzard_EventTrace`), in-game AddonList (needs full
      `C_AddOns`). M each, once ScrollBox exists.
- [ ] (Low) `C_APIDocumentation` + browser. This could embed a filtered set of
      3.80's generated docs instead of ClassicAPI's per-registration
      descriptors. L.

---

## 7. Quests

- [x] ★ `C_QuestLog.GetQuestObjectives`, `IsOnQuest`, `GetQuestInfo`,
      `GetMaxNumQuests`, `GetMaxNumQuestsCanAccept`, `ShouldShowQuestRewards`,
      `IsQuestFromContentPush`, `Enum.QuestFrequency` (src/quest/Objectives.cpp,
      Log.cpp, Info.cpp). 3.80 has no `GetInfo`, `GetLogIndexForQuestID` or
      `IsComplete`.
- [x] Globals absent from 3.3.5 but in 3.80: `GetQuestLogIndexByID`,
      `IsQuestComplete`, `IsUnitOnQuestByQuestID`, `GetQuestID`,
      `HaveQuestData`, `CanAbandonQuest`, `GetQuestTagInfo` +
      `Enum.QuestTag` (src/quest/Log.cpp, Data.cpp, Info.cpp, Frame.cpp).
- [x] Super-tracking (`Get/SetSuperTrackedQuestID` + event),
      `QUEST_WATCH_LIST_CHANGED` (src/quest/SuperTrack.cpp, LogEvents.cpp).
- [x] `C_QuestInfoSystem`: the six 3.80 functions + `Enum.QuestCompleteSpellType`
      (src/quest/InfoSystem.cpp).
- [ ] Quest-map calls (`GetQuestUiMapID`, `GetQuestsOnMap`,
      `Get/SetMapForQuestPOIs`): after D1. M.

---

## 8. Wrath systems with 3.80 APIs `[W]`

ClassicAPI cannot port any of these, because 1.12 lacks the system.

- [ ] **8.1 ★ Instance and difficulty** (after D4): `GetInstanceInfo` appends
      `instanceID`, `instanceGroupSize`, `lfgDungeonID` (native);
      `GetDifficultyInfo`, `Get/SetDungeonDifficultyID`,
      `Get/SetRaidDifficultyID`, `IsLegacyDifficulty` (Lua); the
      `GetSavedInstanceInfo` appends; `C_RaidLocks` (except per-boss kill state,
      which the server never sends). M.
- [ ] **8.2 ★ Specialization / dual spec** (after D3): `C_SpecializationInfo.*`,
      `GetSpecialization`, `GetSpecializationInfo`, `GetNumSpecGroups`,
      `GetActiveSpecGroup`, `SetActiveSpecGroup`, `GetTalentTreeRoles`,
      `GetSpecializationInfoForClassID`, `GetTalentInfo(query)` (uses the existing
      `GetTalentIDByIndex`), `PLAYER_SPECIALIZATION_CHANGED`. 3.80 Wrath loads
      `Deprecated_Specialization_Wrath.lua`. S–M.
- [ ] **8.3 ★ `C_EquipmentSet`** on 3.3.5's native name-keyed manager (each set
      already has a server `m_id`): `CanUseEquipmentSets`,
      `GetNumEquipmentSets`, `GetEquipmentSetIDs`, `GetEquipmentSetID`,
      `GetEquipmentSetInfo`, `GetIgnoredSlots`, `GetItemIDs`, `GetItemLocations`,
      `Create/Save/Modify/DeleteEquipmentSet`, the ignore-slot calls,
      `EquipmentSetContainsLockedItems`, `UseEquipmentSet`, `PickupEquipmentSet`.
      Spec assignment (`AssignSpecToEquipmentSet`, …) needs client-side saved
      state. `[C]` `equipmentset/Api.cpp` (its v1 file format is 1.12-only). M.
- [ ] **8.4 ★ `C_CurrencyInfo.GetCurrencyInfo`** + list functions. 3.3.5
      currencies are items (CurrencyTypes.dbc maps ID to item). 3.80 asks for
      honor and arena points as 1901/1900; 3.3.5 has them as 104/103 backed by
      player fields. Also the `CURRENCY_DISPLAY_UPDATE` payload, `currency:`
      links, `GetCurrencyLink`, `PickupCurrency`. M.
- [ ] **8.5 `C_Calendar`**: about 60 renames and table reshapes over the 95
      native `Calendar*` functions, plus a small native piece (eventID,
      start/end times, invite GUIDs, `GetEventIndexInfo`,
      `EventRemoveInviteByGuid`). Club/community calls are stubs. Questie, ATT
      and ElvUI call it. M.
- [ ] **8.6 Vehicle, possess and override bars**: `CancelPetPossess`. The
      `Has*ActionBar`/`Get*BarIndex` calls, their globals and the
      `UPDATE_*` bar events are done (`src/action/Page.cpp`,
      `src/action/BarEvents.cpp`, `FrameXML/Deprecated_ActionBar.lua`), and
      so are the macro conditionals (`macro/Conditions.cpp`).
- [ ] **8.7 Guild**: `C_GuildInfo` renames (S), GUID-keyed calls and the
      `GetGuildRosterInfo` guid (M; the roster packet has the GUIDs),
      `GetGuildTabardInfo` (S–M), `C_GuildBank` renames (S).
- [ ] **8.9 Small Lua batches**: `C_SummonInfo`, `C_ItemSocketInfo`,
      `C_LFGInfo` basics, `C_LFGListRoles`, `C_DeathInfo`
      `GetSelfResurrectOptions`/`UseSelfResurrectOption` +
      `SELF_RES_SPELL_CHANGED` (`[C]` `death/SelfResurrect.cpp`),
      achievement extras (`GetAchievementCriteriaInfoByID`,
      `IsAchievementEligible`, appended returns), the 3.80 barbershop subset,
      arena helpers (`GetPersonalRatedInfo`, `RequestRatedInfo` from
      `GetArenaTeam`). S each.
- [ ] **8.10 Encounters**: `IsEncounterInProgress` from the engaged encounter
      units (S). `ENCOUNTER_START`/`ENCOUNTER_END`/`BOSS_KILL` can only be a
      heuristic: no 3.3.5 packet, and DungeonEncounter.dbc has no creature IDs.
      L.
- [ ] **8.11 PvP**: `JoinBattlefield` with BattlemasterList ID, the
      selected-battlefield renames, `GetRandomBGInfo`, `GetHolidayBGInfo`, the
      four `Get*BGRewards`, the `IsInBrawl`/`IsRatedMap`/`IsPVPMap` stubs (S);
      battlefield vehicles (M); world PvP from the Wintergrasp state
      (`GetWorldPVPAreaInfo`, `GetWorldPvPWaitTime`, `GetOutdoorPvPWaitTime`,
      `JoinWorldPVPQueue`, `WORLD_PVP_QUEUE`) (M; first check how 3.80 shows
      the queue invite); arena crowd-control and trinket tracking
      (`GetArenaCrowdControlInfo`, `ARENA_CROWD_CONTROL_SPELL_UPDATE`) as a
      combat-log estimate (M; high value for Gladius and sArena).
- [ ] **8.12 UI widgets from world states** (after D6): IconAndText from plain
      WorldStateUI rows, CaptureBar from `CAPTUREPOINT` rows, the two
      `UPDATE_*UI_WIDGET*` events. Every other widget getter returns nil. M–L.
- [ ] **8.13 Heal prediction** (after D9): `UnitGetIncomingHeals`,
      `UNIT_HEAL_PREDICTION`, `UnitGetTotalAbsorbs`, `UnitGetTotalHealAbsorbs` +
      events as estimates (L); the heal-prediction calculator object on the
      curve/FullUserdata pattern (M).
- [ ] **8.14 ★ Spell activation overlay**: 3.3.5 has no overlay system (no DBC,
      no events). Port ClassicAPI's `spell/ActivationOverlay.cpp` with a Wrath
      trigger table from 3.80 data, plus the usable-after-event spells:
      `C_SpellActivationOverlay.IsSpellOverlayed`, `Enum.ScreenLocationType`, the
      four `SPELL_ACTIVATION_OVERLAY_*` events. WeakAuras and LibButtonGlow use
      it. Also the button glow Lua: `ActionButton_ShowOverlayGlow`/
      `HideOverlayGlow`/`GetOverlayGlow` + `ActionBarButtonSpellActivationAlert`
      (Tsoukie: `Util/ActionButton.lua`, `Templates/ActionBarFrame.xml`). M–L.
- [ ] **8.15 Others**: `C_Minimap.GetTrackingInfo`/`SetTracking(index, on)`
      (turning tracking off needs a native cancel) S–M;
      trade-skill/trade/trainer wrappers S; `LEARNED_SPELL_IN_SKILL_LINE` with
      spellID S.

---

## 9. Map family (after D1) `[C]` + `[W]`

- [ ] C_Map core (13 functions) on WorldMapArea, plus Wrath dungeon floors and
      map groups. `[C]` `map/*`. L.
- [ ] `C_MapExplorationInfo.GetExploredMapTextures`,
      `GetExploredAreaIDsAtPosition`, `MAP_EXPLORATION_UPDATED`. M.
- [ ] `C_TaxiMap.GetAllTaxiNodes` (S–M), `GetTaxiNodesForMap` (M).
- [ ] `C_GossipInfo.GetPoiForUiMapID`/`GetPoiInfo` + `DYNAMIC_GOSSIP_POI_UPDATED`;
      `C_DeathInfo.GetCorpseMapPosition`/`GetDeathReleasePosition`/
      `GetGraveyardsForMap`; `UiMapPoint` `[L]`. M.

## 10. Collections (after D2)

- [ ] Mount journal: the 3.80 `C_MountJournal` over `GetCompanionInfo("MOUNT")`,
      Spell.dbc and the creature cache (core L, filters M; summon, favourites and
      stubs S; dragonriding and fanfare are stubs), its 3 events.
      `[C]` `mount/Journal.cpp` as a starting point.
- [ ] Companion pet journal: about 30 functions confirmed in the 3.80 binary,
      over `GetCompanionInfo("CRITTER")` (core M). Battle-pet functions need
      server data, so they are out.

---

## 11. Medium features from ClassicAPI

- [x] Action bars: the `ActionButtonUseKeyDown` cvar. `src/action/UseKeyDown.cpp`
      + `FrameXML/ActionButtonUseKeyDown.lua`. The range and usable events, the
      spell and pet action search and `GetSpell` are done too.
- [ ] `C_DeathRecap` (`GetRecapEvents`, `GetRecapLink`, `GetRecapMaxHealth`,
      `HasRecapEvents`) over 3.3.5's stored combat-log entries.
      `[C]` `combatlog/DeathRecap.cpp`. M.
- [x] `C_LootHistory` (`GetNumItems`, `GetItem`, `GetPlayerInfo`,
      `CanMasterLoot`, `GiveMasterLoot`, `Set/GetExpiration`) + the 4
      `LOOT_HISTORY_*` events. `src/loot/History.cpp`.
- [ ] `CanLootUnit`, `LOOT_READY`, `LOOT_ROLLS_COMPLETE`, `LOOT_ITEM_ROLL_WON`,
      `LOOT_SLOT_CHANGED`. S–M.
- [x] Bags: `SortBags`/`SortBankBags`, their settings and the bag slot flags
      steering them (`src/container/Sort.cpp`, `src/container/SlotFlags.cpp`).
- [ ] AH multi-stack posting as 3.80's
      `PostAuction(minBid, buyout, runTime, stackSize, numStacks)` +
      `AUCTION_MULTISELL_*`. `[C]` `auctionhouse/PostItem.cpp`. M.
- [ ] `C_AutoComplete.GetAutoCompleteResults` (table form), `IsRecognizedName`,
      `GetAutoCompleteRealms`, the 2 enums and 3 cvars. `[C]`
      `autocomplete/Names.cpp`. S–M.
- [ ] Models: `SetDisplayInfo`/`GetDisplayInfo`, `SetItem`, `SetPortraitZoom`,
      `SetCamDistanceScale`, `RefreshCamera`, `SetAnimation`, `FreezeAnimation`,
      `HasAnimation`, `Set/GetDoBlend`, `Set/GetKeepModelOnHide`,
      `ApplySpellVisualKit`; DressUpModel `UndressSlot`, `IsGeoReady`,
      `Set/GetSheathed`, `Set/GetAutoDress`, `IsSlotAllowed/Visible`, scripts
      `OnModelLoaded`/`OnAnimStarted`/`OnDressModel`; `TryOn` returns
      `Enum.ItemTryOnReason`. Reuse the ModelSceneActor engine code. M each.
- [ ] ModelScene leftovers for 3.80: `TakeActor`, scene and actor desaturation,
      `SetPreferModelCollisionBounds`, `SetSheathedCategory`/
      `UseUnitSheatheCategory`, `SetModelByUnit` `holdBowString`/`customRaceID`,
      `Enum.UIModelSceneContext`, `UI_MODEL_SCENE_INFO_UPDATED`. About 80
      ClassicAPI-only scene extensions rank low.
- [ ] `SetPortraitTextureFromCreatureDisplayID` (M), `SetUnitCursorTexture`
      (S–M, builds on soft targeting).
- [ ] Nameplate look: `nameplateSelectedAlpha`, `nameplateNotSelectedAlpha`,
      and the rest of the alpha/scale cvars. S–M.
      `nameplateUseClassColorForFriendlyPlayerUnitNames` is done
      (`src/nameplate/NameColor.cpp`), and `nameplateOccludedAlphaMult`
      (`src/nameplate/Alpha.cpp`, opt-in: default 1).
      **Parked**: 5b `nameplateOtherAtBase`, 5c `nameplateShowOffscreen`.
- [ ] Console: `ConsoleGetAllCommands`, `ConsoleEcho`,
      `ConsolePrintAllMatchingCommands`, `ConsoleGetColorFromType`,
      `Console{Get,Set}FontHeight`, `CalculateStringEditDistance`, the `CONSOLE_*`
      events. `[C]` `console/*`. S–M.
- [ ] `C_UnitAuras.GetAuraDataBySpellName`;
      `C_SpecializationInfo.GetTalentInfo`. S.

## 12. Large / low priority

- [ ] ActionCam: the `ActionCam` command, `CameraKeepCharacterCentered`,
      `CameraReduceUnexpectedMovement`, `test_cameraOverShoulder`,
      `…DynamicPitch*`, `…HeadMovement*`, `…TargetFocus*`, `cameraZSmooth`.
      `[C]` `camera/ActionCam.cpp`. L. Also `CenterCamera` (S–M).
- [ ] GamePad (D8). L.
- [ ] Binding contexts (`C_KeyBindings.Activate/DeactivateBindingContext`, …).
      M–L.
- [ ] `SaveCharacterOrder` (glue). M.
- [ ] `C_AutoLoot.SetUseAutoLootToggle`. S–M.
- [ ] Advanced combat log file (`advancedCombatLogging`). L.
- [ ] `table.freeze`/`table.isfrozen`. L.
- [ ] Launch options `-gluescript`/`-gamescript`. S–M.
- [ ] ClassicAPI-only, lowest priority: `C_GameObjectInfo`, `C_Loot`,
      `C_Item.GetItemData`/`GetItemSellPrice`/the `Get*ItemID` scrapers/…,
      `SendWhoQueryByName`, map user waypoints, `C_Minimap.GetViewRadius`,
      junk-selling merchant calls, the ClassicAPI `C_Macro`, `GetCurrentChatEvent`,
      `RegisterGUIDEvent`, `expandedCursors`, `ExportSoundFiles`, the `/profiler`,
      saved accounts, the `ClassicAPI` mirror table, `IsChatAFK`/`IsChatDND`,
      `EditBox:SetReadOnly`, `SetIgnoreFramerateThrottle`/`SetMaxAnimFramerate`,
      the radial progress bar.

---

## Not doing

- **Shelved**: the damage meter (`C_DamageMeter` + UI; 3.3.5 addons cover it,
  and the branch `damage-meter` holds L1); encounter replay /
  `C_CombatLogReplay` (needs the meter, the advanced log and a movement file).
- **Server data a 3.3.5 server never sends**: `C_LFGList`; Raid Finder,
  scenarios, Call to Arms, BG ready and role checks, role polls; the heirloom
  collection (except `IsItemHeirloom`); incoming-summon status of others;
  graveyard choice; guild achievements and Cata guild features; arena opponent
  specs; rated BGs; saved-instance kill masks; world markers; `UNIT_PHASE`;
  alternate power bars; toy box; `C_ReportSystem`; battle pets; `PetAssistMode`;
  `START_TIMER` (BG countdown; only estimable from chat text).
- **Retail-only (not used by the 3.80 Wrath UI)**: `C_EncounterJournal`,
  `C_TraitConfig`, the modern barbershop options, calendar communities, the
  Cata glyph book, `C_SocialQueue`, `C_PetBattles`, `C_TaskQuest`,
  `C_QuestLine`, `C_QuestSession`, `C_Scenario`, `C_SpellDiminish`.
- **Native in 3.3.5 already**: animation groups, focus, CLEU, secure templates,
  macro conditionals and `#showtooltip`, talent previews, `scriptProfile` and
  addon memory, runes (`GetRuneCooldown`, `RUNE_*`), vehicles, threat, totems,
  titles, mirror timers, duel events, arena teams, `|T` markup, `/dump`,
  `/etrace`, `/framestack`. 3.3.5 creates tooltip lines on demand, so it has no
  tooltip line cap.
- **No file IDs on this client**: `Texture:GetTextureFileID`, `SetTexture` with a
  file ID; `GetTextureInfo` has no `"FileID"` type.
- **1.12-only (N/A)**: Lua 5.0→5.1 compatibility, Turtle WoW features, 1.12
  engine bug fixes, `CastSpellNoToggle`, the Craft frame.
- **Names no Blizzard client has** (user decision 2026-12-06).

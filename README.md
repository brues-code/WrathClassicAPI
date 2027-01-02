# WrathClassicAPI

WrathClassicAPI is a DLL for World of Warcraft 3.3.5a (build 12340). It adds
a large part of the modern WoW API — 550+ functions and 50+
events — so addons written for later versions (Wrath Classic and retail) run
with little or no change.

It hooks the engine after WoW boots and registers everything the same way WoW
registers its own Lua functions. Nothing else to install — the DLL is
self-contained.

It is the 3.3.5a sibling of [ClassicAPI](https://github.com/brues-code/ClassicAPI),
which does the same for 1.12.1.

## Highlights

The headline features. The complete per-function reference is in
**[docs/api](docs/api/README.md)**.

| Feature | Effect |
|---------|--------|
| [Retail-like `/reload`](docs/api/AddOns.md#reload-picks-up-new-addons-and-new-files) | `/reload` loads new addon folders and new files, and applies changes to `##` TOC lines such as `## SavedVariables:`. A deleted addon folder leaves the addon list. |
| [Modern TOC files](docs/api/AddOns.md#modern-toc-files) | Addons that ship one folder for many game versions load: version lists in `## Interface:`, `[Game]` and `[TextLocale]` in file lines, and `[AllowLoadGameType]` and the other per-file conditions. With [`## LoadSavedVariablesFirst`](docs/api/AddOns.md#savedvariables-loaded-first), code at file scope sees its saved values. |
| [Soft targeting](docs/api/SoftTargeting.md) | Bind **Interact With Target** to a key to interact with the nearest NPC, corpse, chest or node in front of you. The `softenemy` and `softfriend` tokens point at the best enemy and friendly unit in front of you. Spells with no unit go to them, and Tab can pick from the same candidates. |
| [Action bars](docs/api/ActionBar.md) | The `C_ActionBar` API, with range and usable events for each slot, the spell and pet action search, and key bindings that act when the key goes down. |
| [Unit auras](docs/api/UnitAuras.md) | `C_UnitAuras` gives each aura as an `AuraData` table with its instance ID, caster and times, for every unit. `UNIT_AURA_DELTA` lists the auras added, changed and removed. |
| [Event-driven nameplates](docs/api/Nameplates.md) | The `C_NamePlate` API, with `NAME_PLATE_UNIT_ADDED` and `NAME_PLATE_UNIT_REMOVED`. The `nameplateN` tokens work with every `UnitX` function and unit event. Nameplates can stack, and friendly names can show in class colours. |
| [Model scenes](docs/api/ModelScene.md) | `CreateFrame("ModelScene")` shows 3D models through a camera that you place, with its own light and fog. Actors show creatures and players in their own gear, riders on mounts and spell visuals. The scene templates add an orbit camera. |
| [Cooldown frames](docs/api/Cooldown.md) | `CreateFrame("Cooldown")` draws the modern sweep, edge, flash and countdown numbers by itself, with countdown formatters and `<Cooldown>` XML. |
| [Status bars](docs/api/StatusBar.md) | Fill styles, colour fills and desaturation. `SetValue` can slide smoothly to a new value, and a bar can fill by itself from a duration. |
| [Mask textures](docs/api/Textures.md) | `CreateMaskTexture`, `AddMaskTexture` and `SetMask` cut textures to a shape. `SetColorTexture` and `SetDesaturation` work on any texture. |
| [Loss of control](docs/api/LossOfControl.md) | `C_LossOfControl` and its events give each stun, fear, silence, root, disarm and school lockout on you, with its spell and time left. |
| [Text to speech](docs/api/VoiceChat.md) | `C_VoiceChat.SpeakText` reads text aloud with the voices installed on the computer. `C_TTSSettings` keeps the settings for the account and for each character. |
| [Macro conditionals](docs/api/Macro.md#macro-conditionals) | `[known]`, `[resting]`, `[canexitvehicle]`, `[possessbar]`, `[overridebar]` and others work in macros and secure state drivers. [Ground spells](docs/api/Spell.md#ground-spells-at-a-unit-or-the-cursor) go to the ground under a unit or the cursor at once, for example `/cast [@cursor] Blizzard`. |
| [Frame stack](docs/api/Tooltip.md#fstack-showhidden-showregions-showanchors) and [table inspector](docs/api/TableInspector.md) | `/fstack` lists the frames and regions under the cursor with their anchors, textures and the file and line that made each one. `/tinspect` browses any table or frame. |
| [Encoding](docs/api/Encoding.md) | `C_EncodingUtil`: hex, Base64, deflate, zlib and gzip compression, JSON and CBOR. |
| [Logins](docs/api/Login.md) and [character order](docs/api/CharacterList.md) | `C_Login` logs in from your own GlueXML and keeps cached credentials for each account. `SaveCharacterOrder` keeps the order of the character list. |
| [Copy and paste](docs/api/Client.md#copy-and-paste-keep-every-character) | Edit boxes and `CopyToClipboard` keep every character: Cyrillic, Chinese, Korean, accented letters and symbols. |
| [Settings page](docs/api/CVar.md) | The AddOns tab of Interface Options has a **WrathClassicAPI** page. It lists every cvar the library adds, with what it does and its default, and a control to change each one. |

Smaller behavior fixes, such as `GetItemInfo` asking the server for an item
that is not cached, are in **[docs/api](docs/api/README.md)** with the API
that they change.

## Full API reference

Everything WrathClassicAPI adds, in full. Each section is collapsed — click
a heading to expand it. For signatures and return values, see the
per-function reference in **[docs/api](docs/api/README.md)**.

<details>
<summary><b>In-game Lua calls</b> — 550+ functions across 58 namespaces</summary>

| Namespace | Calls |
|-----------|-------|
| [ActionBar](docs/api/ActionBar.md) | `C_ActionBar.EnableActionRangeCheck`, `C_ActionBar.HasAction`, `C_ActionBar.GetActionCooldown`, `C_ActionBar.GetActionCooldownDuration`, `C_ActionBar.GetActionTexture`, `C_ActionBar.GetActionText`, `C_ActionBar.UsesActionText`, `C_ActionBar.GetSpell`, `C_ActionBar.IsItemAction`, `C_ActionBar.GetItemActionOnEquipSpellID`, `C_ActionBar.GetActionUseCount`, `C_ActionBar.GetActionDisplayCount`, `C_ActionBar.GetActionCharges`, `C_ActionBar.GetActionChargeDuration`, `C_ActionBar.IsUsableAction`, `C_ActionBar.IsActionInRange`, `C_ActionBar.HasRangeRequirements`, `C_ActionBar.IsCurrentAction`, `C_ActionBar.IsAutoRepeatAction`, `C_ActionBar.IsAttackAction`, `C_ActionBar.IsEquippedAction`, `C_ActionBar.IsConsumableAction`, `C_ActionBar.IsStackableAction`, `C_ActionBar.GetActionAutocast`, `C_ActionBar.IsHelpfulAction`, `C_ActionBar.IsHarmfulAction`, `C_ActionBar.GetActionBarPage`, `C_ActionBar.SetActionBarPage`, `C_ActionBar.GetBonusBarOffset`, `C_ActionBar.HasBonusActionBar`, `C_ActionBar.IsPossessBarVisible`, `C_ActionBar.GetBonusBarIndex`, `C_ActionBar.GetVehicleBarIndex`, `C_ActionBar.GetTempShapeshiftBarIndex`, `C_ActionBar.GetOverrideBarIndex`, `C_ActionBar.GetMultiCastBarIndex`, `C_ActionBar.GetExtraBarIndex`, `C_ActionBar.HasVehicleActionBar`, `C_ActionBar.HasTempShapeshiftActionBar`, `C_ActionBar.HasOverrideActionBar`, `C_ActionBar.HasExtraActionBar`, `C_ActionBar.GetOverrideBarSkin`, `C_ActionBar.ShouldOverrideBarShowHealthBar`, `C_ActionBar.ShouldOverrideBarShowManaBar`, `C_ActionBar.FindSpellActionButtons`, `C_ActionBar.HasSpellActionButtons`, `C_ActionBar.IsOnBarOrSpecialBar`, `C_ActionBar.GetPetActionPetBarIndices`, `C_ActionBar.HasPetActionPetBarIndices`, `C_ActionBar.FindPetActionButtons`, `C_ActionBar.HasPetActionButtons`, `C_ActionBar.IsAutoCastPetAction`, `C_ActionBar.IsEnabledAutoCastPetAction`, `C_ActionBar.ToggleAutoCastPetAction`, `C_ActionBar.IsEquippedGearOutfitAction`; the `ActionButtonUseKeyDown` cvar |
| [AddOns](docs/api/AddOns.md) | `C_AddOns.GetAddOnLocalTable`, `C_AddOns.IsAddOnLoaded`, `C_AddOns.GetAddOnOptionalDependencies`; `/reload` picks up new addons and files, modern TOC files, `## LoadSavedVariablesFirst` |
| [Buttons](docs/api/Buttons.md) | `Button:SetEnabled` (buttons and check buttons) |
| [Camera](docs/api/Camera.md) | the `cameraFov`, `cameraIndirectVisibility` and `cameraIndirectOffset` cvars |
| [CharacterList](docs/api/CharacterList.md) | `SaveCharacterOrder` |
| [ChatBubbles](docs/api/ChatBubbles.md) | `C_ChatBubbles.GetAllChatBubbles` |
| [Client](docs/api/Client.md) | `CopyToClipboard`, `FlashClientIcon`, `IsKeyDown`, `GetCursorDelta`, the `spellID` from `GetCursorInfo`, the `EnableBlinkApplicationIcon` cvar; copy and paste keep every character |
| [Color](docs/api/Color.md) | `C_ColorUtil.ConvertRGBToHSV`, `C_ColorUtil.ConvertHSVToRGB`, `C_ColorUtil.ConvertHSVToHSL`, `C_ColorUtil.ConvertHSLToHSV`, `C_ColorUtil.ConvertHSLToRGB`, `C_ColorUtil.GenerateTextColorCode`, `C_ColorUtil.WrapTextInColor`, `C_ColorUtil.WrapTextInColorCode` |
| [CombatLog](docs/api/CombatLog.md) | `C_CombatLog.GetCurrentEventInfo`, `CombatLogGetCurrentEventInfo`; combat-log events wait at most 2 seconds for names |
| [Container](docs/api/Container.md) | `C_Container.GetContainerNumSlots`, `C_Container.GetContainerItemInfo`, `C_Container.GetContainerItemID`, `C_Container.HasContainerItem`, `C_Container.GetContainerItemLink`, `C_Container.GetContainerItemDurability`, `C_Container.GetContainerItemGems`, `C_Container.GetContainerItemQuestInfo`, `C_Container.GetContainerItemCooldown`, `C_Container.GetItemCooldown`, `C_Container.GetContainerNumFreeSlots`, `C_Container.GetContainerFreeSlots`, `C_Container.ContainerIDToInventoryID`, `C_Container.GetBagName`, `C_Container.GetContainerItemPurchaseInfo`, `C_Container.GetContainerItemPurchaseItem`, `C_Container.GetContainerItemPurchaseCurrency`, `C_Container.ContainerRefundItemPurchase`, `C_Container.PickupContainerItem`, `C_Container.SplitContainerItem`, `C_Container.UseContainerItem`, `C_Container.SocketContainerItem`, `C_Container.ShowContainerSellCursor`, `C_Container.SetBagPortraitTexture`, `C_Container.SetItemSearch`, `C_Container.IsContainerFiltered`, `C_Container.SortBags`, `C_Container.SortBankBags`, `C_Container.SetSortBagsRightToLeft`, `C_Container.GetSortBagsRightToLeft`, `C_Container.SetBackpackAutosortDisabled`, `C_Container.GetBackpackAutosortDisabled`, `C_Container.SetBankAutosortDisabled`, `C_Container.GetBankAutosortDisabled`, `C_Container.GetBagSlotFlag`, `C_Container.SetBagSlotFlag`, `C_Container.IsBagSlotFlagEnabledOnOtherBankBags`, `Enum.BagSlotFlags`, `C_Container.SwapItems`, `C_Container.MoveItem`, `C_Container.GetContainerItemRepairCost`, `C_Container.CalculateTotalNumberOfFreeBagSlots`, `Enum.BagIndex` |
| [Cooldown](docs/api/Cooldown.md) | `Cooldown` frame methods (`SetCooldownDuration`, `SetCooldownFromExpirationTime`, `Clear`, `Pause`/`Resume`, `GetCooldownTimes`, swipe, edge and bling textures and colours, `SetRotation`, countdown numbers and formatters), `OnCooldownDone` script |
| [Curve](docs/api/Curve.md) | `C_CurveUtil.CreateCurve`, `C_CurveUtil.CreateColorCurve` (curve objects), `C_CurveUtil.EvaluateColorFromBoolean`, `C_CurveUtil.EvaluateColorValueFromBoolean`, `C_CurveUtil.EvaluateGameCurve`, `Enum.LuaCurveType` |
| [CVar](docs/api/CVar.md) | `C_CVar.GetCVar`, `C_CVar.SetCVar`, `C_CVar.GetCVarDefault`, `C_CVar.RegisterCVar`, `C_CVar.GetCVarBool`, `C_CVar.GetCVarInfo`, `C_CVar.DoesCVarExist`, `C_CVar.AreCVarsLoaded`, `C_CVar.GetCVarBitfield`, `C_CVar.SetCVarBitfield`, `C_CVar.SetTempCVar`, `C_CVar.RemoveTempCVar`, `CVAR_UPDATE` on every cvar change |
| [Duration](docs/api/Duration.md) | `C_DurationUtil.CreateDuration` (duration objects, with `Evaluate*` through curves), `Enum.DurationTimeModifier`, `UnitCastingDuration`, `UnitChannelDuration` |
| [Encoding](docs/api/Encoding.md) | `C_EncodingUtil.EncodeHex`, `C_EncodingUtil.DecodeHex`, `C_EncodingUtil.EncodeBase64`, `C_EncodingUtil.DecodeBase64`, `C_EncodingUtil.CompressString`, `C_EncodingUtil.DecompressString`, `C_EncodingUtil.SerializeJSON`, `C_EncodingUtil.DeserializeJSON`, `C_EncodingUtil.SerializeCBOR`, `C_EncodingUtil.DeserializeCBOR`, `Enum.Base64Variant`, `Enum.CompressionMethod`, `Enum.CompressionLevel`, `Constants.EncodingLimits` |
| [Events](docs/api/Events.md) | `C_EventUtils.IsEventValid`, `Frame:RegisterUnitEvent`, `Frame:IsEventRegistered` |
| [Expansion](docs/api/Expansion.md) | `GetClassicExpansionLevel`, `ClassicExpansionAtLeast`, `ClassicExpansionAtMost` |
| [FontStrings](docs/api/FontStrings.md) | `FontString:GetUnboundedStringWidth`, `FontString:GetLineHeight`, `FontString:GetNumLines`, `FontString:GetWrappedWidth`, `FontString:IsTruncated`, `FontString:SetTextToFit`, `FontString:SetMaxLines`, `FontString:GetMaxLines` |
| [Frames](docs/api/Frames.md) | `Frame:SetPropagateKeyboardInput`, `Frame:GetPropagateKeyboardInput`, `Frame:SetClipsChildren`, `Frame:DoesClipChildren`, `Frame:GetScript`, `Frame:HookScript`, `LE_SCRIPT_BINDING_TYPE_*`, `Frame:SetUsingParentLevel`, `Frame:IsUsingParentLevel`, `Frame:SetMouseClickEnabled`, `Frame:SetMouseMotionEnabled`, `Frame:EnableMouseMotion`, `Frame:IsMouseClickEnabled`, `Frame:IsMouseMotionEnabled`, `Frame:SetPropagateMouseClicks`, `Frame:CanPropagateMouseClicks`, `Frame:SetPassThroughButtons`, `Frame:SetPropagateMouseMotion`, `Frame:CanPropagateMouseMotion`, `Frame:IsMouseMotionFocus`, `GetMouseFoci` |
| [FriendList](docs/api/FriendList.md) | `C_FriendList.GetNumFriends`, `C_FriendList.GetNumOnlineFriends`, `C_FriendList.GetFriendInfo`, `C_FriendList.GetFriendInfoByIndex`, `C_FriendList.SetFriendNotes`, `C_FriendList.SetFriendNotesByIndex`, `C_FriendList.IsFriend`, `C_FriendList.IsIgnored`, `C_FriendList.IsIgnoredByGuid` |
| [Glyphs](docs/api/Glyphs.md) | `C_GlyphInfo.GetGlyphInfoByID`, `C_GlyphInfo.GetGlyphLink`, `GetPendingGlyphInfo`; `GetGlyphSocketInfo` returns the glyphID |
| [Gossip](docs/api/Gossip.md) | `C_GossipInfo.GetText`, `C_GossipInfo.GetOptions`, `C_GossipInfo.GetAvailableQuests`, `C_GossipInfo.GetActiveQuests`, `C_GossipInfo.GetNumOptions`, `C_GossipInfo.GetNumAvailableQuests`, `C_GossipInfo.GetNumActiveQuests`, `C_GossipInfo.SelectOption`, `C_GossipInfo.SelectOptionByIndex`, `C_GossipInfo.SelectAvailableQuest`, `C_GossipInfo.SelectActiveQuest`, `C_GossipInfo.CloseGossip`, `C_GossipInfo.ForceGossip`, `Enum.GossipOptionStatus`, `Enum.GossipOptionRecFlags` |
| [Group](docs/api/Group.md) | `IsInGroup`, `IsInRaid` |
| [Item](docs/api/Item.md) | `C_Item.ActionBindsItem`, `C_Item.BindEnchant`, `C_Item.CanBeRefunded`, `C_Item.ConfirmBindOnUse`, `C_Item.ConfirmNoRefundOnUse`, `C_Item.ConfirmOnUse`, `C_Item.DoesItemExist`, `C_Item.DoesItemExistByID`, `C_Item.DoesItemMatchTargetEnchantingSpell`, `C_Item.DropItemOnUnit`, `C_Item.EndBoundTradeable`, `C_Item.EndRefund`, `C_Item.EquipItemByName`, `C_Item.GetCurrentItemLevel`, `C_Item.GetDetailedItemLevelInfo`, `C_Item.GetItemClassInfo`, `C_Item.GetItemCount`, `C_Item.GetItemFamily`, `C_Item.GetItemGem`, `C_Item.GetItemGemID`, `C_Item.GetItemGUID`, `C_Item.GetItemIcon`, `C_Item.GetItemIconByID`, `C_Item.GetItemID`, `C_Item.GetItemIDForItemInfo`, `C_Item.GetItemInfo`, `C_Item.GetItemInfoInstant`, `C_Item.GetItemInventorySlotInfo`, `C_Item.GetItemInventorySlotKey`, `C_Item.GetItemInventoryType`, `C_Item.GetItemInventoryTypeByID`, `C_Item.GetItemLink`, `C_Item.GetItemLocation`, `C_Item.GetItemMaxStackSize`, `C_Item.GetItemMaxStackSizeByID`, `C_Item.GetItemName`, `C_Item.GetItemNameByID`, `C_Item.GetItemNumAddedSockets`, `C_Item.GetItemNumSockets`, `C_Item.GetItemQuality`, `C_Item.GetItemQualityByID`, `C_Item.GetItemQualityColor`, `C_Item.GetItemSetInfo`, `C_Item.GetItemSpell`, `C_Item.GetItemSubClassInfo`, `C_Item.GetItemUniqueness`, `C_Item.GetItemUniquenessByID`, `C_Item.GetStackCount`, `C_Item.IsBound`, `C_Item.IsConsumableItem`, `C_Item.IsCurrentItem`, `C_Item.IsDressableItem`, `C_Item.IsEquippableItem`, `C_Item.IsEquippedItem`, `C_Item.IsEquippedItemType`, `C_Item.IsHarmfulItem`, `C_Item.IsHelpfulItem`, `C_Item.IsItemDataCached`, `C_Item.IsItemDataCachedByID`, `C_Item.IsItemInRange`, `C_Item.IsLocked`, `C_Item.IsUsableItem`, `C_Item.ItemHasRange`, `C_Item.LockItem`, `C_Item.LockItemByGUID`, `C_Item.PickupItem`, `C_Item.ReplaceEnchant`, `C_Item.ReplaceTradeEnchant`, `C_Item.RequestLoadItemData`, `C_Item.RequestLoadItemDataByID`, `C_Item.UnlockItem`, `C_Item.UnlockItemByGUID`, `C_Item.UseItemByName`, `GetInventoryItemRepairCost`; `GetItemInfo` asks the server for an item that is not cached |
| [Login](docs/api/Login.md) | `C_Login.Login`, `C_Login.CachedLogin`, `C_Login.GetCachedCredentials`, `C_Login.GetLastLoginTime`, `C_Login.DeleteCachedCredentials` |
| [LootHistory](docs/api/LootHistory.md) | `C_LootHistory.GetNumItems`, `C_LootHistory.GetItem`, `C_LootHistory.GetPlayerInfo`, `C_LootHistory.SetExpiration`, `C_LootHistory.GetExpiration`, `C_LootHistory.CanMasterLoot`, `C_LootHistory.GiveMasterLoot`, `LOOT_ROLL_TYPE_*` |
| [LossOfControl](docs/api/LossOfControl.md) | `C_LossOfControl.GetActiveLossOfControlData`, `C_LossOfControl.GetActiveLossOfControlDataByUnit`, `C_LossOfControl.GetActiveLossOfControlDataCount`, `C_LossOfControl.GetActiveLossOfControlDataCountByUnit`, `C_LossOfControl.GetActiveLossOfControlDuration`, `Constants.LossOfControlConsts`, the `LOSS_OF_CONTROL_DISPLAY_*` strings, `C_Spell.GetSpellLossOfControlCooldownInfo`, `C_Spell.GetSpellLossOfControlCooldownDuration`, `C_Spell.GetSpellLossOfControlCooldown`, `C_ActionBar.GetActionLossOfControlCooldownInfo`, `C_ActionBar.GetActionLossOfControlCooldownDuration`, `C_ActionBar.GetActionLossOfControlCooldown`, `GetSpellLossOfControlCooldown`, `GetActionLossOfControlCooldown` |
| [Lua](docs/api/Lua.md) | `xpcall` with arguments for the called function, `mapvalues`, `strsplittable`, `strcmputf8i`, `table.count`, `table.create`, `C_TableUtil.FindIndexedMismatch`, `GetCallstackHeight`, `GetErrorCallstackHeight`, `SetErrorCallstackHeight` |
| [Macro](docs/api/Macro.md) | `GetMacroIcons`, `GetMacroItemIcons`, `GetLooseMacroIcons`, `GetLooseMacroItemIcons`, the macro conditionals `[known]`, `[resting]`, `[canexitvehicle]`, `[petbattle]`, `[possessbar]`, `[shapeshift]`, `[overridebar]` and `[extrabar]`, the slash commands `/stopspelltarget`, `/petdismiss`, `/tm` and `/randompet`, `Constants.SpellBookSpellIDs` |
| [Mixins](docs/api/Mixins.md) | `Mixin`, `CreateFromMixins` |
| [ModelScene](docs/api/ModelScene.md) | `ModelScene` frame type (actors, camera, light, fog), `ModelSceneActor` (spell visual kits; units, `TryOn`, `Undress` and sheathing; riders on mounts), `Enum.ItemTryOnReason`, the scene templates with the orbit camera, `C_ModelInfo`, `Enum.ModelBlendOperation`, `Enum.ModelLightType`, `Enum.ModelSceneType`, `Enum.UIModelSceneFlags` |
| [Nameplates](docs/api/Nameplates.md) | `C_NamePlate.GetNamePlates`, `C_NamePlate.GetNamePlateForUnit`, `C_NamePlate.GetNamePlateSize`, `C_NamePlate.SetNamePlateSize`, `C_NamePlateManager.GetNamePlateHitTestInsets`, `C_NamePlateManager.SetNamePlateHitTestInsets`, the `nameplateN` unit tokens (with unit events), the `nameplateMaxDistance` cvar, the per-kind `nameplateShowFriendly*` / `nameplateShowEnemy*` cvars, class-coloured friendly player names (`nameplateUseClassColorForFriendlyPlayerUnitNames`), fainter nameplates out of sight (`nameplateOccludedAlphaMult`), nameplate stacking (`nameplateStackingTypes`, `nameplateOverlapH`, `nameplateOverlapV`, `Enum.NamePlateStackType`, `nameplate:SetStackingBoundsFrame`) |
| [NewItems](docs/api/NewItems.md) | `C_NewItems.IsNewItem`, `C_NewItems.RemoveNewItem`, `C_NewItems.ClearAll` |
| [Numbers](docs/api/Numbers.md) | `BreakUpLargeNumbers` (with the `breakUpLargeNumbers` cvar), `AbbreviateNumbers`, `AbbreviateLargeNumbers`, `C_StringUtil.GetDefaultAbbreviationBreakpoints` |
| [PlayerInfo](docs/api/PlayerInfo.md) | `C_PlayerInfo.CanUseItem`, `C_PlayerInfo.GetAlternateFormInfo`, `C_Glue.IsOnGlueScreen`, `GetSheathState`, `GetShapeshiftFormID`, `GetAverageItemLevel` |
| [PlayerInteractionManager](docs/api/PlayerInteractionManager.md) | `C_PlayerInteractionManager.IsInteractingWithNpcOfType`, `Enum.PlayerInteractionType`, the `PLAYER_INTERACTION_MANAGER_FRAME_SHOW` / `_HIDE` events |
| [QuestLog](docs/api/QuestLog.md) | `C_QuestLog.GetQuestIDForLogIndex`, `C_QuestLog.ReadyForTurnIn`, `GetQuestLogIndexByID`, `IsQuestComplete`, `C_QuestLog.IsOnQuest`, `SetSuperTrackedQuestID`, `GetSuperTrackedQuestID`, `C_QuestLog.GetMaxNumQuests`, `C_QuestLog.GetMaxNumQuestsCanAccept`, `IsUnitOnQuestByQuestID`, `C_QuestLog.GetTitleForQuestID`, `C_QuestLog.RequestLoadQuestByID`, `HaveQuestData`, `C_QuestLog.GetQuestInfo`, `C_QuestLog.GetQuestObjectives`, `GetQuestTagInfo`, `Enum.QuestTag`, `CanAbandonQuest`, `C_QuestLog.ShouldShowQuestRewards`, `GetQuestLogRewardXP` with a `questID`, `C_QuestLog.IsQuestFromContentPush`, `Enum.QuestFrequency`, `GetQuestID`, `C_QuestLog.IsQuestFlaggedCompleted`, `C_QuestLog.GetAllCompletedQuestIDs`, `C_QuestInfoSystem.GetQuestRewardSpells`, `C_QuestInfoSystem.HasQuestRewardSpells`, `C_QuestInfoSystem.GetQuestRewardSpellInfo`, `C_QuestInfoSystem.HasQuestRewardCurrencies`, `C_QuestInfoSystem.GetQuestHasShortExpirationWarning`, `C_QuestInfoSystem.GetQuestShouldToastCompletion`, `Enum.QuestCompleteSpellType` |
| [Regions](docs/api/Regions.md) | `SetShown`, `GetSourceLocation`, `GetDebugName` and `IsForbidden` on frames, textures and font strings, `C_Widget.IsWidget`, `C_Widget.IsFrameWidget`, `C_Widget.IsRenderableWidget`, `GetSourceLocation`, `AddSourceLocationExclude`, the `enableSourceLocationLookup` cvar |
| [Reputation](docs/api/Reputation.md) | `GetFactionIDByIndex`, `C_Reputation.GetFactionDataByIndex`, `C_Reputation.GetWatchedFactionData`, `C_Reputation.SetWatchedFactionByID`, `C_Reputation.GetFactionStandings`, `C_Reputation.GetLastStandingChange` |
| [ScrollingMessageFrame](docs/api/ScrollingMessageFrame.md) | `ScrollingMessageFrame:TransformMessages`, `RemoveMessagesByPredicate`, `BackFillMessage`, `AdjustMessageColors`; `AddMessage` keeps every value after `b` for them; `GetScrollOffset`, `GetMaxScrollRange`, `ScrollByAmount`, `GetNumVisibleLines`, `GetPagingScrollAmount`, `ResetAllFadeTimes`, `SetInsertMode` with `SCROLLING_MESSAGE_FRAME_INSERT_MODE_TOP` / `_BOTTOM`; `AddOnDisplayRefreshedCallback`, `SetOnScrollChangedCallback` / `GetOnScrollChangedCallback` |
| [SecureCalls](docs/api/SecureCalls.md) | `securecallfunction`, `securecallmethod`, `secureexecuterange` |
| [SoftTargeting](docs/api/SoftTargeting.md) | `C_PlayerInteractionManager.InteractUnit`, `IsTargetLoose`, `TargetToggle`, `TargetPriorityHighlightStart`, `TargetPriorityHighlightEnd`; the `softenemy`, `softfriend`, `softinteract`, `anyenemy`, `anyfriend`, `anyinteract`, `anyleftinteract` and `anytarget` unit tokens; the `SoftTarget*`, `TargetPriority*`, `TargetAutoLock`, `TargetAutoEnemy`, `TargetAutoFriend`, `TargetEnemyAttacker` and `TargetNearestUseNew` cvars; Tab targeting on the soft-target candidates; loose targets and `SoftTargetForce`; spells and attacks with no unit go to the soft units, pet actions and emotes to `anytarget`; the soft-target highlight, names, circles, icons and nameplates (`SoftTargetIcon*`, `SoftTargetNameplate*`, `SoftTargetWorldtext*`); the soft-target tooltip (`SoftTargetTooltip*`) |
| [Sound](docs/api/Sound.md) | `PlaySound`, `C_Sound.PlaySound`, `C_Sound.PlaySoundWithOptions`, `C_Sound.IsPlaying`, `C_Sound.GetSoundScaledVolume`, `C_Sound.PlayItemSound`, `C_Sound.PlayVocalErrorSound`, `C_Sound.GetRecentSoundFiles`, `MuteSoundFile`, `UnmuteSoundFile`, `Enum.ItemSoundType`, `Enum.Vocalerrorsounds` |
| [Spell](docs/api/Spell.md) | `IsPlayerSpell`, `CanDualWield`, `C_Spell.DoesSpellExist`, `C_Spell.CancelSpellByID`, `C_Spell.GetSpellInfo`, `C_Spell.GetSpellName`, `C_Spell.GetSpellSubtext`, `C_Spell.GetSpellDescription`, `C_Spell.GetSpellLink`, `C_Spell.GetSpellTexture`, `C_Spell.GetSpellPowerCost`, `C_Spell.IsSpellHarmful`, `C_Spell.IsSpellHelpful`, `C_Spell.IsSelfBuff`, `C_Spell.GetSpellCooldown`, `C_Spell.GetSpellCooldownDuration`, `C_Spell.GetTargetSpellID`, `C_Spell.TargetSpellIsEnchanting`, `GetSpellBaseCooldown`, ground spells placed at a unit (`[@player]`) or the cursor (`[@cursor]`) by `CastSpellByName`, `CastSpellByID`, `UseItemByName` and `UseInventoryItem` |
| [StatusBar](docs/api/StatusBar.md) | `StatusBar:SetReverseFill` / `GetReverseFill`, `SetFillStyle` / `GetFillStyle`, `SetColorFill`, `SetStatusBarDesaturated` / `IsStatusBarDesaturated`, `SetStatusBarDesaturation` / `GetStatusBarDesaturation`, `Enum.StatusBarFillStyle`; `SetValue` / `SetMinMaxValues` with `interpolation`, `GetInterpolatedValue`, `IsInterpolating`, `SetToTargetValue`, `Enum.StatusBarInterpolation`; `SetTimerDuration` / `GetTimerDuration`, `Enum.StatusBarTimerDirection` |
| [StringUtil](docs/api/StringUtil.md) | `C_StringUtil.CreateNumericRuleFormatter`, `Enum.NumericRuleFormatRounding`, `C_StringUtil.CreateAbbreviatedNumberFormatter`, `C_StringUtil.CreateSecondsFormatter`, `Enum.SecondsFormatterAbbreviation`, `Enum.SecondsFormatterInterval`, `Enum.SecondsFormatterIntervalWhitespace`, `C_StringUtil.EscapeDecimalNonPrintables`, `C_StringUtil.EscapeLuaFormatString`, `C_StringUtil.EscapeLuaPatterns`, `C_StringUtil.EscapeQuotedCodes`, `C_StringUtil.FloorToNearestString`, `C_StringUtil.RoundToNearestString`, `C_StringUtil.TruncateWhenZero`, `C_StringUtil.RemoveContiguousSpaces`, `C_StringUtil.WrapString`, `C_StringUtil.StripHyperlinks`, `C_StringUtil.StripTextureMarkupForLooseFiles` |
| [SwingTimer](docs/api/SwingTimer.md) | `C_SwingTimer.EnableRangeCheck`, `C_SwingTimer.IsTargetWithinSwingRange`, `Enum.PlayerSwingType` |
| [TableInspector](docs/api/TableInspector.md) | `/tinspect` (`/tableinspect`), `DisplayTableInspectorWindow`, `TableAttributeDisplay` |
| [Talent](docs/api/Talent.md) | `GetTalentSpellID`, `GetTalentIDByIndex` |
| [Textures](docs/api/Textures.md) | `Frame:CreateMaskTexture`, `Texture:AddMaskTexture`, `Texture:RemoveMaskTexture`, `Texture:GetNumMaskTextures`, `Texture:GetMaskTexture`, `Texture:SetMask`, `Texture:SetDesaturation`, `Texture:GetDesaturation`, `Texture:SetTexture`, `Texture:SetColorTexture`, `Texture:GetTextureFilePath` |
| [Time](docs/api/Time.md) | `GetServerTime`, `GetTickTime`, `C_DateAndTime.AdjustTimeByDays`, `C_DateAndTime.AdjustTimeByMinutes`, `C_DateAndTime.CompareCalendarTime`, `C_DateAndTime.GetCalendarTimeFromEpoch`, `C_DateAndTime.GetCurrentCalendarTime`, `C_DateAndTime.GetSecondsUntilDailyReset`, `C_DateAndTime.GetServerTimeLocal` |
| [Timer](docs/api/Timer.md) | `C_Timer.After`, `C_Timer.NewTimer`, `C_Timer.NewTicker`, `C_FunctionContainers.CreateCallback` |
| [Tooltip](docs/api/Tooltip.md) | `GameTooltip:HasSpell`, `GameTooltip:HasItem`, `GameTooltip:GetItem` returns the itemID, `GameTooltip:HasUnit`, `GameTooltip:HasGameObject`, `GameTooltip:GetGameObject`, `GameTooltip:SetUnitAuraByAuraInstanceID`, `GameTooltip:SetUnitBuffByAuraInstanceID`, `GameTooltip:SetUnitDebuffByAuraInstanceID`, `GameTooltip:SetItemByID`, `GameTooltip:SetInventoryItemByID`, `GameTooltip:SetItemByGUID`, `GameTooltip:AddSpellByID`, `GameTooltip:SetFrameStack` with regions, a highlight, anchors and source, `OnTooltipSetGameObject` script; `/fstack` with highlight and anchor boxes, Alt to move the highlight, `fsobj`, Shift for texture paths and Ctrl-C to copy one, Ctrl to inspect, its arguments and the `fstack_*` cvars |
| [UIColor](docs/api/UIColor.md) | `C_UIColor.GetColors` |
| [Unit](docs/api/Unit.md) | `UnitClassID`, `UnitRaceID`, `UnitRaceBase`, `UnitPosition`, `UnitDistanceSquared`, `UnitHealthMissing`, `UnitPowerMissing`, `UnitHealthPercent`, `UnitPowerPercent`, `UnitTokenFromGUID`, `UnitNameFromGUID`, `UnitCreatedBySpell`, `UnitSubName`, `UnitOwnerGUID`, `UnitCreatureID`, `UnitCreatureTypeID`, `UnitHasIncomingResurrection`, `UnitSpellTargetName`, `UnitSpellTargetClass`, `UnitShouldDisplaySpellTargetName`, `PlayerIsSpellTarget`, `notInterruptible` from `UnitCastingInfo` and `UnitChannelInfo` for every unit, `UnitGUID("player")` during addon loading, `GetPlayerInfoByGUID` for players not seen yet, `UnitThreatPercentageOfLead`, `UnitThreatLeadSituation` |
| [UnitAuras](docs/api/UnitAuras.md) | `C_UnitAuras.GetAuraDataByIndex`, `C_UnitAuras.GetBuffDataByIndex`, `C_UnitAuras.GetDebuffDataByIndex`, `C_UnitAuras.GetAuraSlots`, `C_UnitAuras.GetAuraDataBySlot`, `C_UnitAuras.UnitAuraBySlot`, `C_UnitAuras.GetUnitAuraBySpellID`, `C_UnitAuras.GetPlayerAuraBySpellID`, `C_UnitAuras.GetUnitAuras`, `C_UnitAuras.GetAuraDispelTypeColor`, `C_UnitAuras.GetAuraDataByAuraInstanceID`, `C_UnitAuras.GetUnitAuraInstanceIDs`, `C_UnitAuras.IsAuraFilteredOutByInstanceID`, `auraInstanceID` in `AuraData` |
| [VoiceChat](docs/api/VoiceChat.md) | `C_VoiceChat.GetTtsVoices`, `C_VoiceChat.GetRemoteTtsVoices`, `C_VoiceChat.SpeakText`, `C_VoiceChat.StopSpeakingText`, `Enum.VoiceTtsStatusCode`, `Constants.TTSConstants`, `C_TTSSettings` (all 19 functions), `Enum.TtsBoolSetting`, `Enum.TtsVoiceType`, the `TTSUseCharacterSettings` cvar |
| [XMLTemplates](docs/api/XMLTemplates.md) | frames and actors: `mixin`, `<KeyValues>`, `method` on `<Scripts>` handlers; frames, textures and font strings: `parentArray`, `relativeKey` on `<Anchor>`; frames: `intrinsic`, `intrinsicOrder` and `inherit` on `<Scripts>` handlers, `scale`, `registerForDrag`, `useParentLevel`, `propagateKeyboardInput`, `clipChildren`, `enableMouseClicks`, `enableMouseMotion`, `propagateMouseInput`, `propagateMouseInputMask`, `passThroughButtons`; textures: `desaturated`, `mask`, `hWrapMode`, `vWrapMode`; layers: `<MaskTexture>`, `<MaskedTextures>`; `<Color color="NAME"/>`; status bars: `reverseFill`, `fillStyle`; cooldowns: `drawSwipe`, `drawBling`, `hideCountdownNumbers`, `minimumCountdownDuration`, `rotation`, `<SwipeTexture>`, `<EdgeTexture>`, `<BlingTexture>`; model scenes: the `<ModelScene>` and `<Actor>` elements, `drawLayer`, `fogNear`, `fogFar`, `<FogColor>`, `<ViewInsets>` |
| [XMLUtil](docs/api/XMLTemplates.md#doestemplateexisttemplatename--c_xmlutildoestemplateexisttemplatename) | `DoesTemplateExist`, `C_XMLUtil.DoesTemplateExist`, `C_XMLUtil.GetTemplateInfo`, `C_XMLUtil.GetTemplates` |

</details>

<details>
<summary><b>GlueXML calls</b> — login and character-select screens</summary>

These calls are on the Lua state of the login and character-select screens,
for your own GlueXML. `C_Login` is there only. The others are also in the
world.

| Namespace | Calls |
|-----------|-------|
| [CharacterList](docs/api/CharacterList.md) | `SaveCharacterOrder` |
| [Login](docs/api/Login.md) | `C_Login.Login`, `C_Login.CachedLogin`, `C_Login.GetCachedCredentials`, `C_Login.GetLastLoginTime`, `C_Login.DeleteCachedCredentials` |
| [PlayerInfo](docs/api/PlayerInfo.md) | `C_Glue.IsOnGlueScreen` |
| [CVar](docs/api/CVar.md) | Every `C_CVar` function except `C_CVar.RegisterCVar` |
| [Lua](docs/api/Lua.md) | Every addition on the Lua page: `xpcall` with arguments, `mapvalues`, `strsplittable`, `strcmputf8i`, `table.count`, `table.create`, `C_TableUtil.FindIndexedMismatch`, the call stack heights |
| [Mixins](docs/api/Mixins.md) | `Mixin`, `CreateFromMixins` |
| [SecureCalls](docs/api/SecureCalls.md) | `securecallfunction`, `securecallmethod`, `secureexecuterange` |
| [Color](docs/api/Color.md) | Every `C_ColorUtil` function |
| [Curve](docs/api/Curve.md) | Every `C_CurveUtil` function |
| [Duration](docs/api/Duration.md) | `C_DurationUtil.CreateDuration` |
| [StringUtil](docs/api/StringUtil.md) | The `C_StringUtil` string functions, `C_StringUtil.CreateNumericRuleFormatter` |
| [Client](docs/api/Client.md) | `CopyToClipboard` |
| [Regions](docs/api/Regions.md) | `GetSourceLocation`, `AddSourceLocationExclude`, `C_Widget.IsWidget`, `C_Widget.IsFrameWidget`, `C_Widget.IsRenderableWidget` |

</details>

<details>
<summary><b>Macros and slash commands</b></summary>

Macros, `SecureCmdOptionParse` and secure state drivers read these forms.
See [Macro](docs/api/Macro.md) for details.

| Form | What it does |
|------|--------------|
| `[known:spell]` | True when you know the spell. Give a spell ID or a name, with `/` between alternatives. |
| `[resting]` | True when you are resting, in an inn or a city. |
| `[canexitvehicle]` | True when you can leave the vehicle seat you are in. |
| `[possessbar]`, `[shapeshift]`, `[overridebar]` | True when the action bar shows the abilities of a unit you control, the spells of your form, or a set of spells that replaces yours. |
| `[petbattle]`, `[extrabar]` | Never true. |
| `[@player]`, `[@cursor]` and other units on a spell that needs a place | Puts the spell on the ground there at once. See [Ground spells](docs/api/Spell.md#ground-spells-at-a-unit-or-the-cursor). |

| Command | What it does |
|---------|--------------|
| `/stopspelltarget [conditions]` | Cancels the spell that waits for you to pick a target or a place. It works in macros during combat. |
| `/petdismiss` | Dismisses your pet. It works in macros during combat. |
| `/tm [conditions] marker` (or `/targetmarker`) | Sets raid target marker `marker` (1 to 8) on your target or on `[@unit]`. `/tm 0` clears it. |
| `/randompet [conditions]` | Summons one of your companions at random. |
| `/fstack` (or `/framestack`), `/tinspect` (or `/tableinspect`) | See [Debug tools](#debug-tools). |

</details>

<details>
<summary><b>CVars</b> — new settings, set with <code>/console name value</code></summary>

Read and write them with `GetCVar` / `SetCVar` or `/console`. Click a group
name for the full rules. The AddOns tab of Interface Options has a
**WrathClassicAPI** page with all of them, and the Game tab has an
**Interact Key** page and an **Action Targeting** page for the soft-targeting
settings.

| Group | CVar | Default | What it does |
|-------|------|---------|--------------|
| [Camera](docs/api/Camera.md#field-of-view-camerafov) | `cameraFov` | `90` | The camera's field of view in degrees, from `50` to `90`. |
| [Indirect visibility](docs/api/Camera.md#indirect-visibility-cameraindirectvisibility) | `cameraIndirectVisibility` | `0` | `1` makes the camera look for a clear view around a thing between it and your character before it moves in. |
|  | `cameraIndirectOffset` | `6` | How far, in yards, the points that the camera tries are from your character. |
| [Action bars](docs/api/ActionBar.md#actionbuttonusekeydown) | `ActionButtonUseKeyDown` | `0` | `1` uses an action-bar key binding when you press the key. `0` uses it when you release the key. |
| [Cooldowns](docs/api/Cooldown.md#countdown-numbers) | `countdownForCooldowns` | `0` | `1` shows countdown numbers on the action-bar cooldowns. |
| [Nameplates](docs/api/Nameplates.md#nameplate-distance-nameplatemaxdistance) | `nameplateMaxDistance` | `41` | The farthest distance, in yards, at which a unit shows a nameplate, from `0` to `1000`. |
| [Which units](docs/api/Nameplates.md#which-units-have-nameplates) | `nameplateShowFriendlyPlayers` | `1` | `0` hides the nameplates of friendly players, and of their pets, guardians and totems. |
|  | `nameplateShowFriendlyNpcs` | `1` | `0` hides the nameplates of other friendly units. |
|  | `nameplateShowFriendlyPlayerPets` | `1` | `0` hides the nameplates of the pets of friendly players. |
|  | `nameplateShowFriendlyPlayerGuardians` | `1` | `0` hides the nameplates of the guardians of friendly players. |
|  | `nameplateShowFriendlyPlayerTotems` | `1` | `0` hides the nameplates of the totems of friendly players. |
|  | `nameplateShowEnemyMinions` | `1` | Sets `nameplateShowEnemyPets`, `nameplateShowEnemyGuardians` and `nameplateShowEnemyTotems` to its value. |
|  | `nameplateShowFriendlyPlayerMinions` | `1` | Does the same for the three friendly-player kinds. |
| [Class colours](docs/api/Nameplates.md#class-coloured-friendly-names-nameplateuseclasscolorforfriendlyplayerunitnames) | `nameplateUseClassColorForFriendlyPlayerUnitNames` | `0` | `1` shows the names of friendly players in their class colour. |
| [Stacking](docs/api/Nameplates.md#nameplate-stacking-nameplatestackingtypes) | `nameplateStackingTypes` | none | The `Enum.NamePlateStackType` bits of the nameplates that move up when they overlap another one. |
|  | `nameplateOverlapH` | `0.8` | How much of its width a nameplate takes when the game checks for overlap. |
|  | `nameplateOverlapV` | `1.1` | How much of its height a nameplate takes when the game checks for overlap. |
| [Soft interact](docs/api/SoftTargeting.md#soft-interact-softinteract--anyinteract) | `SoftTargetInteract` | `0` | `0` off, `1` gamepad, `2` keyboard and mouse, `3` always. Only `2` and `3` turn soft interact on. |
|  | `SoftTargetInteractArc` | `0` | `0`: directly in front. The object is very near, or the center line of the camera or of your character goes through it. `1`: also inside a small cone in front of the camera. `2`: anywhere on the screen. |
|  | `SoftTargetInteractRange` | `10` | The maximum distance in yards. A soft object farther away is removed. |
|  | `SoftTargetInteractRangeIsHard` | `0` | `0`: an object that you can interact with now is kept also when it is past the range. `1`: the range always applies. |
| [Soft enemy and friend](docs/api/SoftTargeting.md#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend) | `SoftTargetEnemy` | `0` | `0` off, `1` gamepad, `2` keyboard and mouse, `3` always. Only `2` and `3` turn soft enemy on. |
|  | `SoftTargetFriend` | `0` | The same values, for soft friend. |
|  | `SoftTargetEnemyArc` | `2` | Where the soft enemy can be. `0`: directly in front. `1`: also inside a small cone in front of the camera. `2`: anywhere on the screen. |
|  | `SoftTargetFriendArc` | `2` | The same, for the soft friend. |
|  | `SoftTargetEnemyRange` | `45` | The maximum distance in yards for the soft enemy. `0` turns soft enemy off. |
|  | `SoftTargetFriendRange` | `45` | The same, for the soft friend. |
|  | `SoftTargetMatchLocked` | `1` | `1` or `2`: your target is the soft target when it qualifies. `0`: the soft target is always the best candidate. |
|  | `SoftTargetWithLocked` | `1` | `0`: no soft targets while you have a target. `1`: they are picked also while you have a target. `2`: the same, and your attacked target can also be the soft enemy, and an NPC whose window is open can be the soft interact object. |
|  | `TargetPriorityCombatLock` | `1` | `1`: while you attack, an enemy that is in combat counts for more. `2`: only an enemy in combat that attacks. |
|  | `TargetPriorityCombatLockContextualRelaxation` | `1` | `1`: enemies in combat count for more only when one of them is in front of the camera. `0`: always. |
|  | `TargetPriorityPvp` | `1` | In a duel, in free-for-all PvP, or on a battleground: `1` PvP players and bosses count for more, `2` also every unit that is flagged for PvP, `3` PvP players only, `0` no unit. |
| [Loose targets](docs/api/SoftTargeting.md#loose-targets-and-softtargetforce) | `SoftTargetForce` | `1` | `1`: the soft enemy becomes your hidden target. `2`: the soft friend. `0`: off. |
|  | `TargetAutoLock` | `1` | `1`: a target that the game sets when a unit attacks you is locked. `0`: it is loose. |
| [Spells and attacks](docs/api/SoftTargeting.md#spells-and-attacks) | `TargetAutoEnemy` | `1` | `1`: your harmful spell on the soft enemy makes it your target. `0`: off. |
|  | `TargetAutoFriend` | `0` | `1`: your helpful spell on the soft friend makes it your target. `0`: off. |
|  | `TargetEnemyAttacker` | `1` | `1`: an enemy that attacks you, or starts a spell on you, becomes your target when you have none. `0`: off. |
| [Tab targeting](docs/api/SoftTargeting.md#tab-targeting-targetnearestusenew) | `TargetNearestUseNew` | `0` | `1`: Tab picks from the candidates. `0`: Tab cycles through the nearest units. |
|  | `TargetPriorityAllowAnyOnScreen` | `0` | `1`: when your target is not the best candidate, Tab can leave the combat lock. `2`: the same, and when nothing else is available, Tab can pick units out of range or behind you. `0`: off. |
|  | `TargetPriorityContinueFromManualTarget` | `1` | `1`: after a click, Tab continues from the clicked unit. `0`: Tab starts from the best candidate. |
|  | `TargetPriorityAutoTargetIgnoreWindow` | `500` | Milliseconds. A target that the game set less than this time ago is not where the cycle continues from. |
|  | `TargetPriorityPvpLock` | `0` | `1`: with `TargetPriorityPvp` `2`, in a duel, in free-for-all PvP or on a battleground, Tab from a PvP target picks only PvP units. `0`: off. |
| [Hold-to-target](docs/api/SoftTargeting.md#hold-to-target) | `TargetPriorityHoldHighlightDelay` | `300` | Milliseconds from `TargetPriorityHighlightStart(true)` until the hold starts. |
|  | `TargetPriorityHighlightHistoryMs` | `1000` | Milliseconds after a hold during which the next hold continues from your target. |
|  | `TargetPriorityCombatLockHighlight` | `0` | `1`: during a hold, when your target is an enemy in combat with you, only those enemies are picked. `0`: off. |
|  | `TargetPriorityPvpLockHighlight` | `0` | `1`: during a hold, with `TargetPriorityPvp` `2`, a PvP target picks only PvP units. `0`: off. |
| [Soft-target visuals](docs/api/SoftTargeting.md#soft-target-visuals) | `SoftTargetIconEnemy` | `0` | `1`: show an icon on `"softenemy"`. |
|  | `SoftTargetIconFriend` | `0` | `1`: show an icon on `"softfriend"`. |
|  | `SoftTargetIconInteract` | `1` | `1`: show an icon on `"softinteract"`. |
|  | `SoftTargetIconGameObject` | `0` | Has no effect. |
|  | `SoftTargetNameplateFriend` | `0` | `1`: the `"softfriend"` unit has a nameplate also when friendly nameplates are off. |
|  | `SoftTargetNameplateInteract` | `0` | `1`: the `"softinteract"` unit has a nameplate also when friendly nameplates are off. |
|  | `SoftTargetLowPriorityIcons` | `0` | `1`: also show the normal pointer on a unit that you cannot do anything with. A quest giver never gets an icon. |
|  | `SoftTargetNameplateSize` | `19` | The size of the icon on a nameplate. `0`: no icon on nameplates. |
|  | `SoftTargetWorldtextSize` | `32` | The size of the icon above a name. |
|  | `SoftTargetWorldtextNearScale` | `1` | When it is more than `1`: the icon above a name is this many times larger at `SoftTargetWorldtextNearDist` yards from the camera. It becomes smaller until `SoftTargetWorldtextFarDist` yards, where it has its usual size. |
|  | `SoftTargetWorldtextNearDist` | `4` | The distance in yards for the full `SoftTargetWorldtextNearScale`. |
|  | `SoftTargetWorldtextFarDist` | `40` | The distance in yards for the usual size. |
| [Soft-target tooltip](docs/api/SoftTargeting.md#soft-target-tooltip) | `SoftTargetTooltipInteract` | `0` | `1`: show the tooltip of `"softinteract"`. |
|  | `SoftTargetTooltipLocked` | `0` | `1`: show the tooltip of your target. |
|  | `SoftTargetTooltipEnemy` | `0` | `1`: show the tooltip of `"softenemy"`. |
|  | `SoftTargetTooltipFriend` | `0` | `1`: show the tooltip of `"softfriend"`. |
|  | `SoftTargetTooltipDurationMs` | `2000` | Milliseconds before the tooltip fades. `0`: it stays. |
| [Ground spells](docs/api/Spell.md#ground-spells-at-a-unit-or-the-cursor) | `spellClampingEnable` | `1` | `1` moves a ground spell's place back within range, or out to the spell's minimum range. |
|  | `spellClampingMinRange` | `0` | The nearest place, in yards, that moves out to the minimum range. `0` means 1.75 yards. |
| [Text to speech](docs/api/VoiceChat.md#c_ttssettings) | `TTSUseCharacterSettings` | `0` | Saved for each character. `1` makes `C_TTSSettings` use the character's settings, `0` the account's. |
|  | `TTSAccountSettings`, `TTSAccountVoices`, `TTSAccountChannels`, `TTSCharacterSettings`, `TTSCharacterVoices`, `TTSCharacterChannels`, `TTSCharacterSettingsSaved` |  | Where `C_TTSSettings` keeps its settings. Change them with `C_TTSSettings`. |
| [Numbers](docs/api/Numbers.md) | `breakUpLargeNumbers` | `0` | `1` makes `BreakUpLargeNumbers` put separators in numbers from 1000 up. |
| [Frame stack](docs/api/Tooltip.md#fstack-showhidden-showregions-showanchors) | `fstack_enabled` | `0` | `1` while the frame stack is open. Setting it opens or closes the frame stack. |
|  | `fstack_showhidden` | `0` | `1` lists hidden frames. |
|  | `fstack_showregions` | `1` | `1` lists textures and font strings. |
|  | `fstack_showanchors` | `1` | `1` shows the anchor boxes. |
|  | `fstack_showhighlight` | `1` | `1` shows the highlight box and the anchor boxes. |
| [Source locations](docs/api/Regions.md#regiongetsourcelocation) | `enableSourceLocationLookup` | `1` | `0` makes `GetSourceLocation` give `UnknownFile` for the file. |
| [Taskbar flash](docs/api/Client.md#flashclienticonbriefly) | `EnableBlinkApplicationIcon` | `1` | `0` stops `FlashClientIcon` from flashing the taskbar button. |
| [Character select](docs/api/CharacterList.md) | `lastCharacterGuid` | none | The GUID of the character you selected last. Character select selects it again, also after the list is reordered. |

</details>

<details>
<summary><b>Console commands</b> — developer console (<code>-console</code>)</summary>

Commands for the developer console (the `~` console, when you start the game
with `-console`). They are available on the login screen, so you can run them
before you enter the world. Each one writes Blizzard data from the game's
archives to disk, under the game folder, and prints a `wrote N file(s)` line.
See [Console](docs/api/Console.md) for details.

| Command | What it does |
|---------|--------------|
| `ExportInterfaceFiles code` | Writes the Blizzard UI source (`.lua`, `.xml`, `.toc`, `.xsd`) to `BlizzardInterfaceCode\` |
| `ExportInterfaceFiles art` | Writes the Blizzard UI textures (`.blp`, `.tga`) to `BlizzardInterfaceArt\` |
| `ExportDBCFiles` | Writes every client DBC table (`.dbc`) to `DBFilesClient\` |

</details>

<details>
<summary><b>Events</b> — new events fired to addons</summary>

| Event | Payload | When it fires |
|-------|---------|---------------|
| `ACTION_RANGE_CHECK_UPDATE` | `slot, isInRange, checksRange` | When a slot with `C_ActionBar.EnableActionRangeCheck` on goes in or out of range of its target, and once after each enable |
| `ACTION_USABLE_CHANGED` | `changes` | When the game refreshes which actions you can use and some changed, just before `ACTIONBAR_UPDATE_USABLE`. `changes` lists `{ slot, usable, noMana }` |
| `ADDONS_UNLOADING` | `closingClient` | When the interface unloads (a `/reload`, a logout, a lost connection or the game closing), right before `PLAYER_LOGOUT` and before the SavedVariables are saved. `closingClient` is `true` when the game closes |
| `BAG_NEW_ITEMS_UPDATED` | *(none)* | Each time a bag item gets the new flag that `C_NewItems.IsNewItem` reads, also when it has the flag already |
| `BAG_SLOT_FLAGS_UPDATED` | `slot` | When `C_Container.SetBagSlotFlag` changes an equipped bag's flags. `slot` is its `bagIndex` (1 to 4) |
| `BAG_UPDATE_DELAYED` | *(none)* | Once at the end of a frame in which one or more `BAG_UPDATE` events fired. Register for this event instead of `BAG_UPDATE` and rescan bags once per frame. During a loading screen, the event holds; the first in-world frame fires it once for the settled inventory |
| `BANK_BAG_SLOT_FLAGS_UPDATED` | `slot` | When `C_Container.SetBagSlotFlag` changes a bank bag's flags. `slot` is the bank bag's number (1 to 7) |
| `COMBO_TARGET_CHANGED` | *(none)* | When your combo points move to a different unit |
| `CURSOR_CHANGED` | `isDefault, newCursorType, oldCursorType, oldCursorVirtualID` | When the type of what the cursor holds changes. The types are `Enum.UICursorType` values |
| `ENCHANT_SPELL_SELECTED` | *(none)* | When an enchant, oil, stone or poison you use starts to wait for you to choose the item |
| `FACTION_STANDING_CHANGED` | `factionID, newStanding, repGained` | Once per reputation change, after the "+N reputation" message. `repGained` is the signed delta. Does not fire for the initial faction sync at login |
| `FRAMESTACK_VISIBILITY_UPDATED` | *(none)* | At the start of the next frame after one or more `fstack_*` cvars change |
| `GET_ITEM_INFO_RECEIVED` | `itemID, success` | When item data loads that a lookup (`GetItemInfo`, the `C_Item.Get*ByID` getters) found missing from the cache |
| `GLOBAL_MOUSE_DOWN` / `GLOBAL_MOUSE_UP` | `button` | When you press or release a mouse button: on a frame, on the world, or while you turn the camera. `button` is the name `OnClick` gets. `DOWN` fires before the frame's `OnMouseDown`, `UP` after its `OnMouseUp` |
| `GROUP_JOINED` / `GROUP_FORMED` / `GROUP_LEFT` | `category` | When you join (`JOINED`, then `FORMED`) or leave a group. `category` is `LE_PARTY_CATEGORY_HOME` for your own group or `LE_PARTY_CATEGORY_INSTANCE` for a battleground or arena group |
| `GROUP_ROSTER_UPDATE` | *(none)* | Once at the end of a frame in which your group changed: members, leader, loot method, raid subgroups, or joining or leaving a group |
| `HEARTHSTONE_BOUND` | *(none)* | Each time you bind your hearthstone, including a rebind at the same inn. `GetBindLocation()` already returns the new location |
| `INCOMING_RESURRECT_CHANGED` | `unitTarget` | When a resurrection cast at a unit starts or stops, once for each token that names the unit. `UnitHasIncomingResurrection` returns the new value |
| `INSPECT_READY` | `inspecteeGUID` | When the talents and equipped items of the player that `NotifyInspect` asked for arrive, after `INSPECT_TALENT_READY` |
| `INVENTORY_SEARCH_UPDATE` | *(none)* | When `C_Container.SetItemSearch` changes the bag search |
| `ITEM_DATA_LOAD_RESULT`  | `itemID, success` | When item data requested with `C_Item.RequestLoadItemData(ByID)` is available — immediately if already cached. An item asked for both ways fires both events |
| `LEARNED_SPELL_IN_SKILL_LINE` | `spellID, skillLineIndex, isGuildPerkSpell` | When you learn a spell that goes into your spellbook, right after `LEARNED_SPELL_IN_TAB` |
| `LOOT_HISTORY_AUTO_SHOW` | `rollID, isMasterLoot` | When a roll starts on an item that binds when picked up |
| `LOOT_HISTORY_FULL_UPDATE` | *(none)* | When an item is added to the loot history, or old items are removed. Every index can be different |
| `LOOT_HISTORY_ROLL_CHANGED` | `historyIndex, playerIndex` | When a player in the loot history selects need, greed, disenchant or pass, or rolls the dice |
| `LOOT_HISTORY_ROLL_COMPLETE` | *(none)* | When an item in the loot history has a winner, or all players passed |
| `LOSS_OF_CONTROL_ADDED` | `unitTarget, effectIndex` | When a loss-of-control effect on you starts, or its timer is extended. `effectIndex` is the effect's index for `C_LossOfControl.GetActiveLossOfControlData` |
| `LOSS_OF_CONTROL_UPDATE` | `unitTarget` | Once in each frame in which a loss-of-control effect on you started, changed or ended |
| `NAME_PLATE_CREATED` | `namePlateFrame` | The first time a nameplate frame is shown |
| `NAME_PLATE_UNIT_ADDED` / `NAME_PLATE_UNIT_REMOVED` | `unitToken` | When a unit gets or loses a nameplate. `unitToken` is its `nameplateN` token |
| `PLAYER_AVG_ITEM_LEVEL_UPDATE` | *(none)* | When the values `GetAverageItemLevel` returns change: you change your gear, can use other items, or the data of an item loads. At most once per frame |
| `PLAYER_ENTERING_WORLD` | `isInitialLogin, isReloadingUi` | Has a payload: `isInitialLogin` is `true` on a login from character select, `isReloadingUi` is `true` after a `/reload`, and both are `false` after any other loading screen |
| `PLAYER_IN_COMBAT_CHANGED` | `inCombat` | When you enter combat (right after `PLAYER_REGEN_DISABLED`) or leave it (right before `PLAYER_REGEN_ENABLED`) |
| `PLAYER_INTERACTION_MANAGER_FRAME_SHOW` / `PLAYER_INTERACTION_MANAGER_FRAME_HIDE` | `type` | When the window of an NPC, a player or an object opens or closes, right after its own open or close event. `type` is an `Enum.PlayerInteractionType` value |
| `PLAYER_LEVEL_CHANGED` | `oldLevel, newLevel, real` | When your level changes, after `PLAYER_LEVEL_UP`. `real` is always `true` |
| `PLAYER_MOUNT_DISPLAY_CHANGED` | *(none)* | When you mount, dismount or change to a different mount |
| `PLAYER_SOFT_ENEMY_CHANGED` / `PLAYER_SOFT_FRIEND_CHANGED` | *(none)* | When the `softenemy` / `softfriend` unit changes to a different unit, or to nothing |
| `PLAYER_SOFT_INTERACT_CHANGED` | `oldTarget, newTarget` | When the `softinteract` object changes, and when you become able or unable to interact with it from where you stand (then both GUIDs are the same) |
| `PLAYER_SOFT_TARGET_INTERACTION` | *(none)* | When `C_PlayerInteractionManager.InteractUnit` uses a `soft…` or `any…` token, for example from the Interact Key |
| `PLAYER_SWING` | `swingDuration, swingType` | Each time one of your main-hand, off-hand or ranged attack timers resets. `swingDuration` is the seconds until that timer's next attack |
| `PLAYER_SWING_RANGE_UPDATE` | `swingType, isInRange, checksRange` | When your target moves into or out of range for a swing type turned on with `C_SwingTimer.EnableRangeCheck` |
| `PVP_TIMER_UPDATE` | `unitTarget` | When a player's PvP timer starts or runs out, once for each token that names the player, and for you when you log in |
| `QUEST_ACCEPTED` | `questIndex, questID` | Has the questID after the quest log index: when you accept a quest, already in the log at `questIndex` |
| `QUEST_DATA_LOAD_RESULT` | `questID, success` | The engine has just filled the quest static-info cache for an **explicit** `C_QuestLog.RequestLoadQuestByID` call |
| `QUEST_REMOVED` | `questID` | When a quest leaves the quest log for any reason — turned in, abandoned, or auto-failed |
| `QUEST_TURNED_IN` | `questID, xpReward, moneyReward` | When the server confirms a quest turn-in. `xpReward` / `moneyReward` are the amounts actually granted, with the server's XP/money rates applied (copper for money; `xpReward` is 0 at max level) |
| `QUEST_WATCH_LIST_CHANGED` | `questID, added` | When `AddQuestWatch` adds a quest to the watch list or `RemoveQuestWatch` takes one off |
| `SOUNDKIT_FINISHED` | `soundHandle` | When a sound played with `runFinishCallback` set to `true` ends |
| `SUPER_TRACKED_QUEST_CHANGED` | `superTrackedQuestID` | When `SetSuperTrackedQuestID` changes the super-tracked quest |
| `UI_SCALE_CHANGED` | *(none)* | Each time the interface scale is applied to `UIParent`: a `uiScale` or `useUiScale` change or a new window size, and once before `PLAYER_LOGIN` |
| `UNIT_AURA_DELTA` | `unitTarget, updateInfo` | At most once per frame when a unit's auras change, once for each token that names the unit. `updateInfo` lists the auras added, changed and removed |
| `UNIT_CONNECTION` | `unitTarget, isConnected` | When a party or raid member goes offline or comes back online, once for each token that names the member |
| `UNIT_MAXPOWER` | `unitTarget, powerType` | When a unit's maximum power of any type changes, once for each token that names the unit |
| `UNIT_POWER_UPDATE` / `UNIT_POWER_FREQUENT` | `unitTarget, powerType` | When a unit's power of any type changes, once for each token that names the unit. `powerType` is a token such as `"MANA"` or `"RUNIC_POWER"` |
| `UNIT_TARGETABLE_CHANGED` | `unitTarget` | When a unit becomes selectable or stops being selectable, once per frame for each token that names the unit |
| `UPDATE_OVERRIDE_ACTIONBAR` / `UPDATE_EXTRA_ACTIONBAR` | *(none)* | Once at the end of a frame in which the spell set that replaces your bar changed |
| `UPDATE_POSSESS_BAR` | *(none)* | When you start or stop possessing a unit |
| `UPDATE_SPELL_TARGET_ITEM_CONTEXT` | *(none)* | When a spell that waited for you to choose a target stops waiting: you chose it, you cancelled, or it failed |
| `UPDATE_VEHICLE_ACTIONBAR` | *(none)* | Each time the vehicle and possess bar is updated |
| `VOICE_CHAT_TTS_PLAYBACK_BOOKMARK` | `utteranceID, bookmarkName` | When the speech reaches a `<bookmark>` tag |
| `VOICE_CHAT_TTS_PLAYBACK_FAILED` | `utteranceID, status` | When the speech cannot play |
| `VOICE_CHAT_TTS_PLAYBACK_STARTED` / `VOICE_CHAT_TTS_PLAYBACK_FINISHED` | `utteranceID` | When the speech starts to play, and when it has played to its end |
| `VOICE_CHAT_TTS_SPEAK_TEXT_UPDATE` | `status, utteranceID` | At once after `C_VoiceChat.SpeakText`, with `status` `Enum.VoiceTtsStatusCode.InputTextEnqueued` |
| `VOICE_CHAT_TTS_VOICES_UPDATE` | *(none)* | When the installed text-to-speech voices change |
| `WEAPON_SLOT_CHANGED` | *(none)* | When the item in the main hand, off hand or ranged slot changes, at most once a frame. Relic changes don't fire it |

</details>

<details>
<summary><b>Globals and enums</b></summary>

| Group | Constants |
|-------|-----------|
| Version | `WRATH_CLASSIC_API_VERSION` |
| [Namespace](docs/api/Globals.md#wrathclassicapi) | `WrathClassicAPI`, which holds every added function under its own name |
| [Expansion](docs/api/Globals.md#le_expansion_) | `LE_EXPANSION_LEVEL_CURRENT`, `LE_EXPANSION_LEVEL_PREVIOUS`, `LE_EXPANSION_CLASSIC` … `LE_EXPANSION_MIDNIGHT` |
| [Group](docs/api/Globals.md#le_party_category_) | `LE_PARTY_CATEGORY_HOME`, `LE_PARTY_CATEGORY_INSTANCE` |
| [ScrollingMessageFrame](docs/api/ScrollingMessageFrame.md#smfsetinsertmodemode) | `SCROLLING_MESSAGE_FRAME_INSERT_MODE_TOP`, `SCROLLING_MESSAGE_FRAME_INSERT_MODE_BOTTOM` |
| `Enum` | `Enum.BagIndex`, `Enum.Base64Variant`, `Enum.CompressionLevel`, `Enum.CompressionMethod`, `Enum.DurationTimeModifier`, `Enum.GossipOptionRecFlags`, `Enum.GossipOptionStatus`, `Enum.ItemSoundType`, `Enum.ItemTryOnReason`, `Enum.LuaCurveType`, `Enum.ModelBlendOperation`, `Enum.ModelLightType`, `Enum.ModelSceneSetting`, `Enum.ModelSceneType`, `Enum.NamePlateStackType`, `Enum.NumericRuleFormatRounding`, `Enum.PlayerInteractionType`, `Enum.PlayerSwingType`, `Enum.QuestCompleteSpellType`, `Enum.QuestFrequency`, `Enum.QuestTag`, `Enum.SecondsFormatterAbbreviation`, `Enum.SecondsFormatterInterval`, `Enum.SecondsFormatterIntervalWhitespace`, `Enum.StatusBarFillStyle`, `Enum.StatusBarInterpolation`, `Enum.StatusBarTimerDirection`, `Enum.TtsBoolSetting`, `Enum.TtsVoiceType`, `Enum.UICursorType`, `Enum.UIModelSceneActorFlag`, `Enum.UIModelSceneFlags`, `Enum.Vocalerrorsounds`, `Enum.VoiceTtsStatusCode` |
| `Constants` | `Constants.EncodingLimits`, `Constants.LossOfControlConsts`, `Constants.SpellBookSpellIDs`, `Constants.TTSConstants`, `Constants.Transmog` |

Each `Enum` and `Constants` table is described on the page of the calls that
use it.

</details>

<details>
<summary><b>Unit tokens</b> — <code>nameplateN</code>, <code>softenemy</code>, <code>softfriend</code>, <code>softinteract</code>, <code>anyenemy</code>, <code>anyfriend</code>, <code>anyinteract</code></summary>

| Token | Names |
|-------|-------|
| `nameplate1` … `nameplateN` | The unit of a nameplate. It works with every `UnitX` function, and unit events fire for it. See [`nameplateN` unit tokens](docs/api/Nameplates.md#nameplaten-unit-tokens). |
| `softenemy` / `softfriend` | The best enemy and the best friendly unit in front of you. See [Soft enemy and soft friend](docs/api/SoftTargeting.md#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend). |
| `softinteract` | The best object or NPC to interact with in front of you. See [Soft interact](docs/api/SoftTargeting.md#soft-interact-softinteract--anyinteract). |
| `anyenemy` / `anyfriend` / `anyinteract` / `anyleftinteract` | Your target when you chose it and it qualifies, otherwise the soft unit. |

</details>

## Installation

Download the prebuilt `WrathClassicAPI.dll` from the
[latest release](https://github.com/brues-code/WrathClassicAPI/releases/latest)
(or [build it yourself](#building)). It's loaded with
[LichLoader](https://github.com/brues-code/LichLoader):

1. Install LichLoader if it isn't already.
2. Copy `WrathClassicAPI.dll` into your game folder, or into a `dll\` folder
   next to `Wow.exe`.
3. Add its path to `lichloader.txt`, for example `dll\WrathClassicAPI.dll`.
4. Start the game with `LichLoader.exe`.

This needs a LichLoader release that loads DLLs from `LichCore.dll`.

For [WarcraftXL](https://warcraftxl.github.io/), use the
[wxl-wrathclassicapi](https://github.com/brues-code/wxl-wrathclassicapi)
extension instead. It has the same API.

The `!!!WrathClassicAPI` addon is *inside* the DLL. You do not download or
install it. The `src/embed/` folder in this repository is source code for the
DLL. Do not copy it into your game.

## Bundled addon: !!!WrathClassicAPI

The Lua-side companion library lives in
[`src/embed/!!!WrathClassicAPI/`](src/embed/!!!WrathClassicAPI/). It holds
backports of the modern Blizzard helpers that are not engine functions but
that addon code still expects to find as globals:
`EventRegistry` and `CallbackRegistryMixin`, `CVarCallbackRegistry` and
`CreateCVarAccessor` (`CvarUtil`), `ColorMixin` and `CreateColor`, `Item`,
`ItemLocation` and `ItemUtil`, `ContinuableContainer`, `TableUtil`,
`MathUtil`, `EnumUtil`, `EventUtil`, `FunctionUtil`, `LinkUtil`, `PlayerUtil`,
`EquipmentManager`, the object pools (`CreateFramePool` and the others),
`Vector2D`, `Vector3D`, `Rectangle` and the splines, `KeyCommand`,
`StringToBoolean`, `CreateAndInitFromMixin`, `CreateSecureMixinCopy`,
`CanAccessObject`, `GetTextureInfo` and `TextureInfoGeneratorMixin`,
`SOUNDKIT`, the `CooldownFrame_*` helpers, timed callbacks, frame watching,
and global aliases of `C_ActionBar` and `C_Item` functions such as
`HasBonusActionBar` and `GetItemInfoInstant`.

It also holds the `/stopspelltarget`, `/petdismiss`, `/tm` and `/randompet`
commands, the frame stack and table inspector windows, the model-scene
templates, the `EventFrame`, `EventButton`, `EventEditBox` and
`EventScrollFrame` frame types, and the WrathClassicAPI settings page.

**You don't have to install the addon.** The DLL contains it and registers
it at login, so the library is always there when the DLL is loaded. It
loads before all other addons, as Blizzard-secure code, so its functions do
not taint protected code. It does not show in the AddOns list, and you
cannot disable it.

For development, you can put a copy of the addon folder in
`Interface\AddOns\`. The game uses that copy when its `## Version:` is
newer, and a local `DEV` build always uses it. An empty
`.wrathclassicapi-dev` file in the folder also makes the game use it. Release
DLLs write their git tag into the embedded `## Version:`.

## Debug tools

| Command | Purpose |
|---------|---------|
| `/fstack [showHidden [showRegions [showAnchors]]]` (or `/framestack`) | Shows a tooltip with the frames and regions under the cursor. The highlighted one gets a box, with its anchors and the file and line that made it. Alt moves the highlight, Shift shows the textures with their file paths, Ctrl-C copies a path, and Ctrl opens the table inspector on the highlighted frame. See [`/fstack`](docs/api/Tooltip.md#fstack-showhidden-showregions-showanchors). |
| `/tinspect [expression]` (or `/tableinspect`) | Opens a table inspector on the table that `expression` gives. With no table, it opens on the frame under the cursor. See [`/tinspect`](docs/api/TableInspector.md#tinspect-expression). |

## Building

Requires CMake (3.10+) and an MSVC toolchain that can target 32-bit Windows.
`Wow.exe` is x86, so the DLL must be built as Win32; an x64 build will not
load.

```powershell
git submodule update --init --recursive   # fetches MinHook
cmake -B build -A Win32
cmake --build build --config Release
```

The output is `build/Release/WrathClassicAPI.dll`.

To stamp a version into `WRATH_CLASSIC_API_VERSION`, pass
`-DWRATHCLASSICAPI_TAG=vX.Y.Z` at configure time; the value exposed to Lua
will be `X*10000 + Y*100 + Z`.

## License

GPL v3 or later. See the headers in `src/` for the full notice.

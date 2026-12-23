# WrathClassicAPI

A small DLL for World of Warcraft 3.3.5a (Wrath of the Lich King /
ChromieCraft) that adds a handful of modern Lua API calls Blizzard
introduced after WotLK shipped — primarily to backport addons written
against later API versions (4.x / 5.x / 8.x+) where these calls exist.

The DLL hooks the FrameScript engine after WoW boots and registers its
extensions through the same in-engine mechanisms the engine itself
uses for Lua functions and events. No companion addon required.

This is the WotLK 3.3.5a sibling of [ClassicAPI][classicapi] (1.12).
Mirrors its module pattern and conventions; only the engine offsets
and the Lua-state ABI differ (3.3.5 moved Lua to 5.1 and the C
function ABI to `__cdecl`).

[classicapi]: https://github.com/brues-code/ClassicAPI

## Status

Verified in-game on ChromieCraft 3.3.5a. Currently adding various functions and events as I think of them.

## What's added

Per-function reference with shape, semantics, and edge cases is in
[`docs/api`](docs/api/README.md). This section is a flat catalogue.

### Lua calls

| Namespace | Calls |
|-----------|-------|
| Action Bar | `C_ActionBar.EnableActionRangeCheck`, `C_ActionBar.HasAction`, `C_ActionBar.GetActionCooldown`, `C_ActionBar.GetActionCooldownDuration`, `C_ActionBar.GetActionTexture`, `C_ActionBar.GetActionText`, `C_ActionBar.UsesActionText`, `C_ActionBar.GetSpell`, `C_ActionBar.IsItemAction`, `C_ActionBar.GetItemActionOnEquipSpellID`, `C_ActionBar.GetActionUseCount`, `C_ActionBar.GetActionDisplayCount`, `C_ActionBar.GetActionCharges`, `C_ActionBar.GetActionChargeDuration`, `C_ActionBar.IsUsableAction`, `C_ActionBar.IsActionInRange`, `C_ActionBar.HasRangeRequirements`, `C_ActionBar.IsCurrentAction`, `C_ActionBar.IsAutoRepeatAction`, `C_ActionBar.IsAttackAction`, `C_ActionBar.IsEquippedAction`, `C_ActionBar.IsConsumableAction`, `C_ActionBar.IsStackableAction`, `C_ActionBar.GetActionAutocast`, `C_ActionBar.IsHelpfulAction`, `C_ActionBar.IsHarmfulAction`, `C_ActionBar.GetActionBarPage`, `C_ActionBar.SetActionBarPage`, `C_ActionBar.GetBonusBarOffset`, `C_ActionBar.HasBonusActionBar`, `C_ActionBar.IsPossessBarVisible`, `C_ActionBar.GetBonusBarIndex`, `C_ActionBar.GetVehicleBarIndex`, `C_ActionBar.GetTempShapeshiftBarIndex`, `C_ActionBar.GetOverrideBarIndex`, `C_ActionBar.GetMultiCastBarIndex`, `C_ActionBar.GetExtraBarIndex`, `C_ActionBar.HasVehicleActionBar`, `C_ActionBar.HasTempShapeshiftActionBar`, `C_ActionBar.HasOverrideActionBar`, `C_ActionBar.HasExtraActionBar`, `C_ActionBar.GetOverrideBarSkin`, `C_ActionBar.ShouldOverrideBarShowHealthBar`, `C_ActionBar.ShouldOverrideBarShowManaBar`, `C_ActionBar.FindSpellActionButtons`, `C_ActionBar.HasSpellActionButtons`, `C_ActionBar.IsOnBarOrSpecialBar`, `C_ActionBar.GetPetActionPetBarIndices`, `C_ActionBar.HasPetActionPetBarIndices`, `C_ActionBar.FindPetActionButtons`, `C_ActionBar.HasPetActionButtons`, `C_ActionBar.IsAutoCastPetAction`, `C_ActionBar.IsEnabledAutoCastPetAction`, `C_ActionBar.ToggleAutoCastPetAction`, `C_ActionBar.IsEquippedGearOutfitAction`, and the globals `IsItemAction`, `GetActionCharges`, `GetBonusBarIndex`, `GetExtraBarIndex`, `GetMultiCastBarIndex`, `GetOverrideBarIndex`, `GetOverrideBarSkin`, `GetTempShapeshiftBarIndex`, `GetVehicleBarIndex`, `HasBonusActionBar`, `HasExtraActionBar`, `HasOverrideActionBar`, `HasTempShapeshiftActionBar`, `HasVehicleActionBar`; the `ActionButtonUseKeyDown` cvar |
| AddOns    | `C_AddOns.GetAddOnLocalTable`, `C_AddOns.IsAddOnLoaded`, `C_AddOns.GetAddOnOptionalDependencies` |
| Buttons   | `Button:SetEnabled` (buttons and check buttons) |
| Camera    | the `cameraFov`, `cameraIndirectVisibility` and `cameraIndirectOffset` cvars |
| Character List | `SaveCharacterOrder` |
| Chat Bubbles | `C_ChatBubbles.GetAllChatBubbles` |
| Client    | `CopyToClipboard`, `FlashClientIcon`, `IsKeyDown`, the `EnableBlinkApplicationIcon` cvar; copy and paste keep every character |
| Color     | `C_ColorUtil.ConvertRGBToHSV`, `C_ColorUtil.ConvertHSVToRGB`, `C_ColorUtil.ConvertHSVToHSL`, `C_ColorUtil.ConvertHSLToHSV`, `C_ColorUtil.ConvertHSLToRGB`, `C_ColorUtil.GenerateTextColorCode`, `C_ColorUtil.WrapTextInColor`, `C_ColorUtil.WrapTextInColorCode` |
| Combat Log | `C_CombatLog.GetCurrentEventInfo`, `CombatLogGetCurrentEventInfo` |
| Container | `C_Container.GetContainerNumSlots`, `C_Container.GetContainerItemInfo`, `C_Container.GetContainerItemID`, `C_Container.HasContainerItem`, `C_Container.GetContainerItemLink`, `C_Container.GetContainerItemDurability`, `C_Container.GetContainerItemGems`, `C_Container.GetContainerItemQuestInfo`, `C_Container.GetContainerItemCooldown`, `C_Container.GetItemCooldown`, `C_Container.GetContainerNumFreeSlots`, `C_Container.GetContainerFreeSlots`, `C_Container.ContainerIDToInventoryID`, `C_Container.GetBagName`, `C_Container.GetContainerItemPurchaseInfo`, `C_Container.GetContainerItemPurchaseItem`, `C_Container.GetContainerItemPurchaseCurrency`, `C_Container.ContainerRefundItemPurchase`, `C_Container.PickupContainerItem`, `C_Container.SplitContainerItem`, `C_Container.UseContainerItem`, `C_Container.SocketContainerItem`, `C_Container.ShowContainerSellCursor`, `C_Container.SetBagPortraitTexture`, `C_Container.SetItemSearch`, `C_Container.IsContainerFiltered`, `C_Container.SwapItems`, `C_Container.MoveItem`, `C_Container.GetContainerItemRepairCost`, `C_Container.CalculateTotalNumberOfFreeBagSlots`, `Enum.BagIndex`, `NUM_TOTAL_BAG_FRAMES`, `ContainerFrame_GetContainerNumSlots` |
| Cooldown  | `Cooldown` frame methods (`SetCooldownDuration`, `SetCooldownFromExpirationTime`, `Clear`, `Pause`/`Resume`, `GetCooldownTimes`, swipe, edge and bling textures and colours, `SetRotation`, countdown numbers and formatters), `OnCooldownDone` script, `CooldownFrame_Set`, `CooldownFrame_Clear`, `CooldownFrame_SetDisplayAsPercentage` |
| Curve     | `C_CurveUtil.CreateCurve`, `C_CurveUtil.CreateColorCurve` (curve objects), `C_CurveUtil.EvaluateColorFromBoolean`, `C_CurveUtil.EvaluateColorValueFromBoolean`, `C_CurveUtil.EvaluateGameCurve`, `Enum.LuaCurveType` |
| CVar      | `C_CVar.GetCVar`, `C_CVar.SetCVar`, `C_CVar.GetCVarDefault`, `C_CVar.RegisterCVar`, `C_CVar.GetCVarBool`, `C_CVar.GetCVarInfo`, `C_CVar.DoesCVarExist`, `C_CVar.AreCVarsLoaded`, `C_CVar.GetCVarBitfield`, `C_CVar.SetCVarBitfield`, `C_CVar.SetTempCVar`, `C_CVar.RemoveTempCVar`, `CVAR_UPDATE` on every cvar change, `CVarCallbackRegistry`, `CreateCVarAccessor` / `CVarAccessorMixin`, `SetCVarToDefault`, `GetCVarNumberOrDefault`, `GetCVarBitfield`, `SetCVarBitfield`, `GetCVarTable`, `SetCVarTable`, `GetCVarTableValue`, `SetCVarTableValue` |
| Duration  | `C_DurationUtil.CreateDuration` (duration objects, with `Evaluate*` through curves), `Enum.DurationTimeModifier`, `UnitCastingDuration`, `UnitChannelDuration` |
| Encoding  | `C_EncodingUtil.EncodeHex`, `C_EncodingUtil.DecodeHex`, `C_EncodingUtil.EncodeBase64`, `C_EncodingUtil.DecodeBase64`, `C_EncodingUtil.CompressString`, `C_EncodingUtil.DecompressString`, `C_EncodingUtil.SerializeJSON`, `C_EncodingUtil.DeserializeJSON`, `C_EncodingUtil.SerializeCBOR`, `C_EncodingUtil.DeserializeCBOR`, `Enum.Base64Variant`, `Enum.CompressionMethod`, `Enum.CompressionLevel`, `Constants.EncodingLimits` |
| Events    | `C_EventUtils.IsEventValid`, `Frame:RegisterUnitEvent`, `Frame:IsEventRegistered` |
| Expansion | `GetClassicExpansionLevel`, `ClassicExpansionAtLeast`, `ClassicExpansionAtMost` |
| Font Strings | `FontString:GetUnboundedStringWidth`, `FontString:GetLineHeight`, `FontString:GetNumLines`, `FontString:GetWrappedWidth`, `FontString:IsTruncated`, `FontString:SetTextToFit`, `FontString:SetMaxLines`, `FontString:GetMaxLines` |
| Frames    | `Frame:SetPropagateKeyboardInput`, `Frame:GetPropagateKeyboardInput`, `Frame:SetClipsChildren`, `Frame:DoesClipChildren`, `Frame:SetMouseClickEnabled`, `Frame:SetMouseMotionEnabled`, `Frame:EnableMouseMotion`, `Frame:IsMouseClickEnabled`, `Frame:IsMouseMotionEnabled`, `Frame:SetPropagateMouseClicks`, `Frame:CanPropagateMouseClicks`, `Frame:SetPassThroughButtons`, `Frame:SetPropagateMouseMotion`, `Frame:CanPropagateMouseMotion`, `Frame:IsMouseMotionFocus`, `GetMouseFoci` |
| Friend List | `C_FriendList.GetNumFriends`, `C_FriendList.GetNumOnlineFriends`, `C_FriendList.GetFriendInfo`, `C_FriendList.GetFriendInfoByIndex`, `C_FriendList.SetFriendNotes`, `C_FriendList.SetFriendNotesByIndex`, `C_FriendList.IsFriend`, `C_FriendList.IsIgnored`, `C_FriendList.IsIgnoredByGuid` |
| Glyphs    | `C_GlyphInfo.GetGlyphInfoByID`, `C_GlyphInfo.GetGlyphLink`, `GetPendingGlyphInfo`; `GetGlyphSocketInfo` returns the glyphID |
| Gossip    | `C_GossipInfo.GetText`, `C_GossipInfo.GetOptions`, `C_GossipInfo.GetAvailableQuests`, `C_GossipInfo.GetActiveQuests`, `C_GossipInfo.GetNumOptions`, `C_GossipInfo.GetNumAvailableQuests`, `C_GossipInfo.GetNumActiveQuests`, `C_GossipInfo.SelectOption`, `C_GossipInfo.SelectOptionByIndex`, `C_GossipInfo.SelectAvailableQuest`, `C_GossipInfo.SelectActiveQuest`, `C_GossipInfo.CloseGossip` |
| Group     | `IsInGroup`, `IsInRaid` |
| Item      | `C_Item.ActionBindsItem`, `C_Item.BindEnchant`, `C_Item.CanBeRefunded`, `C_Item.ConfirmBindOnUse`, `C_Item.ConfirmNoRefundOnUse`, `C_Item.ConfirmOnUse`, `C_Item.DoesItemExist`, `C_Item.DoesItemExistByID`, `C_Item.DropItemOnUnit`, `C_Item.EndBoundTradeable`, `C_Item.EndRefund`, `C_Item.EquipItemByName`, `C_Item.GetCurrentItemLevel`, `C_Item.GetDetailedItemLevelInfo`, `C_Item.GetItemClassInfo`, `C_Item.GetItemCount`, `C_Item.GetItemFamily`, `C_Item.GetItemGem`, `C_Item.GetItemGemID`, `C_Item.GetItemGUID`, `C_Item.GetItemIcon`, `C_Item.GetItemIconByID`, `C_Item.GetItemID`, `C_Item.GetItemIDForItemInfo`, `C_Item.GetItemInfo`, `C_Item.GetItemInfoInstant`, `C_Item.GetItemInventorySlotInfo`, `C_Item.GetItemInventorySlotKey`, `C_Item.GetItemInventoryType`, `C_Item.GetItemInventoryTypeByID`, `C_Item.GetItemLink`, `C_Item.GetItemLocation`, `C_Item.GetItemMaxStackSize`, `C_Item.GetItemMaxStackSizeByID`, `C_Item.GetItemName`, `C_Item.GetItemNameByID`, `C_Item.GetItemNumAddedSockets`, `C_Item.GetItemNumSockets`, `C_Item.GetItemQuality`, `C_Item.GetItemQualityByID`, `C_Item.GetItemQualityColor`, `C_Item.GetItemSetInfo`, `C_Item.GetItemSpell`, `C_Item.GetItemSubClassInfo`, `C_Item.GetItemUniqueness`, `C_Item.GetItemUniquenessByID`, `C_Item.GetStackCount`, `C_Item.IsBound`, `C_Item.IsConsumableItem`, `C_Item.IsCurrentItem`, `C_Item.IsDressableItem`, `C_Item.IsEquippableItem`, `C_Item.IsEquippedItem`, `C_Item.IsEquippedItemType`, `C_Item.IsHarmfulItem`, `C_Item.IsHelpfulItem`, `C_Item.IsItemDataCached`, `C_Item.IsItemDataCachedByID`, `C_Item.IsItemInRange`, `C_Item.IsLocked`, `C_Item.IsUsableItem`, `C_Item.ItemHasRange`, `C_Item.LockItem`, `C_Item.LockItemByGUID`, `C_Item.PickupItem`, `C_Item.ReplaceEnchant`, `C_Item.ReplaceTradeEnchant`, `C_Item.RequestLoadItemData`, `C_Item.RequestLoadItemDataByID`, `C_Item.UnlockItem`, `C_Item.UnlockItemByGUID`, `C_Item.UseItemByName`, `ActionBindsItem`, `ConfirmNoRefundOnUse`, `ConfirmOnUse`, `GetDetailedItemLevelInfo`, `GetInventoryItemRepairCost`, `GetItemClassInfo`, `GetItemInfoInstant`, `GetItemInventorySlotInfo`, `GetItemSetInfo`, `GetItemSubClassInfo` |
| Item Util | `ItemUtil.GetItemDetails`, `ItemUtil.GetItemHyperlink`, `ItemUtil.GetCraftingReagentCount`, `ItemUtil.PickupBagItem`, `ItemUtil.IterateBagSlots`, `ItemUtil.IterateInventorySlots`, `ItemUtil.IteratePlayerInventory`, `ItemUtil.IteratePlayerInventoryAndEquipment`, `ItemUtil.FilterOwnedItems`, `ItemUtil.TransformItemIDsToItems`, `ItemUtil.TransformItemGUIDsToItems`, `ItemUtil.TransformItemLocationsToItems`, `ItemUtil.TransformItemLocationItemsToGUIDItems`, `ItemUtil.CreateItemTransmogInfo`, `ItemTransmogInfoMixin`, `Constants.Transmog` |
| Login     | `C_Login.Login`, `C_Login.CachedLogin`, `C_Login.GetCachedCredentials`, `C_Login.GetLastLoginTime`, `C_Login.DeleteCachedCredentials` |
| Loot History | `C_LootHistory.GetNumItems`, `C_LootHistory.GetItem`, `C_LootHistory.GetPlayerInfo`, `C_LootHistory.SetExpiration`, `C_LootHistory.GetExpiration`, `C_LootHistory.CanMasterLoot`, `C_LootHistory.GiveMasterLoot`, `LOOT_ROLL_TYPE_*` |
| Loss of Control | `C_LossOfControl.GetActiveLossOfControlData`, `C_LossOfControl.GetActiveLossOfControlDataByUnit`, `C_LossOfControl.GetActiveLossOfControlDataCount`, `C_LossOfControl.GetActiveLossOfControlDataCountByUnit`, `C_LossOfControl.GetActiveLossOfControlDuration`, `Constants.LossOfControlConsts`, the `LOSS_OF_CONTROL_DISPLAY_*` strings, `C_Spell.GetSpellLossOfControlCooldownInfo`, `C_Spell.GetSpellLossOfControlCooldownDuration`, `C_Spell.GetSpellLossOfControlCooldown`, `C_ActionBar.GetActionLossOfControlCooldownInfo`, `C_ActionBar.GetActionLossOfControlCooldownDuration`, `C_ActionBar.GetActionLossOfControlCooldown`, `GetSpellLossOfControlCooldown`, `GetActionLossOfControlCooldown` |
| Lua       | `xpcall` with arguments for the called function, `mapvalues`, `strsplittable`, `strcmputf8i`, `table.count`, `table.create`, `C_TableUtil.FindIndexedMismatch`, `GetCallstackHeight`, `GetErrorCallstackHeight`, `SetErrorCallstackHeight`, `StringToBoolean`, `ValueToBoolean`, `KeyCommand` |
| Macro     | `GetMacroIcons`, `GetMacroItemIcons`, `GetLooseMacroIcons`, `GetLooseMacroItemIcons`, the macro conditionals `[known]`, `[resting]`, `[canexitvehicle]`, `[petbattle]`, `[possessbar]`, `[shapeshift]`, `[overridebar]` and `[extrabar]`, the slash commands `/stopspelltarget`, `/petdismiss`, `/tm` and `/randompet`, `Constants.SpellBookSpellIDs` |
| Mixins    | `Mixin`, `CreateFromMixins`, `CreateAndInitFromMixin` |
| Model Scene | `ModelScene` frame type (actors, camera, light, fog), `ModelSceneActor` (spell visual kits; units, `TryOn`, `Undress` and sheathing; riders on mounts), `Enum.ItemTryOnReason`, the scene templates with the orbit camera, `C_ModelInfo`, `Vector2D`, `Vector3D`, `Rectangle`, Catmull-Rom splines, `GetCursorDelta`, `GetScaledCursorDelta`, `Enum.ModelBlendOperation`, `Enum.ModelLightType`, `Enum.ModelSceneType`, `Enum.UIModelSceneFlags` |
| Nameplates | `C_NamePlate.GetNamePlates`, `C_NamePlate.GetNamePlateForUnit`, `C_NamePlate.GetNamePlateSize`, `C_NamePlate.SetNamePlateSize`, `C_NamePlateManager.GetNamePlateHitTestInsets`, `C_NamePlateManager.SetNamePlateHitTestInsets`, the `nameplateN` unit tokens (with unit events), the `nameplateMaxDistance` cvar, the per-kind `nameplateShowFriendly*` / `nameplateShowEnemy*` cvars, class-coloured friendly player names (`nameplateUseClassColorForFriendlyPlayerUnitNames`), nameplate stacking (`nameplateStackingTypes`, `nameplateOverlapH`, `nameplateOverlapV`, `Enum.NamePlateStackType`) |
| New Items | `C_NewItems.IsNewItem`, `C_NewItems.RemoveNewItem`, `C_NewItems.ClearAll` |
| Numbers   | `BreakUpLargeNumbers` (with the `breakUpLargeNumbers` cvar), `AbbreviateNumbers`, `AbbreviateLargeNumbers`, `C_StringUtil.GetDefaultAbbreviationBreakpoints` |
| Player Info | `C_PlayerInfo.CanUseItem`, `C_PlayerInfo.GetAlternateFormInfo`, `C_Glue.IsOnGlueScreen`, `GetSheathState`, `GetShapeshiftFormID`, `GetAverageItemLevel` |
| Quest Log | `C_QuestLog.GetQuestIDForLogIndex`, `C_QuestLog.ReadyForTurnIn`, `C_QuestLog.GetTitleForQuestID`, `C_QuestLog.RequestLoadQuestByID`, `C_QuestLog.IsQuestFlaggedCompleted`, `C_QuestLog.GetAllCompletedQuestIDs` |
| Regions   | `SetShown`, `GetSourceLocation`, `GetDebugName` and `IsForbidden` on frames, textures and font strings, `CanAccessObject`, `C_Widget.IsWidget`, `C_Widget.IsFrameWidget`, `C_Widget.IsRenderableWidget`, `GetSourceLocation`, `AddSourceLocationExclude`, the `enableSourceLocationLookup` cvar |
| Reputation | `GetFactionIDByIndex`, `C_Reputation.GetFactionDataByIndex`, `C_Reputation.GetWatchedFactionData`, `C_Reputation.SetWatchedFactionByID`, `C_Reputation.GetFactionStandings`, `C_Reputation.GetLastStandingChange` |
| Secure Calls | `securecallfunction`, `securecallmethod`, `secureexecuterange` |
| Soft Targeting | `C_PlayerInteractionManager.InteractUnit`, `IsTargetLoose`, `TargetToggle`, `TargetPriorityHighlightStart`, `TargetPriorityHighlightEnd`; the `softenemy`, `softfriend`, `softinteract`, `anyenemy`, `anyfriend`, `anyinteract`, `anyleftinteract` and `anytarget` unit tokens; the `SoftTarget*`, `TargetPriority*`, `TargetAutoLock`, `TargetAutoEnemy`, `TargetAutoFriend`, `TargetEnemyAttacker` and `TargetNearestUseNew` cvars; Tab targeting on the soft-target candidates; loose targets and `SoftTargetForce`; spells and attacks with no unit go to the soft units, pet actions and emotes to `anytarget`; the soft-target highlight, names, circles, icons and nameplates (`SoftTargetIcon*`, `SoftTargetNameplate*`, `SoftTargetWorldtext*`); the soft-target tooltip (`SoftTargetTooltip*`) |
| Sound     | `PlaySound`, `SOUNDKIT`, `C_Sound.PlaySound`, `C_Sound.PlaySoundWithOptions`, `C_Sound.IsPlaying`, `C_Sound.GetSoundScaledVolume`, `C_Sound.PlayItemSound`, `C_Sound.PlayVocalErrorSound`, `C_Sound.GetRecentSoundFiles`, `MuteSoundFile`, `UnmuteSoundFile`, `Enum.ItemSoundType`, `Enum.Vocalerrorsounds` |
| Spell     | `IsPlayerSpell`, `CanDualWield`, `C_Spell.DoesSpellExist`, `C_Spell.CancelSpellByID`, `C_Spell.GetSpellInfo`, `C_Spell.GetSpellName`, `C_Spell.GetSpellSubtext`, `C_Spell.GetSpellDescription`, `C_Spell.GetSpellLink`, `C_Spell.GetSpellTexture`, `C_Spell.GetSpellPowerCost`, `C_Spell.IsSpellHarmful`, `C_Spell.IsSpellHelpful`, `C_Spell.IsSelfBuff`, `C_Spell.GetSpellCooldown`, `C_Spell.GetSpellCooldownDuration`, `GetSpellBaseCooldown`, ground spells placed at a unit (`[@player]`) or the cursor (`[@cursor]`) by `CastSpellByName`, `CastSpellByID`, `UseItemByName` and `UseInventoryItem` |
| Status Bar | `StatusBar:SetReverseFill` / `GetReverseFill`, `SetFillStyle` / `GetFillStyle`, `SetColorFill`, `SetStatusBarDesaturated` / `IsStatusBarDesaturated`, `SetStatusBarDesaturation` / `GetStatusBarDesaturation`, `Enum.StatusBarFillStyle`; `SetValue` / `SetMinMaxValues` with `interpolation`, `GetInterpolatedValue`, `IsInterpolating`, `SetToTargetValue`, `Enum.StatusBarInterpolation`; `SetTimerDuration` / `GetTimerDuration`, `Enum.StatusBarTimerDirection` |
| String Util | `C_StringUtil.CreateNumericRuleFormatter`, `Enum.NumericRuleFormatRounding`, `C_StringUtil.CreateAbbreviatedNumberFormatter`, `C_StringUtil.CreateSecondsFormatter`, `Enum.SecondsFormatterAbbreviation`, `Enum.SecondsFormatterInterval`, `Enum.SecondsFormatterIntervalWhitespace`, `C_StringUtil.EscapeDecimalNonPrintables`, `C_StringUtil.EscapeLuaFormatString`, `C_StringUtil.EscapeLuaPatterns`, `C_StringUtil.EscapeQuotedCodes`, `C_StringUtil.FloorToNearestString`, `C_StringUtil.RoundToNearestString`, `C_StringUtil.TruncateWhenZero`, `C_StringUtil.RemoveContiguousSpaces`, `C_StringUtil.WrapString`, `C_StringUtil.StripHyperlinks`, `C_StringUtil.StripTextureMarkupForLooseFiles` |
| Swing Timer | `C_SwingTimer.EnableRangeCheck`, `C_SwingTimer.IsTargetWithinSwingRange`, `Enum.PlayerSwingType` |
| Table Inspector | `/tinspect` (`/tableinspect`), `DisplayTableInspectorWindow`, `TableAttributeDisplay` |
| Talent    | `GetTalentSpellID`, `GetTalentIDByIndex` |
| Textures  | `Frame:CreateMaskTexture`, `Texture:AddMaskTexture`, `Texture:RemoveMaskTexture`, `Texture:GetNumMaskTextures`, `Texture:GetMaskTexture`, `Texture:SetMask`, `Texture:SetDesaturation`, `Texture:GetDesaturation`, `Texture:SetColorTexture`, `Texture:GetTextureFilePath`, `GetTextureInfo`, `TextureInfoGeneratorMixin` |
| Time      | `GetServerTime`, `GetTickTime`, `C_DateAndTime.AdjustTimeByDays`, `C_DateAndTime.AdjustTimeByMinutes`, `C_DateAndTime.CompareCalendarTime`, `C_DateAndTime.GetCalendarTimeFromEpoch`, `C_DateAndTime.GetCurrentCalendarTime`, `C_DateAndTime.GetSecondsUntilDailyReset`, `C_DateAndTime.GetServerTimeLocal` |
| Timer     | `C_Timer.After`, `C_Timer.NewTimer`, `C_Timer.NewTicker`, `C_FunctionContainers.CreateCallback` |
| Tooltip   | `GameTooltip:HasSpell`, `GameTooltip:HasItem`, `GameTooltip:HasUnit`, `GameTooltip:HasGameObject`, `GameTooltip:GetGameObject`, `GameTooltip:SetUnitAuraByAuraInstanceID`, `GameTooltip:SetUnitBuffByAuraInstanceID`, `GameTooltip:SetUnitDebuffByAuraInstanceID`, `GameTooltip:SetItemByID`, `GameTooltip:SetInventoryItemByID`, `GameTooltip:SetItemByGUID`, `GameTooltip:SetFrameStack` with regions, a highlight, anchors and source, `OnTooltipSetGameObject` script; `/fstack` with highlight and anchor boxes, Alt to move the highlight, `fsobj`, Shift for texture paths and Ctrl-C to copy one, Ctrl to inspect, its arguments and the `fstack_*` cvars |
| UI Color  | `C_UIColor.GetColors` |
| Unit      | `UnitClassID`, `UnitRaceID`, `UnitRaceBase`, `UnitPosition`, `UnitDistanceSquared`, `UnitHealthMissing`, `UnitPowerMissing`, `UnitHealthPercent`, `UnitPowerPercent`, `UnitTokenFromGUID`, `UnitNameFromGUID`, `UnitCreatedBySpell`, `UnitSubName`, `UnitOwnerGUID`, `UnitCreatureID`, `UnitCreatureTypeID`, `UnitHasIncomingResurrection`, `UnitSpellTargetName`, `UnitSpellTargetClass`, `UnitShouldDisplaySpellTargetName`, `PlayerIsSpellTarget`, `UnitGUID("player")` during addon loading, `GetPlayerInfoByGUID` for players not seen yet, `UnitThreatPercentageOfLead`, `UnitThreatLeadSituation` |
| Unit Auras | `C_UnitAuras.GetAuraDataByIndex`, `C_UnitAuras.GetBuffDataByIndex`, `C_UnitAuras.GetDebuffDataByIndex`, `C_UnitAuras.GetAuraSlots`, `C_UnitAuras.GetAuraDataBySlot`, `C_UnitAuras.UnitAuraBySlot`, `C_UnitAuras.GetUnitAuraBySpellID`, `C_UnitAuras.GetPlayerAuraBySpellID`, `C_UnitAuras.GetUnitAuras`, `C_UnitAuras.GetAuraDispelTypeColor`, `C_UnitAuras.GetAuraDataByAuraInstanceID`, `C_UnitAuras.GetUnitAuraInstanceIDs`, `C_UnitAuras.IsAuraFilteredOutByInstanceID`, `auraInstanceID` in `AuraData` |
| Voice Chat | `C_VoiceChat.GetTtsVoices`, `C_VoiceChat.GetRemoteTtsVoices`, `C_VoiceChat.SpeakText`, `C_VoiceChat.StopSpeakingText`, `Enum.VoiceTtsStatusCode`, `Constants.TTSConstants`, `C_TTSSettings` (all 19 functions), `Enum.TtsBoolSetting`, `Enum.TtsVoiceType`, the `TTSUseCharacterSettings` cvar |
| XML attributes | frames and actors: `mixin`, `<KeyValues>`, `method` on `<Scripts>` handlers; frames, textures and font strings: `parentArray`, `relativeKey` on `<Anchor>`; frames: `inherit` on `<Scripts>` handlers, `propagateKeyboardInput`, `clipChildren`, `enableMouseClicks`, `enableMouseMotion`, `propagateMouseInput`, `propagateMouseInputMask`, `passThroughButtons`; status bars: `reverseFill`, `fillStyle`; cooldowns: `drawSwipe`, `drawBling`, `hideCountdownNumbers`, `minimumCountdownDuration`, `rotation`, `<SwipeTexture>`, `<EdgeTexture>`, `<BlingTexture>`; model scenes: the `<ModelScene>` and `<Actor>` elements, `drawLayer`, `fogNear`, `fogFar`, `<FogColor>`, `<ViewInsets>` |
| XML Util  | `DoesTemplateExist`, `C_XMLUtil.DoesTemplateExist`, `C_XMLUtil.GetTemplateInfo`, `C_XMLUtil.GetTemplates` |

### Events

| Event | Payload | When it fires |
|-------|---------|---------------|
| `GET_ITEM_INFO_RECEIVED` | `itemID, success` | When item data loads that a lookup (`GetItemInfo`, the `C_Item.Get*ByID` getters) found missing from the cache |
| `ITEM_DATA_LOAD_RESULT`  | `itemID, success` | When item data requested with `C_Item.RequestLoadItemData(ByID)` is available — immediately if already cached. An item asked for both ways fires both events |
| `QUEST_DATA_LOAD_RESULT` | `questID, success` | The engine has just filled the quest static-info cache for an **explicit** `C_QuestLog.RequestLoadQuestByID` call |
| `BAG_UPDATE_DELAYED` | *(none)* | Once at the end of a frame in which one or more `BAG_UPDATE` events fired. Register for this event instead of `BAG_UPDATE` and rescan bags once per frame. During a loading screen, the event holds; the first in-world frame fires it once for the settled inventory |
| `INVENTORY_SEARCH_UPDATE` | *(none)* | When `C_Container.SetItemSearch` changes the bag search |
| `BAG_NEW_ITEMS_UPDATED` | *(none)* | Each time a bag item gets the new flag that `C_NewItems.IsNewItem` reads, also when it has the flag already |
| `FACTION_STANDING_CHANGED` | `factionID, newStanding, repGained` | Once per reputation change, after the "+N reputation" message. `repGained` is the signed delta. Does not fire for the initial faction sync at login |
| `QUEST_TURNED_IN` | `questID, xpReward, moneyReward` | When the server confirms a quest turn-in. `xpReward` / `moneyReward` are the amounts actually granted, with the server's XP/money rates applied (copper for money; `xpReward` is 0 at max level) |
| `QUEST_REMOVED` | `questID` | When a quest leaves the quest log for any reason — turned in, abandoned, or auto-failed |
| `PLAYER_SWING` | `swingDuration, swingType` | Each time one of your main-hand, off-hand or ranged attack timers resets. `swingDuration` is the seconds until that timer's next attack |
| `PLAYER_SWING_RANGE_UPDATE` | `swingType, isInRange, checksRange` | When your target moves into or out of range for a swing type turned on with `C_SwingTimer.EnableRangeCheck` |
| `SOUNDKIT_FINISHED` | `soundHandle` | When a sound played with `runFinishCallback` set to `true` ends |
| `PLAYER_ENTERING_WORLD` | `isInitialLogin, isReloadingUi` | The stock event, now with a payload: `isInitialLogin` is `true` on a login from character select, `isReloadingUi` is `true` after a `/reload`, and both are `false` after any other loading screen |
| `CURSOR_CHANGED` | `isDefault, newCursorType, oldCursorType, oldCursorVirtualID` | When the type of what the cursor holds changes. The types are `Enum.UICursorType` values |
| `WEAPON_SLOT_CHANGED` | *(none)* | When the item in the main hand, off hand or ranged slot changes, at most once a frame. Relic changes don't fire it |
| `HEARTHSTONE_BOUND` | *(none)* | Each time you bind your hearthstone, including a rebind at the same inn. `GetBindLocation()` already returns the new location |
| `PLAYER_AVG_ITEM_LEVEL_UPDATE` | *(none)* | When the values `GetAverageItemLevel` returns change: you change your gear, can use other items, or the data of an item loads. At most once per frame |
| `INCOMING_RESURRECT_CHANGED` | `unitTarget` | When a resurrection cast at a unit starts or stops, once for each token that names the unit. `UnitHasIncomingResurrection` returns the new value |
| `GROUP_ROSTER_UPDATE` | *(none)* | Once at the end of a frame in which your group changed: members, leader, loot method, raid subgroups, or joining or leaving a group |
| `GROUP_JOINED` / `GROUP_FORMED` / `GROUP_LEFT` | `category` | When you join (`JOINED`, then `FORMED`) or leave a group. `category` is `LE_PARTY_CATEGORY_HOME` for your own group or `LE_PARTY_CATEGORY_INSTANCE` for a battleground or arena group |
| `UNIT_POWER_UPDATE` / `UNIT_POWER_FREQUENT` | `unitTarget, powerType` | When a unit's power of any type changes, once for each token that names the unit. `powerType` is a token such as `"MANA"` or `"RUNIC_POWER"` |
| `UNIT_MAXPOWER` | `unitTarget, powerType` | When a unit's maximum power of any type changes, once for each token that names the unit |
| `FRAMESTACK_VISIBILITY_UPDATED` | *(none)* | At the start of the next frame after one or more `fstack_*` cvars change |
| `UNIT_AURA_DELTA` | `unitTarget, updateInfo` | At most once per frame when a unit's auras change, once for each token that names the unit. `updateInfo` lists the auras added, changed and removed |
| `NAME_PLATE_CREATED` | `namePlateFrame` | The first time a nameplate frame is shown |
| `NAME_PLATE_UNIT_ADDED` / `NAME_PLATE_UNIT_REMOVED` | `unitToken` | When a unit gets or loses a nameplate. `unitToken` is its `nameplateN` token |
| `PLAYER_SOFT_ENEMY_CHANGED` / `PLAYER_SOFT_FRIEND_CHANGED` | *(none)* | When the `softenemy` / `softfriend` unit changes to a different unit, or to nothing |
| `PLAYER_SOFT_INTERACT_CHANGED` | `oldTarget, newTarget` | When the `softinteract` object changes, and when you become able or unable to interact with it from where you stand (then both GUIDs are the same) |
| `PLAYER_SOFT_TARGET_INTERACTION` | *(none)* | When `C_PlayerInteractionManager.InteractUnit` uses a `soft…` or `any…` token, for example from the Interact Key |
| `LOSS_OF_CONTROL_ADDED` | `unitTarget, effectIndex` | When a loss-of-control effect on you starts, or its timer is extended. `effectIndex` is the effect's index for `C_LossOfControl.GetActiveLossOfControlData` |
| `LOSS_OF_CONTROL_UPDATE` | `unitTarget` | Once in each frame in which a loss-of-control effect on you started, changed or ended |
| `LOOT_HISTORY_FULL_UPDATE` | *(none)* | When an item is added to the loot history, or old items are removed. Every index can be different |
| `LOOT_HISTORY_ROLL_CHANGED` | `historyIndex, playerIndex` | When a player in the loot history selects need, greed, disenchant or pass, or rolls the dice |
| `UPDATE_POSSESS_BAR` | *(none)* | When you start or stop possessing a unit |
| `UPDATE_VEHICLE_ACTIONBAR` | *(none)* | Each time the vehicle and possess bar is updated |
| `UPDATE_OVERRIDE_ACTIONBAR` / `UPDATE_EXTRA_ACTIONBAR` | *(none)* | Once at the end of a frame in which the spell set that replaces your bar changed |
| `ACTION_RANGE_CHECK_UPDATE` | `slot, isInRange, checksRange` | When a slot with `C_ActionBar.EnableActionRangeCheck` on goes in or out of range of its target, and once after each enable |
| `ACTION_USABLE_CHANGED` | `changes` | When the game refreshes which actions you can use and some changed, just before `ACTIONBAR_UPDATE_USABLE`. `changes` lists `{ slot, usable, noMana }` |
| `LOOT_HISTORY_ROLL_COMPLETE` | *(none)* | When an item in the loot history has a winner, or all players passed |
| `LOOT_HISTORY_AUTO_SHOW` | `rollID, isMasterLoot` | When a roll starts on an item that binds when picked up |
| `VOICE_CHAT_TTS_VOICES_UPDATE` | *(none)* | When the installed text-to-speech voices change |
| `VOICE_CHAT_TTS_SPEAK_TEXT_UPDATE` | `status, utteranceID` | At once after `C_VoiceChat.SpeakText`, with `status` `Enum.VoiceTtsStatusCode.InputTextEnqueued` |
| `VOICE_CHAT_TTS_PLAYBACK_STARTED` / `VOICE_CHAT_TTS_PLAYBACK_FINISHED` | `utteranceID` | When the speech starts to play, and when it has played to its end |
| `VOICE_CHAT_TTS_PLAYBACK_BOOKMARK` | `utteranceID, bookmarkName` | When the speech reaches a `<bookmark>` tag |
| `VOICE_CHAT_TTS_PLAYBACK_FAILED` | `utteranceID, status` | When the speech cannot play |

### Client extensions

| Feature | Change |
|---------|--------|
| Retail-like `/reload` (hot reload) | Makes `/reload` re-read the addon environment the way a full restart would: newly added addon folders load, new files in an existing addon are picked up, a deleted file no longer loads, edits to `##` TOC directives (e.g. `## SavedVariables:`, `## Dependencies:`) take effect, a first-time SavedVariables file is preserved, and a deleted addon folder drops off the list. A return to character select does the same for the AddOns list there. Folders whose names start with a dot (such as `.git`) are not read. |
| Modern addon TOC directives | An addon `.toc` written for modern clients still loads. A multi-version `## Interface:` list (e.g. `## Interface: 110000, 40400, 30300`) is honored when `30300` appears anywhere in it, not just first — otherwise the addon reads as out of date. Per-file `[...]` directives are applied: `[Game]`→`Wrath`, `[Family]`→`Classic`, `[TextLocale]`→your locale, and `[AllowLoadGameType wrath]` / `[AllowLoadTextLocale <locale>]` / `[AllowLoad game]` gate whether each file loads (all conditions on a line must pass). |
| `## LoadSavedVariablesFirst: 1` | An addon whose `.toc` sets this directive has its SavedVariables restored before its Lua files run, so file-scope code (`local db = MyAddonDB`) sees the saved values immediately instead of waiting for `ADDON_LOADED`. Values the addon writes at file scope are kept. |
| [Soft targeting](docs/api/SoftTargeting.md) | Bind **Interact With Target** to a key to interact with the nearest NPC, corpse, chest or node in front of you (`/console SoftTargetInteract 3`). The `softenemy` and `softfriend` tokens point at the best enemy and friendly unit in front of you, and unit events fire for them. The soft interact object glows while you can use it, and the soft targets show their names, a circle and a cursor icon in the world. Spells and attacks with no unit go to the soft enemy or soft friend without changing your target. With `SoftTargetForce`, the soft enemy is a hidden target, and a target you chose never changes. With `/console TargetNearestUseNew 1`, Tab picks from the same candidates, and holding Tab targets the enemy in the center of the camera. The `SoftTargetTooltip*` cvars show the soft target's tooltip. Interface Options has an Interact Key page and an Action Targeting page for all of these settings. |
| `GetItemInfo(itemID\|"item:N..."\|"name")` | A cache miss asks the server for the item. The first call still returns nil. Later calls return the item data, and `GET_ITEM_INFO_RECEIVED` fires when the response arrives. |
| `GameTooltip:SetSpellByID(spellID)` | The call accepts any non-zero spellID, not only spells in the spellbook or on the pet bar (profession recipes, item-granted spells). |
| `GetCursorInfo()` | For a spell on the cursor, returns the `spellID` (and a `baseSpellID` of `nil`) after `"spell", spellIndex, bookType`. |
| [Cvar list](docs/api/CVar.md) | The AddOns tab of Interface Options has a **WrathClassicAPI** page. It lists every cvar the library adds, in sections and searchable, with what it does, its default and its value, and a check box, dropdown or value box to change each one. Values changed from the default show in green, with a button that resets them. |
| Embedded `!!!WrathClassicAPI` addon | The DLL contains a Lua utility addon (`Mixin`, `EventRegistry` + `CallbackRegistryMixin`, `CvarUtil`, `ColorMixin`/`ColorUtil`, `Item`/`ItemLocation`/`ItemUtil`, `ContinuableContainer`, `EnumUtil`, `TableUtil`, `MathUtil`, `Pools`, `EventUtil`, `FunctionUtil`, `LinkUtil`, `PlayerUtil`, `EquipmentManager`, timed callbacks, frame watching) and registers it at login. You do not install it on disk. It loads before all other addons. It does not show in the AddOns list. You cannot disable it. It loads as Blizzard-secure code, so its closures do not taint protected paths. If the disk copy at `Interface\AddOns\!!!WrathClassicAPI` is newer, the DLL uses the disk copy. Release DLLs write the git tag into the embedded `## Version:`. When a disk copy exists, a local `DEV` build always uses it. A `.wrathclassicapi-dev` marker file in the folder also forces the disk copy. |

### Console commands

Developer-console commands (the `~` console, launch with `-console`),
registered at the login screen so you can run them before entering the world.
Each extracts Blizzard data from the mounted MPQs to disk, under the client's
working directory, and prints a `wrote N file(s)` line.

| Command | Extracts |
|---------|----------|
| `ExportInterfaceFiles code` | Blizzard UI source (`.lua`/`.xml`/`.toc`/`.xsd`) → `BlizzardInterfaceCode\` |
| `ExportInterfaceFiles art` | Blizzard UI textures (`.blp`/`.tga`) → `BlizzardInterfaceArt\` |
| `ExportDBCFiles` | Every client DBC table (`.dbc`) → `DBFilesClient\` |

`ExportInterfaceFiles` includes Blizzard's own bundled UI addons (they live in
the archives); your loose on-disk addons aren't in any listfile, so they're
never touched. `ExportDBCFiles` also captures DBCs the listfile doesn't index.

### Globals

| Category | Constants |
|----------|-----------|
| Version | `WRATH_CLASSIC_API_VERSION` |
| Expansion | `LE_EXPANSION_LEVEL_CURRENT`, `LE_EXPANSION_LEVEL_PREVIOUS`, `LE_EXPANSION_CLASSIC` … `LE_EXPANSION_MIDNIGHT` |
| Group | `LE_PARTY_CATEGORY_HOME`, `LE_PARTY_CATEGORY_INSTANCE` |

`Enum.*` and `Constants.*` tables are listed with the calls that use them.

## Building

```powershell
git submodule update --init --recursive    # vendored MinHook
cmake -B build -A Win32
cmake --build build --config Release
```

Output: `build/Release/WrathClassicAPI.dll`. Must be **Win32 (x86)** —
the target `Wow.exe` is 32-bit and won't load an x64 DLL.

To stamp a version into `WRATH_CLASSIC_API_VERSION`, pass
`-DWRATHCLASSICAPI_TAG=vX.Y.Z` at configure time; the value exposed to
Lua will be `X*10000 + Y*100 + Z`.

## Deploying

WrathClassicAPI is loaded via [LichLoader][lichloader]. Copy
`WrathClassicAPI.dll` into the same directory as your `Wow.exe` (or a
`dll\` subdirectory next to it) and add its path to `lichloader.txt`:

```
dll\WrathClassicAPI.dll
```

Launch via `LichLoader.exe`. `LichCore.dll` loads the DLL early in
game startup and calls its exported `Load()` on the game's main thread —
that's when the hooks install (off the Windows loader lock, after every
`lichloader.txt` DLL is loaded). This requires a LichLoader release that
loads DLLs from `LichCore.dll`; older LichLoader releases are not
supported.

[lichloader]: https://github.com/brues-code/LichLoader

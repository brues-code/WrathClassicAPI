# WrathClassicAPI — Lua Reference

Per-function reference for the Lua surface WrathClassicAPI adds to the
3.3.5a Lua environment. See the [project README](https://github.com/brues-code/WrathClassicAPI#readme) for
build / install instructions and a high-level summary; this file
documents shape, semantics, and edge cases per call.

Conventions:

- "`ByID` variant" means the call accepts any of retail's item-arg
  forms: a numeric `itemID`, an item link / bare `"item:N..."`, an
  item **name** (of a cached item), or an item **GUID** string
  `"0xHHHHHHHHLLLLLLLL"`. The non-`ByID` variant accepts an
  `itemLocation` — table form `{bagID, slotIndex}` or
  `{equipmentSlotIndex}`, or that same GUID string.
- "Returns nil on cache miss" means the call fires `WarmCache` so a
  follow-up call after `GET_ITEM_INFO_RECEIVED` lands the data —
  same behavior as the modern `GetItemInfo` (5.4+) on cache misses.
- All calls that read DBC data are read-only — they don't trigger
  network traffic except where explicitly noted.

## Contents

- [Action Bar](#action-bar)
  - [`C_ActionBar` action reads](#c_actionbar-action-reads)
  - [`C_ActionBar` pages and bonus bars](#c_actionbar-pages-and-bonus-bars)
  - [Special bar events](#special-bar-events)
  - [Range and usable events](#range-and-usable-events)
  - [Action bar globals](#action-bar-globals)
  - [`ActionButtonUseKeyDown`](#actionbuttonusekeydown)
  - [`C_ActionBar` spell and pet action search](#c_actionbar-spell-and-pet-action-search)
- [AddOns](#addons)
  - [`C_AddOns.GetAddOnLocalTable(name)`](#c_addonsgetaddonlocaltablename)
  - [`C_AddOns.IsAddOnLoaded(name)`](#c_addonsisaddonloadedname)
  - [`C_AddOns.GetAddOnOptionalDependencies(name)`](#c_addonsgetaddonoptionaldependenciesname)
- [Buttons](#buttons)
  - [`Button:SetEnabled([enabled])`](#buttonsetenabledenabled)
- [Camera](#camera)
  - [Field of view (`cameraFov`)](#field-of-view-camerafov)
  - [Indirect visibility (`cameraIndirectVisibility`)](#indirect-visibility-cameraindirectvisibility)
- [Character List](#character-list)
  - [`SaveCharacterOrder(translationTable)`](#savecharacterordertranslationtable)
- [Chat Bubbles](#chat-bubbles)
  - [`C_ChatBubbles.GetAllChatBubbles([includeForbidden])`](#c_chatbubblesgetallchatbubblesincludeforbidden)
- [Client](#client)
  - [`CopyToClipboard(text [, removeMarkup])`](#copytoclipboardtext--removemarkup)
  - [`FlashClientIcon([briefly])`](#flashclienticonbriefly)
  - [`IsKeyDown(keyOrMouseName [, excludeCurrentBindingState])`](#iskeydownkeyormousename--excludecurrentbindingstate)
- [Color](#color)
  - [`C_ColorUtil.ConvertRGBToHSV` / `ConvertHSVToRGB`](#c_colorutilconvertrgbtohsv--converthsvtorgb)
  - [`C_ColorUtil.ConvertHSVToHSL` / `ConvertHSLToHSV`](#c_colorutilconverthsvtohsl--converthsltohsv)
  - [`C_ColorUtil.ConvertHSLToRGB`](#c_colorutilconverthsltorgb)
  - [`C_ColorUtil.GenerateTextColorCode(color)`](#c_colorutilgeneratetextcolorcodecolor)
  - [`C_ColorUtil.WrapTextInColor` / `WrapTextInColorCode`](#c_colorutilwraptextincolor--wraptextincolorcode)
- [Combat Log](#combat-log)
  - [`C_CombatLog.GetCurrentEventInfo()` / `CombatLogGetCurrentEventInfo()`](#c_combatloggetcurrenteventinfo--combatloggetcurrenteventinfo)
- [Console](#console)
  - [`ExportInterfaceFiles art|code`](#exportinterfacefiles-artcode)
  - [`ExportDBCFiles`](#exportdbcfiles)
- [Container](#container)
  - [`C_Container.SwapItems(srcBag, srcSlot, dstBag, dstSlot)`](#c_containerswapitemssrcbag-srcslot-dstbag-dstslot)
  - [`C_Container.MoveItem(srcBag, srcSlot, dstBag, dstSlot, count)`](#c_containermoveitemsrcbag-srcslot-dstbag-dstslot-count)
  - [`C_Container.GetContainerItemRepairCost(bagID, slot)`](#c_containergetcontaineritemrepaircostbagid-slot)
  - [`C_Container.CalculateTotalNumberOfFreeBagSlots()`](#c_containercalculatetotalnumberoffreebagslots)
  - [`Enum.BagIndex`](#enumbagindex)
  - [`C_Container.GetContainerNumSlots(bagID)`](#c_containergetcontainernumslotsbagid)
  - [`C_Container.GetContainerItemInfo(bagID, slot)`](#c_containergetcontaineriteminfobagid-slot)
  - [`C_Container.GetContainerItemID` / `HasContainerItem` / `GetContainerItemLink`](#c_containergetcontaineritemidbagid-slot--hascontaineritembagid-slot--getcontaineritemlinkbagid-slot)
  - [`C_Container.GetContainerItemDurability(bagID, slot)`](#c_containergetcontaineritemdurabilitybagid-slot)
  - [`C_Container.GetContainerItemGems(bagID, slot)`](#c_containergetcontaineritemgemsbagid-slot)
  - [`C_Container.GetContainerItemQuestInfo(bagID, slot)`](#c_containergetcontaineritemquestinfobagid-slot)
  - [`C_Container.GetContainerItemCooldown` / `GetItemCooldown`](#c_containergetcontaineritemcooldownbagid-slot--getitemcooldownitemid)
  - [`C_Container.GetContainerNumFreeSlots` / `GetContainerFreeSlots`](#c_containergetcontainernumfreeslotsbagid--getcontainerfreeslotsbagid)
  - [`C_Container.ContainerIDToInventoryID(bagID)`](#c_containercontaineridtoinventoryidbagid)
  - [`C_Container.GetBagName(bagID)`](#c_containergetbagnamebagid)
  - [`C_Container.GetContainerItemPurchaseInfo(bagID, slot, isEquipped)`](#c_containergetcontaineritempurchaseinfobagid-slot-isequipped)
  - [`C_Container.GetContainerItemPurchaseItem` / `GetContainerItemPurchaseCurrency`](#c_containergetcontaineritempurchaseitembagid-slot-index-isequipped--getcontaineritempurchasecurrencybagid-slot-index-isequipped)
  - [`C_Container.ContainerRefundItemPurchase(bagID, slot [, isEquipped])`](#c_containercontainerrefunditempurchasebagid-slot--isequipped)
  - [`C_Container.PickupContainerItem(bagID, slot)`](#c_containerpickupcontaineritembagid-slot)
  - [`C_Container.SplitContainerItem(bagID, slot, amount)`](#c_containersplitcontaineritembagid-slot-amount)
  - [`C_Container.UseContainerItem(bagID, slot [, unitToken, bankType, reagentBankOpen])`](#c_containerusecontaineritembagid-slot--unittoken-banktype-reagentbankopen)
  - [`C_Container.SocketContainerItem(bagID, slot)`](#c_containersocketcontaineritembagid-slot)
  - [`C_Container.ShowContainerSellCursor(bagID, slot)`](#c_containershowcontainersellcursorbagid-slot)
  - [`C_Container.SetBagPortraitTexture(texture, bagID)`](#c_containersetbagportraittexturetexture-bagid)
  - [`C_Container.SetItemSearch(searchString)`](#c_containersetitemsearchsearchstring)
  - [`C_Container.IsContainerFiltered(bagID)`](#c_containeriscontainerfilteredbagid)
- [Cooldown](#cooldown)
  - [`Cooldown` frame methods](#cooldown-frame-methods)
  - [Countdown numbers](#countdown-numbers)
  - [`<Cooldown>` XML](#cooldown-xml)
  - [Cooldown helpers](#cooldown-helpers)
- [Curve](#curve)
  - [`C_CurveUtil.CreateCurve()`](#c_curveutilcreatecurve)
  - [`C_CurveUtil.CreateColorCurve()`](#c_curveutilcreatecolorcurve)
  - [`C_CurveUtil.EvaluateColorFromBoolean(boolean, valueIfTrue, valueIfFalse)`](#c_curveutilevaluatecolorfrombooleanboolean-valueiftrue-valueiffalse)
  - [`C_CurveUtil.EvaluateColorValueFromBoolean(boolean, valueIfTrue, valueIfFalse)`](#c_curveutilevaluatecolorvaluefrombooleanboolean-valueiftrue-valueiffalse)
  - [`C_CurveUtil.EvaluateGameCurve(curveID, x)`](#c_curveutilevaluategamecurvecurveid-x)
- [CVar](#cvar)
  - [`C_CVar.GetCVar(name)` / `C_CVar.SetCVar(name, value [, scriptCVar])` / `C_CVar.GetCVarDefault(name)` / `C_CVar.RegisterCVar(name [, value])`](#c_cvargetcvarname--c_cvarsetcvarname-value--scriptcvar--c_cvargetcvardefaultname--c_cvarregistercvarname--value)
  - [`C_CVar.GetCVarBool(name)`](#c_cvargetcvarboolname)
  - [`C_CVar.GetCVarInfo(name)`](#c_cvargetcvarinfoname)
  - [`C_CVar.DoesCVarExist(name)`](#c_cvardoescvarexistname)
  - [`C_CVar.AreCVarsLoaded()`](#c_cvararecvarsloaded)
  - [`C_CVar.GetCVarBitfield(name, index)` / `C_CVar.SetCVarBitfield(name, index, value)`](#c_cvargetcvarbitfieldname-index--c_cvarsetcvarbitfieldname-index-value)
  - [`C_CVar.SetTempCVar(name, value)` / `C_CVar.RemoveTempCVar(name)`](#c_cvarsettempcvarname-value--c_cvarremovetempcvarname)
  - [`CVAR_UPDATE(cvarName, value)`](#cvar_updatecvarname-value)
  - [`CVarCallbackRegistry`](#cvarcallbackregistry)
  - [`CreateCVarAccessor(cvar, variableType)`](#createcvaraccessorcvar-variabletype)
  - [CVar helper globals](#cvar-helper-globals)
- [Duration](#duration)
  - [`C_DurationUtil.CreateDuration()`](#c_durationutilcreateduration)
  - [`UnitCastingDuration(unit)` / `UnitChannelDuration(unit)`](#unitcastingdurationunit--unitchanneldurationunit)
- [Encoding](#encoding)
  - [`C_EncodingUtil.EncodeHex` / `DecodeHex`](#c_encodingutilencodehex--decodehex)
  - [`C_EncodingUtil.EncodeBase64` / `DecodeBase64`](#c_encodingutilencodebase64--decodebase64)
  - [`C_EncodingUtil.CompressString` / `DecompressString`](#c_encodingutilcompressstring--decompressstring)
  - [`C_EncodingUtil.SerializeJSON` / `DeserializeJSON`](#c_encodingutilserializejson--deserializejson)
  - [`C_EncodingUtil.SerializeCBOR` / `DeserializeCBOR`](#c_encodingutilserializecbor--deserializecbor)
- [Events](#events)
  - [`C_EventUtils.IsEventValid(eventName)`](#c_eventutilsiseventvalideventname)
  - [`Frame:RegisterUnitEvent(event, unit1 [, unit2, ...])`](#frameregisteruniteventevent-unit1--unit2-)
  - [`Frame:IsEventRegistered(event)`](#frameiseventregisteredevent)
  - [`GET_ITEM_INFO_RECEIVED` event](#get_item_info_received-event)
  - [`ITEM_DATA_LOAD_RESULT` event](#item_data_load_result-event)
  - [`QUEST_DATA_LOAD_RESULT` event](#quest_data_load_result-event)
  - [`QUEST_TURNED_IN` event](#quest_turned_in-event)
  - [`QUEST_REMOVED` event](#quest_removed-event)
  - [`BAG_UPDATE_DELAYED` event](#bag_update_delayed-event)
  - [`INVENTORY_SEARCH_UPDATE` event](#inventory_search_update-event)
  - [`PLAYER_SWING` event](#player_swing-event)
  - [`PLAYER_SWING_RANGE_UPDATE` event](#player_swing_range_update-event)
  - [`SOUNDKIT_FINISHED` event](#soundkit_finished-event)
  - [`PLAYER_ENTERING_WORLD` payload](#player_entering_world-payload)
  - [`CURSOR_CHANGED` event](#cursor_changed-event)
  - [`WEAPON_SLOT_CHANGED` event](#weapon_slot_changed-event)
  - [`HEARTHSTONE_BOUND` event](#hearthstone_bound-event)
  - [`INCOMING_RESURRECT_CHANGED` event](#incoming_resurrect_changed-event)
  - [`GROUP_ROSTER_UPDATE` event](#group_roster_update-event)
  - [`GROUP_JOINED` / `GROUP_FORMED` / `GROUP_LEFT` events](#group_joined--group_formed--group_left-events)
  - [`UNIT_POWER_UPDATE` / `UNIT_POWER_FREQUENT` / `UNIT_MAXPOWER` events](#unit_power_update--unit_power_frequent--unit_maxpower-events)
- [Expansion](#expansion)
  - [`GetClassicExpansionLevel()`](#getclassicexpansionlevel)
  - [`ClassicExpansionAtLeast(level)`](#classicexpansionatleastlevel)
  - [`ClassicExpansionAtMost(level)`](#classicexpansionatmostlevel)
- [Font Strings](#font-strings)
  - [Font string metrics](#font-string-metrics)
- [Frames](#frames)
  - [`Frame:SetPropagateKeyboardInput(propagate)` / `Frame:GetPropagateKeyboardInput()`](#framesetpropagatekeyboardinputpropagate--framegetpropagatekeyboardinput)
  - [`Frame:SetClipsChildren(clipsChildren)` / `Frame:DoesClipChildren()`](#framesetclipschildrenclipschildren--framedoesclipchildren)
  - [Mouse clicks and mouse motion](#mouse-clicks-and-mouse-motion)
  - [Mouse motion through stacked frames](#mouse-motion-through-stacked-frames)
- [Friend List](#friend-list)
  - [`C_FriendList.GetNumFriends()` / `GetNumOnlineFriends()`](#c_friendlistgetnumfriends--getnumonlinefriends)
  - [`C_FriendList.GetFriendInfo(name)`](#c_friendlistgetfriendinfoname)
  - [`C_FriendList.GetFriendInfoByIndex(index)`](#c_friendlistgetfriendinfobyindexindex)
  - [`C_FriendList.SetFriendNotes(name, notes)`](#c_friendlistsetfriendnotesname-notes)
  - [`C_FriendList.SetFriendNotesByIndex(index, notes)`](#c_friendlistsetfriendnotesbyindexindex-notes)
  - [`C_FriendList.IsFriend(token)`](#c_friendlistisfriendtoken)
  - [`C_FriendList.IsIgnored(token)`](#c_friendlistisignoredtoken)
  - [`C_FriendList.IsIgnoredByGuid(guid)`](#c_friendlistisignoredbyguidguid)
- [Glyphs](#glyphs)
  - [`GetGlyphSocketInfo(socket [, talentGroup])` — glyphID](#getglyphsocketinfosocket--talentgroup--glyphid)
  - [`C_GlyphInfo.GetGlyphInfoByID(glyphID)`](#c_glyphinfogetglyphinfobyidglyphid)
  - [`C_GlyphInfo.GetGlyphLink(glyphIndex, glyphID)`](#c_glyphinfogetglyphlinkglyphindex-glyphid)
  - [`GetPendingGlyphInfo()`](#getpendingglyphinfo)
- [Gossip](#gossip)
  - [`C_GossipInfo.GetText()`](#c_gossipinfogettext)
  - [`C_GossipInfo.GetOptions()`](#c_gossipinfogetoptions)
  - [`C_GossipInfo.GetAvailableQuests()` / `GetActiveQuests()`](#c_gossipinfogetavailablequests--getactivequests)
  - [`C_GossipInfo.GetNumOptions()` / `GetNumAvailableQuests()` / `GetNumActiveQuests()`](#c_gossipinfogetnumoptions--getnumavailablequests--getnumactivequests)
  - [`C_GossipInfo.SelectOption(optionID [, text, confirmed])`](#c_gossipinfoselectoptionoptionid--text-confirmed)
  - [`C_GossipInfo.SelectOptionByIndex(orderIndex [, text, confirmed])`](#c_gossipinfoselectoptionbyindexorderindex--text-confirmed)
  - [`C_GossipInfo.SelectAvailableQuest(questID)` / `SelectActiveQuest(questID)`](#c_gossipinfoselectavailablequestquestid--selectactivequestquestid)
  - [`C_GossipInfo.CloseGossip()`](#c_gossipinfoclosegossip)
- [Group](#group)
  - [`IsInGroup([groupType])`](#isingroupgrouptype)
  - [`IsInRaid([groupType])`](#isinraidgrouptype)
- [Item](#item)
  - [`C_Item.GetItemID(itemLocation)` / `GetItemGUID`](#c_itemgetitemiditemlocation)
  - [`C_Item.GetItemLocation(itemGUID)`](#c_itemgetitemlocationitemguid)
  - [`C_Item.GetItemInfo(item)`](#c_itemgetiteminfoitem)
  - [`C_Item.GetItemInfoInstant(item)`](#c_itemgetiteminfoinstantitem)
  - [`C_Item.DoesItemExist[ByID]`](#c_itemdoesitemexistitemlocation--doesitemexistbyiditem)
  - [`C_Item.GetItemQuality[ByID]`](#c_itemgetitemqualityitemlocation--getitemqualitybyiditem)
  - [`C_Item.GetItemMaxStackSize[ByID]`](#c_itemgetitemmaxstacksizeitemlocation--getitemmaxstacksizebyiditem)
  - [`C_Item.GetCurrentItemLevel` / `GetDetailedItemLevelInfo`](#c_itemgetcurrentitemlevelitemlocation--getdetaileditemlevelinfoitem)
  - [`C_Item.GetItemInventoryType[ByID]`](#c_itemgetiteminventorytypeitemlocation--getiteminventorytypebyiditem)
  - [`C_Item.GetItemIcon[ByID]`](#c_itemgetitemiconitemlocation--getitemiconbyiditem)
  - [`C_Item.GetItemName[ByID]`](#c_itemgetitemnameitemlocation--getitemnamebyiditem)
  - [`C_Item.GetItemLink(itemLocation)`](#c_itemgetitemlinkitemlocation)
  - [`C_Item.IsItemDataCached[ByID]` / `RequestLoadItemData[ByID]`](#c_itemisitemdatacacheditemlocation--isitemdatacachedbyiditem)
  - [`C_Item.IsLocked(itemLocation)`](#c_itemislockeditemlocation)
  - [`C_Item.IsBound(itemLocation)`](#c_itemisbounditemlocation)
  - [`C_Item.GetItemSpell(item)`](#c_itemgetitemspellitem)
  - [`C_Item.GetItemIDForItemInfo(item)`](#c_itemgetitemidforiteminfoitem)
  - [`C_Item.GetItemFamily(item)`](#c_itemgetitemfamilyitem)
  - [Item checks](#item-checks)
  - [`C_Item.GetItemUniqueness(item)` / `GetItemUniquenessByID(item)`](#c_itemgetitemuniquenessitem--getitemuniquenessbyiditem)
  - [`C_Item.GetItemGem(link, index)` / `GetItemGemID(item, index)`](#c_itemgetitemgemlink-index--getitemgemiditem-index)
  - [`C_Item.GetItemNumSockets(item)` / `GetItemNumAddedSockets(item)`](#c_itemgetitemnumsocketsitem--getitemnumaddedsocketsitem)
  - [`C_Item.GetItemQualityColor(quality)`](#c_itemgetitemqualitycolorquality)
  - [`C_Item.GetItemClassInfo(classID)` / `GetItemSubClassInfo(classID, subClassID)`](#c_itemgetitemclassinfoclassid--getitemsubclassinfoclassid-subclassid)
  - [`C_Item.GetItemInventorySlotInfo(inventoryType)` / `GetItemInventorySlotKey(inventoryType)`](#c_itemgetiteminventoryslotinfoinventorytype--getiteminventoryslotkeyinventorytype)
  - [`C_Item.GetItemSetInfo(setID)`](#c_itemgetitemsetinfosetid)
  - [`C_Item.GetItemCount(item [, includeBank, includeUses])`](#c_itemgetitemcountitem--includebank-includeuses)
  - [`C_Item.GetStackCount(itemLocation)`](#c_itemgetstackcountitemlocation)
  - [`C_Item.IsEquippedItem(item)` / `IsEquippedItemType(type)`](#c_itemisequippeditemitem--isequippeditemtypetype)
  - [`C_Item.IsUsableItem(item)`](#c_itemisusableitemitem)
  - [`C_Item.IsCurrentItem(item)`](#c_itemiscurrentitemitem)
  - [`C_Item.IsItemInRange(item, unit)`](#c_itemisiteminrangeitem-unit)
  - [`C_Item.UseItemByName(item [, target])`](#c_itemuseitembynameitem--target)
  - [`C_Item.EquipItemByName(item [, slot])`](#c_itemequipitembynameitem--slot)
  - [`C_Item.PickupItem(item)`](#c_itempickupitemitem)
  - [`C_Item.DropItemOnUnit(unit)`](#c_itemdropitemonunitunit)
  - [`C_Item.LockItem(itemLocation)` / `UnlockItem(itemLocation)` / `LockItemByGUID(itemGUID)` / `UnlockItemByGUID(itemGUID)`](#c_itemlockitemitemlocation--unlockitemitemlocation--lockitembyguiditemguid--unlockitembyguiditemguid)
  - [Item confirmations](#item-confirmations)
  - [`C_Item.CanBeRefunded(itemLocation)`](#c_itemcanberefundeditemlocation)
  - [Item globals](#item-globals)
  - [`GetInventoryItemRepairCost(invSlot)`](#getinventoryitemrepaircostinvslot)
  - [`ContinuableContainer`](#continuablecontainer)
- [Login](#login)
  - [Cached credentials](#cached-credentials)
  - [`C_Login.Login(accountName, passwordEditBox)`](#c_loginloginaccountname-passwordeditbox)
  - [`C_Login.CachedLogin(accountName)`](#c_logincachedloginaccountname)
  - [`C_Login.GetCachedCredentials()`](#c_logingetcachedcredentials)
  - [`C_Login.GetLastLoginTime(accountName)`](#c_logingetlastlogintimeaccountname)
  - [`C_Login.DeleteCachedCredentials(accountName)`](#c_logindeletecachedcredentialsaccountname)
- [Loot History](#loot-history)
  - [`C_LootHistory.GetNumItems()`](#c_loothistorygetnumitems)
  - [`C_LootHistory.GetItem(itemIdx)`](#c_loothistorygetitemitemidx)
  - [`C_LootHistory.GetPlayerInfo(itemIdx, playerIdx)`](#c_loothistorygetplayerinfoitemidx-playeridx)
  - [`C_LootHistory.SetExpiration(numItemsToSave, secondsToSave)` / `GetExpiration()`](#c_loothistorysetexpirationnumitemstosave-secondstosave--getexpiration)
  - [`C_LootHistory.CanMasterLoot(itemIdx, playerIdx)` / `GiveMasterLoot(itemIdx, playerIdx)`](#c_loothistorycanmasterlootitemidx-playeridx--givemasterlootitemidx-playeridx)
  - [`LOOT_HISTORY_*` events](#loot_history_-events)
- [Loss of Control](#loss-of-control)
  - [`C_LossOfControl.GetActiveLossOfControlDataCount()` / `GetActiveLossOfControlDataCountByUnit(unitToken)`](#c_lossofcontrolgetactivelossofcontroldatacount--getactivelossofcontroldatacountbyunitunittoken)
  - [`C_LossOfControl.GetActiveLossOfControlData(index)` / `GetActiveLossOfControlDataByUnit(unitToken, index)`](#c_lossofcontrolgetactivelossofcontroldataindex--getactivelossofcontroldatabyunitunittoken-index)
  - [`C_LossOfControl.GetActiveLossOfControlDuration(unitToken, index)`](#c_lossofcontrolgetactivelossofcontroldurationunittoken-index)
  - [`LOSS_OF_CONTROL_ADDED` / `LOSS_OF_CONTROL_UPDATE`](#loss_of_control_added--loss_of_control_update)
  - [Loss of control on a spell or action](#loss-of-control-on-a-spell-or-action)
- [Lua](#lua)
  - [`xpcall(f, msgh, ...)`](#xpcallf-msgh-)
  - [`mapvalues(func, ...)`](#mapvaluesfunc-)
  - [`strsplittable(separators, str [, pieces])`](#strsplittableseparators-str--pieces)
  - [`strcmputf8i(string1, string2)`](#strcmputf8istring1-string2)
  - [`table.count(tbl)`](#tablecounttbl)
  - [`table.create(arraySizeHint [, nodeSizeHint])`](#tablecreatearraysizehint--nodesizehint)
  - [`C_TableUtil.FindIndexedMismatch(t1, t2)`](#c_tableutilfindindexedmismatcht1-t2)
  - [Error call stack heights](#error-call-stack-heights)
  - [`StringToBoolean(text [, default])` / `ValueToBoolean(value [, unused, default])`](#stringtobooleantext--default--valuetobooleanvalue--unused-default)
  - [`KeyCommand`](#keycommand)
- [Macro](#macro)
  - [`GetMacroIcons` / `GetMacroItemIcons` / `GetLooseMacroIcons` / `GetLooseMacroItemIcons`](#getmacroicons--getmacroitemicons--getloosemacroicons--getloosemacroitemicons)
  - [Macro conditionals](#macro-conditionals)
  - [Slash commands](#slash-commands)
- [Mixins](#mixins)
  - [`Mixin(object, ...)` / `CreateFromMixins(...)`](#mixinobject--createfrommixins)
  - [`CreateAndInitFromMixin(mixin, ...)`](#createandinitfrommixinmixin-)
  - [`CreateSecureMixinCopy(mixin)`](#createsecuremixincopymixin)
- [Model Scene](#model-scene)
  - [`ModelScene` frame methods](#modelscene-frame-methods)
  - [`ModelSceneActor` methods](#modelsceneactor-methods)
  - [Scene templates](#scene-templates)
  - [`C_ModelInfo`](#c_modelinfo)
  - [Vectors, rectangles, splines and cursor helpers](#vectors-rectangles-splines-and-cursor-helpers)
- [Nameplates](#nameplates)
  - [`C_NamePlate.GetNamePlates()`](#c_nameplategetnameplates)
  - [`C_NamePlate.GetNamePlateForUnit(unitToken [, includeForbidden])`](#c_nameplategetnameplateforunitunittoken--includeforbidden)
  - [`nameplateN` unit tokens](#nameplaten-unit-tokens)
  - [Nameplate distance (`nameplateMaxDistance`)](#nameplate-distance-nameplatemaxdistance)
  - [Which units have nameplates](#which-units-have-nameplates)
  - [Class-coloured friendly names (`nameplateUseClassColorForFriendlyPlayerUnitNames`)](#class-coloured-friendly-names-nameplateuseclasscolorforfriendlyplayerunitnames)
  - [Nameplate stacking (`nameplateStackingTypes`)](#nameplate-stacking-nameplatestackingtypes)
  - [`C_NamePlate.SetNamePlateSize(width, height)` / `GetNamePlateSize()`](#c_nameplatesetnameplatesizewidth-height--getnameplatesize)
  - [`C_NamePlateManager.SetNamePlateHitTestInsets(type, left, right, top, bottom)` / `GetNamePlateHitTestInsets(type)`](#c_nameplatemanagersetnameplatehittestinsetstype-left-right-top-bottom--getnameplatehittestinsetstype)
  - [`NAME_PLATE_CREATED` / `NAME_PLATE_UNIT_ADDED` / `NAME_PLATE_UNIT_REMOVED` events](#name_plate_created--name_plate_unit_added--name_plate_unit_removed-events)
- [New Items](#new-items)
  - [`C_NewItems.IsNewItem(containerIndex, slotIndex)`](#c_newitemsisnewitemcontainerindex-slotindex)
  - [`C_NewItems.RemoveNewItem(containerIndex, slotIndex)`](#c_newitemsremovenewitemcontainerindex-slotindex)
  - [`C_NewItems.ClearAll()`](#c_newitemsclearall)
  - [`BAG_NEW_ITEMS_UPDATED` event](#bag_new_items_updated-event)
- [Numbers](#numbers)
  - [`BreakUpLargeNumbers(number[, natural])`](#breakuplargenumbersnumber-natural)
  - [`AbbreviateNumbers(number[, options])`](#abbreviatenumbersnumber-options)
  - [`AbbreviateLargeNumbers(number[, options])`](#abbreviatelargenumbersnumber-options)
  - [`C_StringUtil.GetDefaultAbbreviationBreakpoints([locale])`](#c_stringutilgetdefaultabbreviationbreakpointslocale)
- [Player Info](#player-info)
  - [`C_PlayerInfo.CanUseItem(item)`](#c_playerinfocanuseitemitem)
  - [`C_PlayerInfo.GetAlternateFormInfo()`](#c_playerinfogetalternateforminfo)
  - [`C_Glue.IsOnGlueScreen()`](#c_glueisongluescreen)
  - [`GetSheathState()`](#getsheathstate)
  - [`GetShapeshiftFormID()`](#getshapeshiftformid)
  - [`GetAverageItemLevel()`](#getaverageitemlevel)
  - [`PLAYER_AVG_ITEM_LEVEL_UPDATE` event](#player_avg_item_level_update-event)
- [Quest Log](#quest-log)
  - [`C_QuestLog.GetQuestIDForLogIndex(questLogIndex)`](#c_questloggetquestidforlogindexquestlogindex)
  - [`C_QuestLog.ReadyForTurnIn(questID)`](#c_questlogreadyforturninquestid)
  - [`C_QuestLog.GetTitleForQuestID(questID)`](#c_questloggettitleforquestidquestid)
  - [`C_QuestLog.RequestLoadQuestByID(questID)`](#c_questlogrequestloadquestbyidquestid)
  - [`C_QuestLog.IsQuestFlaggedCompleted(questID)`](#c_questlogisquestflaggedcompletedquestid)
  - [`C_QuestLog.GetAllCompletedQuestIDs()`](#c_questloggetallcompletedquestids)
- [Regions](#regions)
  - [`Region:SetShown([shown])`](#regionsetshownshown)
  - [`Region:GetSourceLocation()`](#regiongetsourcelocation)
  - [`GetSourceLocation()`](#getsourcelocation)
  - [`AddSourceLocationExclude(fileName)`](#addsourcelocationexcludefilename)
  - [`Region:GetDebugName([preferParentKey])`](#regiongetdebugnamepreferparentkey)
  - [`Region:IsForbidden()` / `CanAccessObject(object)`](#regionisforbidden--canaccessobjectobject)
  - [`C_Widget.IsWidget(value)` / `IsFrameWidget(value)` / `IsRenderableWidget(value)`](#c_widgetiswidgetvalue--isframewidgetvalue--isrenderablewidgetvalue)
- [Reputation](#reputation)
  - [`GetFactionIDByIndex(factionIndex)`](#getfactionidbyindexfactionindex)
  - [`C_Reputation.GetFactionDataByIndex(factionSortIndex)`](#c_reputationgetfactiondatabyindexfactionsortindex)
  - [`C_Reputation.GetWatchedFactionData()`](#c_reputationgetwatchedfactiondata)
  - [`C_Reputation.SetWatchedFactionByID(factionID)`](#c_reputationsetwatchedfactionbyidfactionid)
  - [`C_Reputation.GetFactionStandings()`](#c_reputationgetfactionstandings)
  - [`C_Reputation.GetLastStandingChange()`](#c_reputationgetlaststandingchange)
  - [`FACTION_STANDING_CHANGED` event](#faction_standing_changed-event)
  - [`FactionData` table shape](#factiondata-table-shape)
- [Secure Calls](#secure-calls)
  - [`securecallfunction(func, ...)`](#securecallfunctionfunc-)
  - [`securecallmethod(object, method, ...)`](#securecallmethodobject-method-)
  - [`secureexecuterange(tbl, func, ...)`](#secureexecuterangetbl-func-)
- [Soft Targeting](#soft-targeting)
  - [Soft interact (`softinteract` / `anyinteract`)](#soft-interact-softinteract--anyinteract)
  - [Soft enemy and soft friend (`softenemy` / `softfriend` / `anyenemy` / `anyfriend`)](#soft-enemy-and-soft-friend-softenemy--softfriend--anyenemy--anyfriend)
  - [Loose targets and `SoftTargetForce`](#loose-targets-and-softtargetforce)
    - [`IsTargetLoose()`](#istargetloose)
  - [Spells and attacks](#spells-and-attacks)
  - [Soft-target visuals](#soft-target-visuals)
  - [`C_PlayerInteractionManager.InteractUnit(unit [, exactMatch [, looseTargeting]])`](#c_playerinteractionmanagerinteractunitunit--exactmatch--loosetargeting)
  - [Bindings (`INTERACTTARGET` / `INTERACTMOUSEOVER`)](#bindings-interacttarget--interactmouseover)
  - [`PLAYER_SOFT_ENEMY_CHANGED` / `PLAYER_SOFT_FRIEND_CHANGED` events](#player_soft_enemy_changed--player_soft_friend_changed-events)
  - [`PLAYER_SOFT_INTERACT_CHANGED` event](#player_soft_interact_changed-event)
  - [`PLAYER_SOFT_TARGET_INTERACTION` event](#player_soft_target_interaction-event)
- [Sound](#sound)
  - [`PlaySound(soundKitID [, channel, forceNoDuplicates, runFinishCallback])`](#playsoundsoundkitid-channel-forcenoduplicates-runfinishcallback)
  - [`SOUNDKIT`](#soundkit)
  - [`C_Sound.PlaySound(soundKitID [, channel, forceNoDuplicates, runFinishCallback])`](#c_soundplaysoundsoundkitid-channel-forcenoduplicates-runfinishcallback)
  - [`C_Sound.PlaySoundWithOptions(params)`](#c_soundplaysoundwithoptionsparams)
  - [`C_Sound.IsPlaying(soundHandle)`](#c_soundisplayingsoundhandle)
  - [`C_Sound.GetSoundScaledVolume(soundHandle)`](#c_soundgetsoundscaledvolumesoundhandle)
  - [`C_Sound.PlayItemSound(soundType, item)`](#c_soundplayitemsoundsoundtype-item)
  - [`C_Sound.PlayVocalErrorSound(vocalErrorSoundID)`](#c_soundplayvocalerrorsoundvocalerrorsoundid)
  - [`MuteSoundFile(file)` / `UnmuteSoundFile(file)`](#mutesoundfilefile--unmutesoundfilefile)
  - [`C_Sound.GetRecentSoundFiles()`](#c_soundgetrecentsoundfiles)
- [Spell](#spell)
  - [`IsPlayerSpell(spellID)`](#isplayerspellspellid)
  - [`C_Spell.DoesSpellExist(spellIdentifier)`](#c_spelldoesspellexistspellidentifier)
  - [`C_Spell.CancelSpellByID(spellID)`](#c_spellcancelspellbyidspellid)
  - [`C_Spell.GetSpellInfo(spellIdentifier)`](#c_spellgetspellinfospellidentifier)
  - [`C_Spell.GetSpellName(spellIdentifier)`](#c_spellgetspellnamespellidentifier)
  - [`C_Spell.GetSpellSubtext(spellIdentifier)`](#c_spellgetspellsubtextspellidentifier)
  - [`C_Spell.GetSpellDescription(spellIdentifier)`](#c_spellgetspelldescriptionspellidentifier)
  - [`C_Spell.GetSpellLink(spellIdentifier[, glyphID])`](#c_spellgetspelllinkspellidentifier-glyphid)
  - [`C_Spell.GetSpellTexture(spellIdentifier)`](#c_spellgetspelltexturespellidentifier)
  - [`C_Spell.GetSpellPowerCost(spellIdentifier)`](#c_spellgetspellpowercostspellidentifier)
  - [`C_Spell.IsSpellHarmful` / `IsSpellHelpful`](#c_spellisspellharmfulspellidentifier--isspellhelpfulspellidentifier)
  - [`C_Spell.IsSelfBuff(spellID)`](#c_spellisselfbuffspellid)
  - [`CanDualWield()`](#candualwield)
  - [`GetSpellBaseCooldown(spell)`](#getspellbasecooldownspell)
  - [`C_Spell.GetSpellCooldown` / `GetSpellCooldownDuration`](#c_spellgetspellcooldownspellidentifier--getspellcooldowndurationspellidentifier--ignoregcd)
  - [Ground spells at a unit or the cursor](#ground-spells-at-a-unit-or-the-cursor)
- [Status Bar](#status-bar)
  - [`StatusBar` fill methods](#statusbar-fill-methods)
  - [`StatusBar` easing](#statusbar-easing)
  - [`StatusBar` timer](#statusbar-timer)
- [String Util](#string-util)
  - [`C_StringUtil.CreateNumericRuleFormatter()`](#c_stringutilcreatenumericruleformatter)
  - [`C_StringUtil.CreateAbbreviatedNumberFormatter()`](#c_stringutilcreateabbreviatednumberformatter)
  - [`C_StringUtil.CreateSecondsFormatter()`](#c_stringutilcreatesecondsformatter)
  - [`C_StringUtil.EscapeDecimalNonPrintables(text)`](#c_stringutilescapedecimalnonprintablestext)
  - [`C_StringUtil.EscapeLuaFormatString(text)`](#c_stringutilescapeluaformatstringtext)
  - [`C_StringUtil.EscapeLuaPatterns(text)`](#c_stringutilescapeluapatternstext)
  - [`C_StringUtil.EscapeQuotedCodes(text)`](#c_stringutilescapequotedcodestext)
  - [`C_StringUtil.FloorToNearestString(number)`](#c_stringutilfloortoneareststringnumber)
  - [`C_StringUtil.RoundToNearestString(number)`](#c_stringutilroundtoneareststringnumber)
  - [`C_StringUtil.TruncateWhenZero(number)`](#c_stringutiltruncatewhenzeronumber)
  - [`C_StringUtil.RemoveContiguousSpaces(text, maxAllowedSpaces)`](#c_stringutilremovecontiguousspacestext-maxallowedspaces)
  - [`C_StringUtil.WrapString(infix[, prefix, suffix])`](#c_stringutilwrapstringinfix-prefix-suffix)
  - [`C_StringUtil.StripHyperlinks(text[, ...])`](#c_stringutilstriphyperlinkstext-maintaincolor-maintainbrackets-stripnewlines-maintainatlases-maintaintextures)
  - [`C_StringUtil.StripTextureMarkupForLooseFiles(text)`](#c_stringutilstriptexturemarkupforloosefilestext)
- [Swing Timer](#swing-timer)
  - [`C_SwingTimer.EnableRangeCheck(swingType, enable)`](#c_swingtimerenablerangecheckswingtype-enable)
  - [`C_SwingTimer.IsTargetWithinSwingRange(swingType)`](#c_swingtimeristargetwithinswingrangeswingtype)
  - [`Enum.PlayerSwingType`](#enumplayerswingtype)
- [Table Inspector](#table-inspector)
  - [`/tinspect [expression]`](#tinspect-expression)
  - [`DisplayTableInspectorWindow(table [, title [, callback]])`](#displaytableinspectorwindowtable--title--callback)
- [Talent](#talent)
  - [`GetTalentSpellID(tabIndex, talentIndex[, isInspect, isPet, groupIndex, rank])`](#gettalentspellidtabindex-talentindex-isinspect-ispet-groupindex-rank)
  - [`GetTalentIDByIndex(tabIndex, talentIndex[, isInspect, isPet, groupIndex])`](#gettalentidbyindextabindex-talentindex-isinspect-ispet-groupindex)
- [Textures](#textures)
  - [`Frame:CreateMaskTexture([name[, layer[, inherits]]])`](#framecreatemasktexturename-layer-inherits)
  - [`Texture:AddMaskTexture(mask)`](#textureaddmasktexturemask)
  - [`Texture:RemoveMaskTexture(mask)`](#textureremovemasktexturemask)
  - [`Texture:GetNumMaskTextures()`](#texturegetnummasktextures)
  - [`Texture:GetMaskTexture(index)`](#texturegetmasktextureindex)
  - [`Texture:SetMask(file)`](#texturesetmaskfile)
  - [`Texture:SetDesaturation(amount)` / `Texture:GetDesaturation()`](#texturesetdesaturationamount--texturegetdesaturation)
  - [`Texture:SetColorTexture(colorR, colorG, colorB [, a])`](#texturesetcolortexturecolorr-colorg-colorb--a)
  - [`Texture:GetTextureFilePath()`](#texturegettexturefilepath)
  - [`GetTextureInfo(texture)`](#gettextureinfotexture)
  - [`TextureInfoGeneratorMixin`](#textureinfogeneratormixin)
- [Time](#time)
  - [`GetServerTime()`](#getservertime)
  - [`GetTickTime()`](#getticktime)
  - [`C_DateAndTime.GetCurrentCalendarTime()`](#c_dateandtimegetcurrentcalendartime)
  - [`C_DateAndTime.GetCalendarTimeFromEpoch(epoch)`](#c_dateandtimegetcalendartimefromepochepoch)
  - [`C_DateAndTime.AdjustTimeByDays(t, days)` / `AdjustTimeByMinutes(t, minutes)`](#c_dateandtimeadjusttimebydayst-days--adjusttimebyminutest-minutes)
  - [`C_DateAndTime.CompareCalendarTime(lhs, rhs)`](#c_dateandtimecomparecalendartimelhs-rhs)
  - [`C_DateAndTime.GetSecondsUntilDailyReset()`](#c_dateandtimegetsecondsuntildailyreset)
  - [`C_DateAndTime.GetServerTimeLocal()`](#c_dateandtimegetservertimelocal)
- [Timer](#timer)
  - [`C_Timer.After(seconds, callback)`](#c_timerafterseconds-callback)
  - [`C_Timer.NewTimer(seconds, callback)`](#c_timernewtimerseconds-callback)
  - [`C_Timer.NewTicker(seconds, callback[, iterations])`](#c_timernewtickerseconds-callback-iterations)
  - [`C_FunctionContainers.CreateCallback(func)`](#c_functioncontainerscreatecallbackfunc)
- [Tooltip](#tooltip)
  - [`GameTooltip:HasSpell()`](#gametooltiphasspell)
  - [`GameTooltip:HasItem()`](#gametooltiphasitem)
  - [`GameTooltip:HasUnit()`](#gametooltiphasunit)
  - [`GameTooltip:HasGameObject()`](#gametooltiphasgameobject)
  - [`GameTooltip:GetGameObject()`](#gametooltipgetgameobject)
  - [`OnTooltipSetGameObject` script](#ontooltipsetgameobject-script)
  - [`GameTooltip:SetUnitAuraByAuraInstanceID(unit, auraInstanceID[, filter])`](#gametooltipsetunitaurabyaurainstanceidunit-aurainstanceid-filter)
  - [`GameTooltip:SetItemByID(itemID)`](#gametooltipsetitembyiditemid)
  - [`GameTooltip:SetInventoryItemByID(itemID)`](#gametooltipsetinventoryitembyiditemid)
  - [`GameTooltip:SetItemByGUID(itemGUID)`](#gametooltipsetitembyguiditemguid)
  - [`GameTooltip:SetFrameStack([showHidden [, showRegions [, highlightIndexChanged]]])`](#gametooltipsetframestackshowhidden--showregions--highlightindexchanged)
  - [`/fstack [showHidden [showRegions [showAnchors]]]`](#fstack-showhidden-showregions-showanchors)
- [UI Color](#ui-color)
  - [`C_UIColor.GetColors()`](#c_uicolorgetcolors)
- [Unit](#unit)
  - [`UnitClassID(unit)`](#unitclassidunit)
  - [`UnitRaceID(unit)`](#unitraceidunit)
  - [`UnitRaceBase(unit)`](#unitracebaseunit)
  - [`UnitPosition(unit)`](#unitpositionunit)
  - [`UnitDistanceSquared(unit)`](#unitdistancesquaredunit)
  - [`UnitHealthMissing(unit)`](#unithealthmissingunit)
  - [`UnitPowerMissing(unit[, powerType[, unmodified]])`](#unitpowermissingunit-powertype-unmodified)
  - [`UnitHealthPercent(unit [, usePredicted, curve])`](#unithealthpercentunit--usepredicted-curve)
  - [`UnitPowerPercent(unitToken [, powerType, unmodified, curve])`](#unitpowerpercentunittoken--powertype-unmodified-curve)
  - [`UnitTokenFromGUID(guid)`](#unittokenfromguidguid)
  - [`UnitNameFromGUID(guid)`](#unitnamefromguidguid)
  - [`UnitCreatedBySpell(unit)`](#unitcreatedbyspellunit)
  - [`UnitSubName(unit)`](#unitsubnameunit)
  - [`UnitOwnerGUID(unit)`](#unitownerguidunit)
  - [`UnitCreatureID(unit)`](#unitcreatureidunit)
  - [`UnitCreatureTypeID(unit)`](#unitcreaturetypeidunit)
  - [`UnitHasIncomingResurrection(unit)`](#unithasincomingresurrectionunit)
  - [`UnitSpellTargetName(unit)` / `UnitSpellTargetClass(unit)`](#unitspelltargetnameunit--unitspelltargetclassunit)
  - [`UnitShouldDisplaySpellTargetName(unit)` / `PlayerIsSpellTarget(unit)`](#unitshoulddisplayspelltargetnameunit--playerisspelltargetunit)
  - [`UnitGUID("player")`](#unitguidplayer)
  - [`GetPlayerInfoByGUID(guid)`](#getplayerinfobyguidguid)
  - [`UnitThreatPercentageOfLead(unit, mobGUID)`](#unitthreatpercentageofleadunit-mobguid)
  - [`UnitThreatLeadSituation(unit, mobGUID)`](#unitthreatleadsituationunit-mobguid)
- [Unit Auras](#unit-auras)
  - [Filters](#filters)
  - [`C_UnitAuras.GetAuraDataByIndex(unit, index[, filter])`](#c_unitaurasgetauradatabyindexunit-index-filter)
  - [`C_UnitAuras.GetBuffDataByIndex(unit, index[, filter])` / `GetDebuffDataByIndex(unit, index[, filter])`](#c_unitaurasgetbuffdatabyindexunit-index-filter--getdebuffdatabyindexunit-index-filter)
  - [`C_UnitAuras.GetAuraSlots(unit[, filter[, maxSlots[, continuationToken]]])`](#c_unitaurasgetauraslotsunit-filter-maxslots-continuationtoken)
  - [`C_UnitAuras.GetAuraDataBySlot(unit, slot)` / `UnitAuraBySlot(unit, slot)`](#c_unitaurasgetauradatabyslotunit-slot--unitaurabyslotunit-slot)
  - [`C_UnitAuras.GetUnitAuraBySpellID(unit, spellID[, filter])`](#c_unitaurasgetunitaurabyspellidunit-spellid-filter)
  - [`C_UnitAuras.GetPlayerAuraBySpellID(spellID)`](#c_unitaurasgetplayeraurabyspellidspellid)
  - [`C_UnitAuras.GetUnitAuras(unit, filter[, maxCount[, sortRule[, sortDirection]]])`](#c_unitaurasgetunitaurasunit-filter-maxcount-sortrule-sortdirection)
  - [`C_UnitAuras.GetAuraDispelTypeColor(type)`](#c_unitaurasgetauradispeltypecolortype)
  - [Aura instance IDs](#aura-instance-ids)
  - [`UNIT_AURA_DELTA`](#unit_aura_delta)
  - [`AuraData` table shape](#auradata-table-shape)
- [Voice Chat](#voice-chat)
  - [`C_VoiceChat.GetTtsVoices()` / `GetRemoteTtsVoices()`](#c_voicechatgetttsvoices--getremotettsvoices)
  - [`C_VoiceChat.SpeakText(voiceID, text, rate, volume [, overlap])`](#c_voicechatspeaktextvoiceid-text-rate-volume--overlap)
  - [`C_VoiceChat.StopSpeakingText()`](#c_voicechatstopspeakingtext)
  - [`C_TTSSettings`](#c_ttssettings)
- [XML Templates](#xml-templates)
  - [`mixin="Name, ..."`](#mixinname-)
  - [`<KeyValues>`](#keyvalues)
  - [`<Scripts>` `method="Name"`](#scripts-methodname)
  - [`parentArray="Name"`](#parentarrayname)
  - [`<Anchor relativeKey="$parent.Key">`](#anchor-relativekeyparentkey)
  - [`<Scripts>` `inherit="prepend"` / `inherit="append"`](#scripts-inheritprepend--inheritappend)
  - [`DoesTemplateExist(templateName)` / `C_XMLUtil.DoesTemplateExist(templateName)`](#doestemplateexisttemplatename--c_xmlutildoestemplateexisttemplatename)
  - [`C_XMLUtil.GetTemplateInfo(templateName)`](#c_xmlutilgettemplateinfotemplatename)
  - [`C_XMLUtil.GetTemplates()`](#c_xmlutilgettemplates)
- [Globals](#globals)
  - [`LE_EXPANSION_*`](#le_expansion_)
  - [`LE_PARTY_CATEGORY_*`](#le_party_category_)
- [Behavioral extensions](#behavioral-extensions)
  - [`GetItemInfo` — auto cache warmup](#getiteminfo--auto-cache-warmup)
  - [`GameTooltip:SetSpellByID` — works for unknown spells](#gametooltipsetspellbyid--works-for-unknown-spells)
  - [`GetCursorInfo` — spellID for a spell](#getcursorinfo--spellid-for-a-spell)
  - [Copy and paste keep every character](#copy-and-paste-keep-every-character)
- [Argument shapes](#argument-shapes)
  - [`itemLocation`](#itemlocation)

---

## Action Bar

An action slot is a number from `1` to `144`. Slots `1` to `120` are the
six pages of the main bar and the bonus bars, `121` to `132` are the bar a
vehicle, a possessed unit or a special form gives you, and `133` to `144`
are the totem bar.

### `C_ActionBar` action reads

Each function below takes the slot as `actionID`. A missing argument, or
one that is not a number from `0` to `4294967295`, raises the usage error.
For a slot outside `1` to `144`, a function returns nothing unless its
row says otherwise.

| Function | Returns |
|---|---|
| `C_ActionBar.HasAction(actionID)` | `true` when the slot holds an action. A macro that was deleted does not count |
| `C_ActionBar.GetActionTexture(actionID)` | the icon's texture path; `nil` for an empty slot |
| `C_ActionBar.GetActionText(actionID)` | the name of the slot's macro or equipment set; nothing for any other action |
| `C_ActionBar.UsesActionText(actionID)` | `true` when the slot holds a macro or an equipment set |
| `C_ActionBar.GetSpell(actionID)` | the spell the slot casts: its spell, its macro's spell, its item's use spell or its pet spell. `0` for none, and for a slot outside `1` to `144` |
| `C_ActionBar.IsItemAction(actionID)` | `true` when the slot holds an item, or a macro that shows an item |
| `C_ActionBar.GetItemActionOnEquipSpellID(actionID)` | the first spell the slot's item gives while you wear it; `nil` when there is none, the item is not cached yet, or the slot is outside `1` to `144` |
| `C_ActionBar.GetActionUseCount(actionID)` | how many of the slot's item you carry; `0` when the slot has no item |
| `C_ActionBar.GetActionDisplayCount(actionID [, maxDisplayCount, replacementString])` | the count text an action button shows (see below) |
| `C_ActionBar.GetActionCharges(actionID)` | a `SpellChargeInfo` table. No action has charges: `currentCharges`, `maxCharges`, `cooldownStartTime` and `cooldownDuration` are `0`, `chargeModRate` is `1`, `isActive` is `false` |
| `C_ActionBar.GetActionChargeDuration(actionID)` | a [duration object](#duration) of zero length |
| `C_ActionBar.GetActionCooldown(actionID)` | a [`SpellCooldownInfo`](#c_spellgetspellcooldownspellidentifier--getspellcooldowndurationspellidentifier--ignoregcd) table: the cooldown of the slot's item, or else of the spell it casts. An item's cooldown has no `activeCategory`, `timeUntilEndOfStartRecovery` or `isOnGCD` |
| `C_ActionBar.GetActionCooldownDuration(actionID [, ignoreGCD])` | the same cooldown as a duration object. It has zero length when the cooldown is not active, or when `ignoreGCD` is `true` and the cooldown is the global cooldown |
| `C_ActionBar.IsUsableAction(actionID)` | `isUsable, isLackingResources`. `isUsable` is `true` when you can use the action now. `isLackingResources` is `true` when only your mana, rage, energy or runic power stops you |
| `C_ActionBar.IsActionInRange(actionID [, target])` | `true` or `false` for whether `target` is in range of the action. Without `target`, the macro's unit or your target is used. `nil` when there is no answer, for example with no target or an action that has no range. `target` is a unit token; any type but a string or a number raises the usage error |
| `C_ActionBar.HasRangeRequirements(actionID)` | `true` when the action's spell has a minimum or a maximum range |
| `C_ActionBar.IsCurrentAction(actionID)` | `true` while the action is in progress: its spell is cast or waits for a target, its item is in use, auto attack is on, or its pet mode or order is set |
| `C_ActionBar.IsAutoRepeatAction(actionID)` | `true` while the action's spell repeats, for example Auto Shot |
| `C_ActionBar.IsAttackAction(actionID)` | `true` when the action is the melee Attack |
| `C_ActionBar.IsEquippedAction(actionID)` | `true` when you wear the action's item |
| `C_ActionBar.IsConsumableAction(actionID)` | `true` when using the action uses up something: ammunition, a thrown weapon, an item's last charge, or a reagent |
| `C_ActionBar.IsStackableAction(actionID)` | `true` when the action's item stacks |
| `C_ActionBar.GetActionAutocast(actionID)` | `autocastAllowed, autocastEnabled` for a pet spell on the slot; `false, false` for any other action |
| `C_ActionBar.IsHelpfulAction(actionID, useNeutral)`, `C_ActionBar.IsHarmfulAction(actionID, useNeutral)` | `true` when the spell of a spell or item action is cast at friends (helpful) or at enemies (harmful). `IsHarmfulAction` also counts the Attack action and the repeating ranged attacks (Auto Shot, Shoot). When `useNeutral` is `true`, a spell that is neither also counts. `useNeutral` is required. `false` for a slot outside `1` to `144` |

`GetActionDisplayCount` shows a count for a consumable action, a stacking
item, or an action with no item that has a count. Above `maxDisplayCount`
(default `9999`) it shows `replacementString` (default `"*"`) instead. Any
other action shows `""`. `maxDisplayCount` must be a whole number and
`replacementString` a string or a number, else the call raises the usage
error.

```lua
local actionID = 1
if C_ActionBar.HasAction(actionID) then
    icon:SetTexture(C_ActionBar.GetActionTexture(actionID))
    count:SetText(C_ActionBar.GetActionDisplayCount(actionID))
    local isUsable, isLackingResources = C_ActionBar.IsUsableAction(actionID)
    icon:SetVertexColor(isUsable and 1 or 0.4, isUsable and 1 or 0.4, isLackingResources and 1 or 0.4)
end
```

The loss-of-control cooldown of an action is in
[Loss of Control](#loss-of-control-on-a-spell-or-action).

### `C_ActionBar` pages and bonus bars

| Function | Returns |
|---|---|
| `C_ActionBar.GetActionBarPage()` | the main bar page you chose, `1` to `6`. A bonus bar or the vehicle bar does not change it |
| `C_ActionBar.SetActionBarPage(pageIndex)` | nothing. Shows page `pageIndex` and fires `ACTIONBAR_PAGE_CHANGED` when the page changes. A page outside `1` to `6` raises an error. Addon code cannot change the page in combat |
| `C_ActionBar.GetBonusBarOffset()` | `0` with no bonus bar, `1` to `4` for a stance or form bar, `5` for the vehicle or possess bar |
| `C_ActionBar.HasBonusActionBar()` | `true` when `GetBonusBarOffset()` is not `0` |
| `C_ActionBar.IsPossessBarVisible()` | `true` while you possess a unit, other than by entering a vehicle |
| `C_ActionBar.GetBonusBarIndex()` | the page of the bonus bar, `7` to `11`; `0` with no bonus bar |
| `C_ActionBar.GetVehicleBarIndex()`, `C_ActionBar.GetTempShapeshiftBarIndex()`, `C_ActionBar.GetOverrideBarIndex()` | `11`: the vehicle, possess, form and override bars all use slots `121` to `132` |
| `C_ActionBar.GetMultiCastBarIndex()` | `12`: the totem bar, slots `133` to `144` |
| `C_ActionBar.GetExtraBarIndex()` | `19`. No action slots belong to it, and there is never an extra bar |
| `C_ActionBar.HasVehicleActionBar()` | `true` while a vehicle or a possessed unit gives you its abilities |
| `C_ActionBar.HasTempShapeshiftActionBar()` | `true` while your form gives you a bar of its own abilities |
| `C_ActionBar.HasOverrideActionBar()` | `true` while a spell set replaces your bar |
| `C_ActionBar.HasExtraActionBar()` | always `false` |
| `C_ActionBar.GetOverrideBarSkin()` | always `nil` |
| `C_ActionBar.ShouldOverrideBarShowHealthBar()`, `C_ActionBar.ShouldOverrideBarShowManaBar()` | always `false` |

To show the bar that is active, read the slots of its page: page `p`
holds slots `(p - 1) * 12 + 1` to `p * 12`.

### Special bar events

| Event | Payload | Fires |
|---|---|---|
| `UPDATE_POSSESS_BAR` | *(none)* | When you start or stop possessing a unit |
| `UPDATE_VEHICLE_ACTIONBAR` | *(none)* | Each time the vehicle and possess bar is updated, for example when you enter or leave a vehicle or change seats |
| `UPDATE_OVERRIDE_ACTIONBAR`, `UPDATE_EXTRA_ACTIONBAR` | *(none)* | Once at the end of a frame in which the spell set that replaces your bar changed |

The events fire only while you are in the world.

### Range and usable events

`C_ActionBar.EnableActionRangeCheck(actionID, enable)` turns
`ACTION_RANGE_CHECK_UPDATE` on (`enable` `true`) or off (`false`) for an
action slot. Each call with `true` counts, so call it once for each button
that shows the slot, and once with `false` as each button stops. After a
call with `true` the event fires once for the slot, changed or not, so the
button gets its first state. Both arguments are required; a slot outside
`1` to `144` is ignored.

| Event | Payload | Fires |
|---|---|---|
| `ACTION_RANGE_CHECK_UPDATE` | `slot, isInRange, checksRange` | When an enabled slot goes in or out of range of its target, or a range check stops or starts being possible. `isInRange` has no meaning when `checksRange` is `false`, for example with no target |
| `ACTION_USABLE_CHANGED` | `changes` | When the game refreshes which actions you can use and one or more changed, just before `ACTIONBAR_UPDATE_USABLE`. `changes` is a list of tables `{ slot, usable, noMana }`, one for each changed slot. `usable` is `true` when you can use the action now; `noMana` is `true` when only your mana, rage, energy or runic power stops you |

```lua
local frame = CreateFrame("Frame")
frame:RegisterEvent("ACTION_RANGE_CHECK_UPDATE")
frame:SetScript("OnEvent", function(_, _, slot, isInRange, checksRange)
    local color = (checksRange and not isInRange) and 0.5 or 1
    buttons[slot].icon:SetVertexColor(1, color, color)
end)
C_ActionBar.EnableActionRangeCheck(1, true)
```

### Action bar globals

These globals call the `C_ActionBar` function of the same name and
return its result: `IsItemAction`, `GetBonusBarIndex`, `GetExtraBarIndex`,
`GetMultiCastBarIndex`, `GetOverrideBarIndex`, `GetOverrideBarSkin`,
`GetTempShapeshiftBarIndex`, `GetVehicleBarIndex`, `HasBonusActionBar`,
`HasExtraActionBar`, `HasOverrideActionBar`, `HasTempShapeshiftActionBar`
and `HasVehicleActionBar`. `GetActionCharges(actionID)` returns the fields
of `C_ActionBar.GetActionCharges` in order: `currentCharges, maxCharges,
cooldownStartTime, cooldownDuration, chargeModRate`.

### `ActionButtonUseKeyDown`

A setting for the action-bar key bindings: the main bar, the side and
bottom bars, the vehicle bar, the totem bar and the pet bar. `1` uses the
action when the key is pressed. `0` (the default) uses it when the key is
released. Mouse clicks always use the action when the button is released.

```
/console ActionButtonUseKeyDown 1
```

### `C_ActionBar` spell and pet action search

`spellID` is a spell ID, name or link. A missing argument, or one of
another type, raises the usage error. A slot holds a spell when it is the
spell itself, or a macro that casts the spell. An item that casts the
spell does not count.

| Function | Returns |
|---|---|
| `C_ActionBar.FindSpellActionButtons(spellID)` | a table of the action slots that hold the spell; nothing when no slot does |
| `C_ActionBar.HasSpellActionButtons(spellID)` | `true` when an action slot holds the spell |
| `C_ActionBar.IsOnBarOrSpecialBar(spellID)` | `true` when an action slot holds the spell, or the spell is on the stance or form bar |
| `C_ActionBar.GetPetActionPetBarIndices(petActionID)` | a table of the pet bar slots, `1` to `10`, that hold the pet action; nothing when none does or you have no pet. `petActionID` is the pet action's ID: for a pet spell, `0x01000000 + spellID`. Its autocast state does not count |
| `C_ActionBar.HasPetActionPetBarIndices(petActionID)` | `true` when a pet bar slot holds the pet action |
| `C_ActionBar.FindPetActionButtons(petActionID)`, `C_ActionBar.HasPetActionButtons(petActionID)` | nothing, and `false`: pet actions are found only on the pet bar |
| `C_ActionBar.IsAutoCastPetAction(slotID)`, `C_ActionBar.IsEnabledAutoCastPetAction(slotID)` | always `false`. Use `GetActionAutocast` for a pet spell on an action slot |
| `C_ActionBar.ToggleAutoCastPetAction(slotID)` | nothing; it changes nothing |
| `C_ActionBar.IsEquippedGearOutfitAction(slotID)` | always `false`: no action is a gear outfit |

`petActionID` must be a number from `0` to `4294967295`, and `slotID` an
action slot number, else the call raises the usage error.

```lua
local slots = C_ActionBar.FindSpellActionButtons(133) -- Fireball
if slots then
    for _, slot in ipairs(slots) do
        print("Fireball is on action slot", slot)
    end
end
```

---

## AddOns

Every `C_AddOns` function below takes an addon as `name`: the addon's
folder name, or an index from `1` to `GetNumAddOns()`. Blizzard addons
can only be named, because the index range covers the AddOns list, which
does not include them. An unknown name is not an error. An index out of
range raises
`bad argument #1 to '?' (Invalid index 99. AddOn index must be in the range of 1 to 12 - <usage>)`,
and any other value, `nil` included, raises the function's usage error.

### `C_AddOns.GetAddOnLocalTable(name)`

Returns the addon's private namespace table: the table the addon's own
files receive as their second `...` value, in the
`local addOnName, addon = ...` idiom. Other addons can then read its
shared state without a global.

```lua
-- Inside MyAddon's own files:
local addOnName, addon = ...
addon.shared = { greeting = "hi" }

-- From any other addon, after MyAddon has loaded:
local t = C_AddOns.GetAddOnLocalTable("MyAddon")
print(t.shared.greeting)   -- "hi"
```

The addon must opt in with the TOC line `## AllowAddOnTableAccess: 1`.
Without it, or with the value `0`, the call returns nothing, even for a
loaded addon. The line goes with the other `##` lines, in any order:

```
## Interface: 30300
## Title: MyAddon
## AllowAddOnTableAccess: 1
MyAddon.lua
```

Returns nothing for:

- an unknown addon name
- a loaded addon whose TOC doesn't declare `AllowAddOnTableAccess: 1`
- a load-on-demand addon that hasn't loaded yet

Names are case-insensitive: `C_AddOns.GetAddOnLocalTable("MYADDON")`
finds a folder named `MyAddon`.

### `C_AddOns.IsAddOnLoaded(name)`

Returns two booleans for an addon: `loadedOrLoading`, then `loaded`.

```lua
local loadedOrLoading, loaded = C_AddOns.IsAddOnLoaded("Blizzard_AuctionUI")
if not loadedOrLoading then
    LoadAddOn("Blizzard_AuctionUI")
end
```

`loadedOrLoading` turns `true` as soon as the addon starts loading, so
it is already `true` inside the addon's own files; `loaded` turns `true`
once it has finished, just before its `ADDON_LOADED` fires. Both are `false` for an addon that isn't installed.

### `C_AddOns.GetAddOnOptionalDependencies(name)`

Returns the addons listed in an addon's `## OptionalDeps` TOC line, as
separate return values in the order they appear.

```lua
-- ## OptionalDeps: Ace3, LibSharedMedia-3.0
local deps = { C_AddOns.GetAddOnOptionalDependencies("MyAddon") }
-- deps = { "Ace3", "LibSharedMedia-3.0" }
```

Returns nothing for an addon without optional dependencies or one that
isn't installed. The required list (`## Dependencies`) comes from the
stock `GetAddOnDependencies`.

---

## Buttons

### `Button:SetEnabled([enabled])`

Enables the button when `enabled` is true, and disables it when `enabled` is
false, `nil` or missing. Any value other than `false` and `nil` counts as
true. This works on buttons and check buttons.

```lua
acceptButton:SetEnabled(GetMoney() >= cost)
nextPageButton:SetEnabled(page < numPages)
```

It does what `Enable` and `Disable` do: when the state changes, the button's
`OnEnable` or `OnDisable` script runs. A protected button obeys the same rules
as `Enable` and `Disable`: during combat, addon code cannot enable or disable
it, and the attempt raises `ADDON_ACTION_BLOCKED`.

---

## Camera

### Field of view (`cameraFov`)

The CVar `cameraFov` sets the camera's field of view in degrees, from `50`
to `90` (default `90`). A value below `50` is set to `50`, and a value
above `90` is set to `90`. A change shows at once. The value is saved with
your settings.

```lua
SetCVar("cameraFov", 75)
```

### Indirect visibility (`cameraIndirectVisibility`)

When something comes between the camera and your character, the camera
moves in front of it. With `cameraIndirectVisibility` set to `1`, the
camera first looks for a clear view around the thing in the way. It tries
four points near your character: above, to the left, to the right, and low
down. If your character can be seen around the obstacle from the camera's
full distance, the camera stays at that distance. So a pole, a tree or a
doorframe does not pull the camera in.

- `cameraIndirectVisibility`: `0` (default) or `1`.
- `cameraIndirectOffset`: how far, in yards, the points above and to the
  sides are from your character (default `6`). The side points are also
  moved out by your character's scale.

The camera stays at full distance only when the clear view is more than
one yard longer than the shortened one. The point above is not used under
a ceiling.

```lua
SetCVar("cameraIndirectVisibility", 1)
```

---

## Character List

For login-screen code (GlueXML); not available in the world.

### `SaveCharacterOrder(translationTable)`

Saves the order of the character list for the current realm.

- `translationTable` — one entry for each character. Entry `i` is the
  index (as `GetCharacterInfo` takes it) of the character shown at
  position `i`.

Saves nothing unless the table has a valid index for every character.
The list on screen does not change: the order applies the next time the
character list loads, for example after **Change Realm** or after
leaving the world. From then on, `GetCharacterInfo(1)` is the first
character in the saved order, and `SelectCharacter`, `DeleteCharacter`
and `EnterWorld` use the same indices.

The last character that entered the world is selected when the list
loads, also after the order changes. Characters that are not in the
saved order, such as a new character, come after the saved ones.

The order is saved per realm in
`WTF\Account\<ACCOUNT>\character-list-order.txt`.

```lua
-- After a drag-to-reorder: translationTable[i] is the index shown at i.
SaveCharacterOrder(translationTable)
```

---

## Chat Bubbles

### `C_ChatBubbles.GetAllChatBubbles([includeForbidden])`

Returns an array of the chat-bubble frames currently shown in the world —
the speech balloons drawn over a unit's head when it speaks (`/say`,
`/yell`, monster text). Each entry is a real `Frame`, so frame methods
work on it directly. The spoken text lives in a `FontString` region of
the bubble, also stored as `bubble.String`. The bubble has no child
frames, so `bubble:GetChildren()` returns nothing. Read the text from
`bubble.String`, or walk `GetRegions()` for the first `FontString`:

```lua
for _, bubble in ipairs(C_ChatBubbles.GetAllChatBubbles()) do
    print(bubble.String:GetText())
end

for _, bubble in ipairs(C_ChatBubbles.GetAllChatBubbles()) do
    for _, region in ipairs({ bubble:GetRegions() }) do
        if region:GetObjectType() == "FontString" then
            print(region:GetText())
        end
    end
end
```

The result is empty when no bubble is active. A bubble whose owner has
despawned is removed on the engine's next update, so a just-orphaned
bubble can appear for one frame; filter on `bubble:IsShown()` if that
matters.

The bubbles are created by the engine in C++, not through `CreateFrame`,
so they have no name. The first time a bubble is returned it is given its
Lua wrapper on demand; every later call returns the same wrapper object,
so fields you set on a bubble persist across calls.

`includeForbidden` is accepted for signature compatibility and ignored —
every active bubble is returned.

---

## Client

### `CopyToClipboard(text [, removeMarkup])`

Puts `text` on the system clipboard and returns its length in bytes.
`text` must be a string or a number.

With `removeMarkup` set to `true`, escape codes are removed first, the
same way Ctrl+C in an edit box removes them: colors and link markers go,
and the visible text stays. The returned length is then the length of the
text without the codes.

```lua
CopyToClipboard("Hello")                         -- 5
local link = select(2, GetItemInfo(6948))        -- "|cffffffff|Hitem:6948:...|h[Hearthstone]|h|r"
CopyToClipboard(link, true)                      -- clipboard gets "[Hearthstone]"
```

### `FlashClientIcon([briefly])`

Flashes the game's taskbar button to get the player's attention. Nothing
happens when the game window is already in the foreground, or when the
`EnableBlinkApplicationIcon` cvar is `0` (it is `1` by default).

- `briefly` `false` or omitted: the button flashes until the player
  brings the game to the front.
- `briefly` `true`: the button flashes a few times, then stops.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CHAT_MSG_WHISPER")
f:SetScript("OnEvent", function() FlashClientIcon() end)
```

### `IsKeyDown(keyOrMouseName [, excludeCurrentBindingState])`

Returns `true` when the key or mouse button is held and `false` when it is
not. A name that is neither a key nor a mouse button returns nothing. A first
argument that is not a string raises
`Usage: IsKeyDown(keyOrMouseName [, excludeCurrentBindingState])`.

- Keys: one character (`"A"`, `"1"`, `";"`), `LSHIFT`, `RSHIFT`, `LCTRL`,
  `RCTRL`, `LALT`, `RALT`, `SPACE`, `ESCAPE`, `ENTER`, `BACKSPACE`, `TAB`,
  `LEFT`, `UP`, `RIGHT`, `DOWN`, `INSERT`, `DELETE`, `HOME`, `END`, `PAGEUP`,
  `PAGEDOWN`, `CAPSLOCK`, `NUMLOCK`, `PRINTSCREEN`, `NUMPAD0` to `NUMPAD9`,
  `NUMPADPLUS`, `NUMPADMINUS`, `NUMPADMULTIPLY`, `NUMPADDIVIDE`,
  `NUMPADDECIMAL`, `NUMPADEQUALS` and `F1` to `F19`. Case is ignored, except
  in a single character and in the `F` of a function key. Letters are held as
  capitals, so `IsKeyDown("a")` is always `false`.
- `LMETA`, `RMETA`, `OEMCOMMA`, `OEMPERIOD` and `OEM1` to `OEM8` are always
  `false`. Use the key's character instead, such as `IsKeyDown(",")`.
- There is no `SHIFT`, `CTRL` or `ALT`. Use `IsShiftKeyDown()` and the
  others for either side.
- Mouse buttons: `LeftButton` or `Button1`, `RightButton` or `Button2`,
  `MiddleButton` or `Button3`, and `Button4` to `Button31`. Case is ignored.

While a key binding runs, the modifier keys of that binding read as not held,
as they do for `IsShiftKeyDown()`. Set `excludeCurrentBindingState` to `true`
to read them as they are.

```lua
if IsKeyDown("LALT") then print("left Alt") end
IsKeyDown("SHIFT")   -- nothing: not a key name
```

---

## Color

`C_ColorUtil` — color-space conversions and text-color-code helpers. The
`ColorMixin` from `CreateColor` uses
these for its `:GenerateHexColor`, `:GetHSL`, and `:WrapTextInColorCode` methods.

Conventions: hue is in **degrees** `[0, 360)`; saturation / value / lightness are
`[0, 1]`. `ConvertRGBToHSV` returns hue `-1` for a gray.

Every conversion takes three numbers and clamps them: hue to `[0, 360]`, the
others to `[0, 1]`. So a hue of `-1` reads as `0`, and an RGB component of `2`
reads as `1`. A color table needs numeric `r`, `g` and `b`; its alpha is not
read. A missing or non-numeric argument raises the call's usage error, for
example
`bad argument #1 to '?' (Usage: local h, s, v = C_ColorUtil.ConvertRGBToHSV(rgb))`.

### `C_ColorUtil.ConvertRGBToHSV` / `ConvertHSVToRGB`

`ConvertRGBToHSV(r, g, b)` returns `h, s, v`; `ConvertHSVToRGB(h, s, v)` is the
inverse, returning `r, g, b`. RGB components are `[0, 1]`.

```lua
C_ColorUtil.ConvertRGBToHSV(1, 0, 0)       -- 0, 1, 1        (red)
C_ColorUtil.ConvertHSVToRGB(0, 1, 1)       -- 1, 0, 0
C_ColorUtil.ConvertRGBToHSV(0.5, 0.5, 0.5) -- -1, 0, 0.5     (gray -> hue -1)
```

### `C_ColorUtil.ConvertHSVToHSL` / `ConvertHSLToHSV`

Convert between the two cylindrical models. `ConvertHSVToHSL(h, s, v)` returns
`h, s, l`; `ConvertHSLToHSV(h, s, l)` returns `h, s, v`. Hue passes through
unchanged.

```lua
local h, s, l = C_ColorUtil.ConvertHSVToHSL(C_ColorUtil.ConvertRGBToHSV(1, 0, 0))
-- 0, 1, 0.5   (the ColorMixin:GetHSL path)
```

### `C_ColorUtil.ConvertHSLToRGB`

A WrathClassicAPI addition. `ConvertHSLToRGB(h, s, l)` returns `r, g, b`. There is no direct RGB→HSL call —
chain `ConvertHSVToHSL(ConvertRGBToHSV(...))`, as `ColorMixin:GetHSL` does.

### `C_ColorUtil.GenerateTextColorCode(color)`

Returns the bare 8-digit `"AARRGGBB"` hex string for a `color` table (any
`{ r, g, b }` shape, e.g. a `ColorMixin`). Each component is rounded to the
nearest of 256 steps. Alpha is always `ff`.

```lua
C_ColorUtil.GenerateTextColorCode({ r = 1, g = 0, b = 0 })  -- "ffff0000"
CreateColor(1, 0, 0):GenerateHexColor()                     -- "ffff0000"
```

### `C_ColorUtil.WrapTextInColor` / `WrapTextInColorCode`

`WrapTextInColor(text, color)` wraps `text` using a color table;
`WrapTextInColorCode(text, colorCode)` wraps using an existing `"AARRGGBB"`
string. Both return `"|c<code><text>|r"`. `text` must be a string or a number.

```lua
C_ColorUtil.WrapTextInColor("Hi", { r = 1, g = 0, b = 0 })  -- "|cffff0000Hi|r"
C_ColorUtil.WrapTextInColorCode("Hi", "ffff0000")           -- "|cffff0000Hi|r"
```

---

## Combat Log

### `C_CombatLog.GetCurrentEventInfo()` / `CombatLogGetCurrentEventInfo()`

Returns the fields of the combat-log event currently being processed, as multiple
return values. Call it from a `COMBAT_LOG_EVENT_UNFILTERED` handler; the return is
the event that triggered the handler. The two names are the same function.

The leading fields are always present:

```
timestamp, subEvent, hideCaster, sourceGUID, sourceName, sourceFlags, sourceRaidFlags,
destGUID, destName, destFlags, destRaidFlags
```

followed by the values specific to `subEvent`. For `SPELL_*` sub-events the next
three are `spellID, spellName, spellSchool`; `SWING_*` sub-events add none before
their own values. `sourceName` / `destName` are `nil` when the unit isn't known.

- `hideCaster` is always `false`.
- `sourceRaidFlags` / `destRaidFlags` hold the unit's raid target icon:
  `0x01` for star (icon 1) up to `0x80` for skull (icon 8), or `0` for none.
  `sourceFlags` / `destFlags` also still carry it, as `0x00100000` up to
  `0x08000000`.

The `COMBAT_LOG_EVENT_UNFILTERED` event's own arguments are in the same order
without `hideCaster`, `sourceRaidFlags` and `destRaidFlags`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("COMBAT_LOG_EVENT_UNFILTERED")
f:SetScript("OnEvent", function()
    local timestamp, subEvent, _, sourceGUID, sourceName, sourceFlags, _,
          destGUID, destName, destFlags = C_CombatLog.GetCurrentEventInfo()
    print(subEvent, sourceName, "->", destName)
end)
```

---

## Console

Developer-console commands (the `~` console, available when the client is
launched with `-console`). Registered at the login screen, so they can be run
before entering the world. Each dumps Blizzard data out of the mounted MPQ
archives to disk, relative to the client's working directory, and prints a
`wrote N file(s)` line to the console. The `.text`/archive scan briefly hitches
the client — expected for a one-shot extraction.

### `ExportInterfaceFiles art|code`

Extracts Blizzard's stock UI files from the MPQs.

- `code` — `.lua` / `.xml` / `.toc` / `.xsd` → `BlizzardInterfaceCode\`
- `art` — `.blp` / `.tga` → `BlizzardInterfaceArt\`

Enumerates the archives' `(listfile)` under `Interface\`, so it includes
Blizzard's own bundled UI addons (`Blizzard_AuctionUI`, `Blizzard_TalentUI`,
…) — those are part of the stock UI source. Your loose on-disk addons aren't
in any archive's listfile, so they're never enumerated. A bare
`ExportInterfaceFiles` (no argument) prints the usage line.

### `ExportDBCFiles`

Extracts every client DBC table to `DBFilesClient\`. Unions the archive
`(listfile)` under `DBFilesClient\` with a scan of the client's DBC
path-getters, deduped case-insensitively — so it captures the authoritative
set of DBCs the build loads, including ones the listfile doesn't index.

---

## Container

### `C_Container.SwapItems(srcBag, srcSlot, dstBag, dstSlot)`

Swaps the contents of two bag slots in a single call, without involving the
cursor. The destination may be empty (the item moves there) or occupied (the
two items trade places).

```lua
-- Move the item in bag 1 slot 3 to the first backpack slot.
C_Container.SwapItems(1, 3, 0, 1)
```

`bagID` matches `GetContainerItemInfo`, and `slot` is 1-based:

| `bagID` | Container |
|---------|-----------|
| `-2` | Keyring |
| `-1` | Bank, main window |
| `0` | Backpack |
| `1`–`4` | Equipped bags |
| `5`–`11` | Bank bags |

Bank-side slots work only while the bank window is open — the client has no
copy of what's in the bank before you open it, so calls naming a bank slot
return `false` until then.

Returns `true` once the request is sent, `false` if it couldn't be built —
an out-of-range bag or slot, a bag you don't have equipped, an empty source
slot, or the same slot given as both source and destination. A `true` return
means the request went out, not that it succeeded: the result arrives as
`BAG_UPDATE`, or as the usual error message if the server refuses.

```lua
-- Compact a bag by pulling items down into the free slots ahead of them.
local function Compact(bag)
    local free = {}
    for slot = 1, GetContainerNumSlots(bag) do
        if not GetContainerItemID(bag, slot) then
            free[#free + 1] = slot
        elseif #free > 0 then
            C_Container.SwapItems(bag, slot, bag, table.remove(free, 1))
            free[#free + 1] = slot
        end
    end
end
```

Each call is one request, so a loop like that sends several at once and the
server applies them in order. Nothing is read back between them — decide every
slot from your own bookkeeping rather than re-reading the bag mid-loop, since
those reads still show the pre-swap state.

### `C_Container.MoveItem(srcBag, srcSlot, dstBag, dstSlot, count)`

Splits `count` items off the stack in the source slot and places them in the
destination, in one call, without involving the cursor.

```lua
-- Move 5 of the stack in bag 2 slot 1 into backpack slot 4.
C_Container.MoveItem(2, 1, 0, 4, 5)
```

The destination may be empty (the split lands there) or hold more of the same
item (the split merges into it, up to its max stack). A destination holding a
different item, or one without room for all `count`, is refused outright —
nothing partial happens. Passing the entire source stack as `count` moves the
whole thing.

Bags and slots follow the same convention as
[`SwapItems`](#c_containerswapitemssrcbag-srcslot-dstbag-dstslot), including
the bank and keyring. Returns `true` once the request is sent, `false` if it
couldn't be built — everything `SwapItems` rejects, plus a `count` below 1 or
larger than the source stack.

Batching has one extra caveat over `SwapItems`: `count` is checked against the
source stack as the client currently knows it. Several calls in one frame get
no server replies in between, so those counts are still pre-batch values while
your own model has moved on. Drive a batch from your own bookkeeping.


### `C_Container.GetContainerItemRepairCost(bagID, slot)`

Returns the copper it costs to repair the item in a bag slot. It's the
same value `GameTooltip:SetBagItem` returns as its repair cost.

```lua
local cost = C_Container.GetContainerItemRepairCost(0, 1)  -- backpack slot 1
```

`bagID` is `0` for the backpack, `1`–`4` for your bags, `-1` for the
bank, `5`–`11` for bank bags and `-2` for the keyring; bank slots only
resolve while the bank is open. Returns `0` for an empty slot and for an
item that doesn't need or can't take repair. While a merchant window is
open, the cost includes that merchant's reputation discount.

### `C_Container.CalculateTotalNumberOfFreeBagSlots()`

Returns how many empty slots you have across your backpack and four
bags.

```lua
if C_Container.CalculateTotalNumberOfFreeBagSlots() == 0 then
    print("Your bags are full")
end
```

Only general-purpose bags count. Profession bags (herb, mining, soul
shard, quiver, ammo pouch and so on) are left out, since most items can't
go in them. The bank isn't included.

### `Enum.BagIndex`

The numbers the bag functions use for each container:

| Field | Value | Container |
|---|---|---|
| `Keyring` | `-2` | Keyring |
| `Bank` | `-1` | Bank, main window |
| `Backpack` | `0` | Backpack |
| `Bag_1` – `Bag_4` | `1` – `4` | Equipped bags |
| `BankBag_1` – `BankBag_7` | `5` – `11` | Bank bags |

Bank bags are only visible while the bank window is open. Until then they read
as empty bag slots.

### `C_Container.GetContainerNumSlots(bagID)`

Returns how many slots a container has: 16 for the backpack, 28 for the bank,
32 for the keyring, and the bag's own size for a bag. Returns `0` for an empty
bag slot and for a number that names no container.

```lua
for bag = Enum.BagIndex.Backpack, NUM_TOTAL_BAG_FRAMES do
    for slot = 1, C_Container.GetContainerNumSlots(bag) do
        -- ...
    end
end
```

`NUM_TOTAL_BAG_FRAMES` is the number of equipped bags (4), and
`ContainerFrame_GetContainerNumSlots(bagID)` returns the same as
`C_Container.GetContainerNumSlots`.

### `C_Container.GetContainerItemInfo(bagID, slot)`

Returns a table describing the item in a bag slot, or nothing for an empty
slot:

| Field | Meaning |
|---|---|
| `iconFileID` | The item's icon texture |
| `stackCount` | How many items are in the stack |
| `isLocked` | The item is locked by a move, trade or mail in progress |
| `quality` | The item's quality (`Enum.ItemQuality`); `nil` while the item isn't cached |
| `isReadable` | The item has text to read |
| `hasLoot` | The item can be opened to loot it |
| `hyperlink` | The item's link, with its enchant, gems and suffix |
| `isFiltered` | The bag search (`SetItemSearch`) hides the item |
| `hasNoValue` | The item has no sell price |
| `itemID` | The item's ID |
| `isBound` | The item is soulbound or bound to your account |
| `itemName` | The item's name, with its random suffix; `""` while the item isn't cached |

An item that isn't cached yet is requested, so `GET_ITEM_INFO_RECEIVED` follows.

```lua
local info = C_Container.GetContainerItemInfo(0, 1)
if info then
    print(info.hyperlink, info.stackCount)
end
```

### `C_Container.GetContainerItemID(bagID, slot)` / `HasContainerItem(bagID, slot)` / `GetContainerItemLink(bagID, slot)`

- `GetContainerItemID` returns the item's ID, or nothing for an empty slot.
- `HasContainerItem` returns `true` when the slot holds an item.
- `GetContainerItemLink` returns the item's link, with its enchant, gems and
  suffix, or `nil` for an empty slot.

### `C_Container.GetContainerItemDurability(bagID, slot)`

Returns `durability, maxDurability` for the item in a bag slot. Returns nothing
for an empty slot and for an item without durability.

### `C_Container.GetContainerItemGems(bagID, slot)`

Returns a table of the gems socketed into the item in a bag slot: keys `1` to
`3` are the sockets, each holding the gem's itemID, or `nil` when that socket
is empty. The table is empty for an empty slot.

```lua
local gems = C_Container.GetContainerItemGems(0, 1)
for socket = 1, 3 do
    if gems[socket] then
        print(socket, GetItemInfo(gems[socket]))
    end
end
```

### `C_Container.GetContainerItemQuestInfo(bagID, slot)`

Returns a table with the quest state of the item in a bag slot:

| Field | Meaning |
|---|---|
| `isQuestItem` | The item is a quest item |
| `questID` | The quest the item starts, or `nil` |
| `isActive` | That quest is already in your quest log |

The table is always returned. An empty slot, or an item that isn't cached yet,
gives `false`, `nil`, `false`; the item is requested.

### `C_Container.GetContainerItemCooldown(bagID, slot)` / `GetItemCooldown(itemID)`

Both return `startTime, duration, enable`, the same values as
`GetSpellCooldown`: `startTime` and `duration` are in seconds on `GetTime()`'s
clock, and `enable` is `0` while the cooldown waits for something to end. They
return `0, 0, 0` when there is no cooldown.

`GetContainerItemCooldown` reads the item in a bag slot. An item whose charges
have run out has no cooldown. `GetItemCooldown` takes an itemID: it uses an
equipped item of that ID if it has an on-use enchant, and otherwise the item's
own spell.

### `C_Container.GetContainerNumFreeSlots(bagID)` / `GetContainerFreeSlots(bagID)`

`GetContainerNumFreeSlots` returns `numFreeSlots, bagFamily`. `bagFamily` is
the bag's item family (`0` for a general-purpose bag, the backpack, the bank
and the keyring). For a container that isn't there, it returns `0, nil`.

`GetContainerFreeSlots` returns a table of the empty slots' numbers, in order.
The table is empty for an empty bag slot.

```lua
local free = C_Container.GetContainerFreeSlots(0)
if #free > 0 then
    C_Container.SwapItems(1, 1, 0, free[1])
end
```

The bank counts only while the bank window is open: until then
`GetContainerNumFreeSlots(-1)` returns `0, nil` and `GetContainerFreeSlots(-1)`
returns nothing.

### `C_Container.ContainerIDToInventoryID(bagID)`

Returns the inventory slot an equipped bag or bank bag sits in, for use with
the `*InventoryItem*` functions: `20`–`23` for bags `1`–`4`, and `68`–`74` for
bank bags `5`–`11`. Returns nothing for any other container.

```lua
local slot = C_Container.ContainerIDToInventoryID(1)
print(GetInventoryItemLink("player", slot))  -- your first bag
```

### `C_Container.GetBagName(bagID)`

Returns the name of a container: "Backpack" for the backpack, and the bag
item's name for an equipped bag or bank bag. Returns `nil` for the bank, the
keyring, an empty bag slot, and a bag that isn't cached yet.

### `C_Container.GetContainerItemPurchaseInfo(bagID, slot, isEquipped)`

Returns what you paid for an item you can still sell back for a full refund:

| Field | Meaning |
|---|---|
| `money` | The copper it cost |
| `itemCount` | How many kinds of item it cost (see `GetContainerItemPurchaseItem`) |
| `refundSeconds` | Seconds of played time left to sell it back |
| `currencyCount` | How many currencies it cost: honor points, arena points, or both (see `GetContainerItemPurchaseCurrency`) |
| `hasEnchants` | Always `false`: an enchanted item can't be refunded |

Returns nothing for an item that can't be refunded: one bought without a
refund, one you enchanted, or one whose two-hour refund window has passed.
With `isEquipped` set to `true`, `slot` is an equipment slot (1–19) and `bagID`
is not used. `isEquipped` is required.

### `C_Container.GetContainerItemPurchaseItem(bagID, slot, index, isEquipped)` / `GetContainerItemPurchaseCurrency(bagID, slot, index, isEquipped)`

The parts of a refundable item's price, by `index` from 1:

- `GetContainerItemPurchaseItem` returns the `index`th item it cost, as
  `{ iconFileID, itemCount, hyperlink }`. `hyperlink` is `""` while that item
  isn't cached; the call requests it.
- `GetContainerItemPurchaseCurrency` returns the `index`th currency it cost, as
  `{ iconFileID, currencyCount, name }`: honor points first, then arena points.

Both return nothing for an `index` past the last cost and for an item that
can't be refunded.

```lua
local function DescribeRefund(bag, slot)
    local info = C_Container.GetContainerItemPurchaseInfo(bag, slot, false)
    if not info then return end
    print(GetCoinTextureString(info.money))
    for i = 1, info.itemCount do
        local cost = C_Container.GetContainerItemPurchaseItem(bag, slot, i, false)
        print(cost.itemCount, cost.hyperlink)
    end
    for i = 1, info.currencyCount do
        local cost = C_Container.GetContainerItemPurchaseCurrency(bag, slot, i, false)
        print(cost.currencyCount, cost.name)
    end
end
```

### `C_Container.ContainerRefundItemPurchase(bagID, slot [, isEquipped])`

Sells a refundable item back to the merchant whose window is open, for a full
refund. With `isEquipped` set to `true`, `slot` is an equipment slot (1–19).
With no merchant open, or an item that was bought without a refund, it shows an
error message instead.

### `C_Container.PickupContainerItem(bagID, slot)`

Clicks a bag slot with the cursor, as a click on a bag button does:

- With an item on the cursor, the item goes into the slot. It changes places
  with an item already there, or the two stacks merge. A stack split with
  `SplitContainerItem` moves only the split part. Clicking the slot the item
  came from puts it back.
- With an item from a merchant's window on the cursor, buys one into the slot.
  With an item from the guild vault, withdraws it into the slot. Onto a stack
  of the same item, it withdraws only as many as the stack has room for.
- With an empty cursor, picks up the item in the slot. With the repair cursor
  at a merchant who repairs, it repairs the item instead, or says you can't
  pay for it. While you are wrapping a gift, it wraps the item.

The bank's own slots (`bagID` `-1`) need the bank window open. A locked item
(one that a move, trade or mail has not finished with) stays where it is.

```lua
-- Move the first backpack item into bag 1, slot 1.
C_Container.PickupContainerItem(0, 1)
C_Container.PickupContainerItem(1, 1)
```

### `C_Container.SplitContainerItem(bagID, slot, amount)`

Puts `amount` items from the stack in a slot on the cursor. Drop them with
`PickupContainerItem`. An `amount` equal to the stack picks up the whole stack.
Nothing happens for an `amount` below 1 or above the stack, or for a locked
item.

### `C_Container.UseContainerItem(bagID, slot [, unitToken, bankType, reagentBankOpen])`

Right-clicks a bag item. First the cursor is cleared. Then, in this order:

1. A spell that waits for an item target (an enchant, for example) takes the
   item.
2. The repair cursor at a merchant who repairs repairs the item.
3. A bank item (`bagID` `-1` or `5`–`11`) goes into your bags. With the bank
   open, an item in your bags goes into the bank.
4. An open merchant buys the item.
5. The send tab of an open mailbox attaches the item to the mail.
6. The auctions tab of an open auction house puts the item in the sell slot.
7. An open trade adds the item. When the other player has an item in the
   "will not be traded" slot, an enchanting item (an enchant scroll or oil,
   or something that opens a lock) is used on that item instead.
8. An open guild vault takes the item.
9. Gear that you can equip and that starts no quest is equipped.
10. Any other item is used on the unit `unitToken` names, or on your target
    without one.

A `unitToken` that names no unit makes the call do nothing. `bankType`
(`Enum.BankType`: `0` to `2`) and `reagentBankOpen` are read but change
nothing: your character has only one bank. Nothing happens for a locked item.

```lua
C_Container.UseContainerItem(0, 1)           -- use or equip the first backpack item
C_Container.UseContainerItem(0, 2, "focus")  -- use the second one on your focus
```

### `C_Container.SocketContainerItem(bagID, slot)`

Opens the socketing window on an item that has sockets. Returns `true` when
it opens the window. Returns `false` for an empty slot, a locked item, and an
item with no sockets.

### `C_Container.ShowContainerSellCursor(bagID, slot)`

Shows the merchant's sell cursor while the mouse is over a bag item. Call it
from the item button's `OnEnter` while a merchant's window is open. Nothing
changes for an empty slot or a locked item, while a spell waits for a target,
or while the cursor shows anything other than the normal pointer.

### `C_Container.SetBagPortraitTexture(texture, bagID)`

Puts the round portrait of a bag's icon on `texture`, a `Texture`. `bagID` is
an equipped bag (`1`–`4`), or a bank bag (`5`–`11`) while the bank window is
open. The texture is cleared first, so an empty bag slot leaves it empty.
Any other `bagID` changes nothing.

```lua
C_Container.SetBagPortraitTexture(MyBagFramePortrait, 1)
```

### `C_Container.SetItemSearch(searchString)`

Sets the bag search, one search for every bag and the bank. `""` clears it.
When the search changes, `INVENTORY_SEARCH_UPDATE` fires. The search stays set
through `/reload` and is cleared when you log out.

An item matches when the search text is part of any of these:

- the name of an equipment set that holds that very item;
- the item's name, with its random suffix;
- its subclass ("Bow", "Cloth"), except for cloaks and for axes, maces,
  polearms, swords, staves, fist weapons, daggers and spears;
- a stat that `GetItemStats` reports for it ("Stamina", "Red Socket");
- a bag type it can go in ("Herbs", "Keys");
- its equip slot ("Head", "Two-Hand").

Case does not matter, and in French, German, Spanish and Russian clients
neither do accents. An item that isn't cached yet always matches. The search
does not run again when the item's data arrives: read the bags again on
`BAG_UPDATE` and `INVENTORY_SEARCH_UPDATE`.

`GetContainerItemInfo`'s `isFiltered` is `true` for an item the search hides.

```lua
local box = CreateFrame("EditBox", nil, MyBagFrame, "InputBoxTemplate")
box:SetScript("OnTextChanged", function(self) C_Container.SetItemSearch(self:GetText()) end)

local f = CreateFrame("Frame")
f:RegisterEvent("INVENTORY_SEARCH_UPDATE")
f:SetScript("OnEvent", function()
    for slot = 1, C_Container.GetContainerNumSlots(0) do
        local info = C_Container.GetContainerItemInfo(0, slot)
        MyBagFrame.buttons[slot]:SetAlpha(info and info.isFiltered and 0.3 or 1)
    end
end)
```

### `C_Container.IsContainerFiltered(bagID)`

Returns `true` when a bag search is set and no item in the container matches
it. An empty bag, the bank while its window is closed, and a `bagID` that
names no container all return `true`. Returns `false` while no search is set.

---

## Cooldown

A `Cooldown` frame draws a dark sweep over its frame while a cooldown
runs, a flash when it ends, and, if you turn them on, countdown numbers.
Create one with `CreateFrame("Cooldown")` or a `<Cooldown>` XML element.

```lua
local cd = CreateFrame("Cooldown", nil, button)
cd:SetAllPoints()
cd:SetScript("OnCooldownDone", function(self) print("ready") end)
cd:SetCooldown(GetTime(), 8)
```

Times you pass in are in seconds, on the `GetTime()` clock. Times the
getters return are in milliseconds.

### `Cooldown` frame methods

A `Cooldown` has every `Frame` method. The flag setters read `true`,
`false`, numbers, and the strings XML uses (`"true"`, `"1"`). Called with
no argument, they turn the flag off. `SetPaused` needs its argument.

| Method | Description |
|---|---|
| `SetCooldown(start, duration [, modRate])` | Starts a cooldown of `duration` seconds at `start`, and shows the frame. `modRate` (default `1`) scales the end flash and `GetCooldownDisplayDuration`. The sweep still ends at `start + duration`. A `modRate` that is not more than `0` counts as `1`. Calling it again with the cooldown the shown frame already runs does nothing. |
| `SetCooldownDuration(duration [, modRate])` | Starts a cooldown now. |
| `SetCooldownFromExpirationTime(expirationTime, duration [, modRate])` | Starts a cooldown that ends at `expirationTime`. |
| `Clear()` | Ends the cooldown and hides the frame, without the flash or `OnCooldownDone`. |
| `GetCooldownTimes()` | Returns `start, duration` in milliseconds. While the end flash plays, they are the flash's. After `Clear`, both are `0`. |
| `GetCooldownDuration()` | Returns the duration from `GetCooldownTimes`. |
| `GetCooldownDisplayDuration()` | Returns that duration divided by `modRate`. |
| `Pause()` / `Resume()` / `SetPaused(paused)` / `IsPaused()` | Stops the sweep and the flash where they are. Resuming continues from there. |
| `SetReverse(reverse)` / `GetReverse()` | A reverse sweep covers the part that has passed, so the frame darkens as the cooldown runs. At the end it stays fully covered, with no flash, until you hide it. |
| `SetDrawSwipe(draw)` / `GetDrawSwipe()` | Draws the dark sweep. Default on. |
| `SetDrawEdge(draw)` / `GetDrawEdge()` | Draws a bright line along the sweep's edge. Default off. |
| `SetDrawBling(draw)` / `GetDrawBling()` | Plays the flash when the cooldown ends. Default on. With it off, the frame hides at the end. |
| `SetSwipeColor(r, g, b [, a])` | The sweep's colour. Default black at alpha `0.63`. |
| `SetEdgeColor(r, g, b [, a])` | The edge line's colour. Default white. |
| `SetSwipeTexture(file [, r, g, b [, a]])` | The sweep's texture, stretched over the frame. |
| `SetEdgeTexture(file [, r, g, b [, a]])` | The edge line's texture. It turns with the sweep. |
| `SetBlingTexture(file [, r, g, b [, a]])` | The end flash's texture. Default colour `(0.31, 0.63, 1)`. |
| `SetRotation(radians)` / `GetRotation()` | Where the sweep starts, clockwise from 12 o'clock. Default `0`. |
| `GetCountdownFontString()` | Returns the `FontString` that shows the countdown numbers. |
| `SetHideCountdownNumbers(hide)` / `GetHideCountdownNumbers()` | Hides this frame's countdown numbers. Default off. |
| `SetCountdownAbbrevThreshold(seconds)` / `GetCountdownAbbrevThreshold()` | Between one minute and one hour, time left under this shows as `m:ss`, and above it as whole minutes. Default `120`. |
| `SetCountdownMillisecondsThreshold(seconds)` / `GetCountdownMillisecondsThreshold()` | Time left under this shows tenths, such as `4.3`. Default `0`. |
| `SetMinimumCountdownDuration(milliseconds)` / `GetMinimumCountdownDuration()` | Only a cooldown longer than this shows numbers. It is compared with the whole duration, not the time left. Default `2000`. |
| `SetCountdownFormatter([formatter])` / `GetCountdownFormatter()` | Lets a formatter from [`C_StringUtil.CreateNumericRuleFormatter`](#c_stringutilcreatenumericruleformatter), [`CreateAbbreviatedNumberFormatter`](#c_stringutilcreateabbreviatednumberformatter) or [`CreateSecondsFormatter`](#c_stringutilcreatesecondsformatter) write the numbers from the seconds left. `nil` goes back to the built-in numbers. |

The three texture setters take a file path, or `""` for a solid colour.
Without `r, g, b` the colour stays as it was. A file that does not load
draws nothing.

`OnCooldownDone(self)` runs once when a cooldown ends, as the flash
starts. It does not run after `Clear`, or for a cooldown of zero length.
A frame shown again after its cooldown ended hides itself, except a
reverse one, which stays covered.

### Countdown numbers

A frame shows numbers while its sweep runs, unless it hides them or its
cooldown is not longer than its minimum duration.

The action bars follow the `countdownForCooldowns` CVar. It is `0` by
default, which hides their numbers:

```lua
SetCVar("countdownForCooldowns", "1")   -- numbers on the action bars
```

`ActionButton_UpdateCooldownNumberHidden(button)` applies the CVar to a
button's cooldown. The stock action buttons call it whenever their cooldown
updates, and again when `SetCVar` changes the CVar. The target, focus and
target-of-target aura icons and the death knight runes hide their numbers.
Every other `Cooldown`, an addon's included, shows them unless it hides
them. The time left is
rounded up: `57`, `1:56`, `3m`, `2h`, `2d`, and `4.3` under the
milliseconds threshold. The font string is `Fonts\FRIZQT__.TTF` at size
16 with an outline, centred on the frame. Change it with the font string's
own methods.

A countdown formatter gets the seconds left without rounding, and writes
the whole text. The frame shares the formatter, so later changes to its
breakpoints show. A format error shows no numbers.
`GetCountdownFormatter()` returns a new object for the same formatter
each time. The object is a `NumericFormatter`, which has only
`FormatNumber`.

```lua
local tenths = C_StringUtil.CreateNumericRuleFormatter()
tenths:AddBreakpoint({ threshold = 0, format = "|cffff8000%.1f|r" })
cd:SetCountdownFormatter(tenths)
```

### `<Cooldown>` XML

Attributes: `reverse`, `drawEdge`, `drawSwipe`, `drawBling`,
`hideCountdownNumbers`, `minimumCountdownDuration` (milliseconds) and
`rotation` (degrees). Child elements: `<SwipeTexture>`, `<EdgeTexture>` and
`<BlingTexture>`, each with a `file` attribute and an optional `<Color>`.

```xml
<Cooldown name="$parentCooldown" drawEdge="true" rotation="90">
    <Anchors><Anchor point="TOPLEFT"/><Anchor point="BOTTOMRIGHT"/></Anchors>
    <SwipeTexture file="Interface\Buttons\WHITE8X8">
        <Color r="0" g="0" b="0" a="0.7"/>
    </SwipeTexture>
    <Scripts>
        <OnCooldownDone>print("ready")</OnCooldownDone>
    </Scripts>
</Cooldown>
```

### Cooldown helpers

| Function | Description |
|---|---|
| `CooldownFrame_Set(self, start, duration, enable [, forceShowDrawEdge [, modRate]])` | Starts the cooldown when `enable` is true or non-zero and `start` and `duration` are above `0`, with the edge line set from `forceShowDrawEdge`. Otherwise clears it. |
| `CooldownFrame_Clear(self)` | Clears the cooldown. |
| `CooldownFrame_SetDisplayAsPercentage(self, percentage)` | Shows a paused sweep with `percentage` (`0` to `1`) of the cooldown done. |

---

## Curve

A curve has a list of points and gives a value for each `x`. A
`LuaCurveObject` gives numbers, and a `LuaColorCurveObject` gives colors.
The `Evaluate*` methods of a [duration object](#c_durationutilcreateduration),
[`UnitHealthPercent`](#unithealthpercentunit--usepredicted-curve) and
[`UnitPowerPercent`](#unitpowerpercentunittoken--powertype-unmodified-curve)
take a curve of either kind, for example to color a bar by the time or the
health left.

### `C_CurveUtil.CreateCurve()`

Returns a new curve of numbers. The curve has no points, and its type is
`Enum.LuaCurveType.Linear`.

```lua
local curve = C_CurveUtil.CreateCurve()
curve:AddPoint(0, 0)
curve:AddPoint(10, 100)
curve:Evaluate(5)    -- 50
curve:Evaluate(-1)   -- 0
curve:Evaluate(20)   -- 100
```

| Method | Description |
|---|---|
| `AddPoint(x, y)` | Adds a point. If points with the same `x` exist, the new point goes before them. |
| `SetPoints(points)` | Replaces all points with a list of `{ x = number, y = number }` tables. The curve sorts the points by `x`. If one table is not correct, the points do not change. |
| `GetPoint(index)` | Returns point `index` as a new `Vector2DMixin` table (see [`CreateVector2D`](#vectors-rectangles-splines-and-cursor-helpers)). Point `1` has the smallest `x`. If there is no point `index`, the result is `nil`. |
| `GetPoints()` | Returns a new list of all points, sorted by `x`. |
| `GetPointCount()` | Returns the number of points. |
| `RemovePoint(index)` | Removes point `index`. If there is no point `index`, the method raises an error. |
| `ClearPoints()` | Removes all points. |
| `Evaluate(x)` | Returns the value of the curve at `x`. |
| `SetType(type)` / `GetType()` | Sets and returns the `Enum.LuaCurveType` of the curve. |
| `Copy()` | Returns a new curve with the same points and type. A change to one does not change the other. |
| `SetToDefaults()` | Removes all points and sets the type to `Linear`. |
| `HasSecretValues()` | Returns `false`. |

How `Evaluate` works:

- A curve with no points gives `0`. A curve with one point gives the value
  of that point.
- Before the first point, the value is the value of the first point. After
  the last point, the value is the value of the last point.
- At an `x` that two or more points have, the value is the value of the
  point that you added first.
- The values are floats, so `0.1` comes back as `0.10000000149011612`.

A curve holds 256 points or fewer. One more point raises an error, and
`SetPoints` with more points does not change the curve.

`Enum.LuaCurveType`:

| Name | Value | Description |
|---|---|---|
| `Linear` | `0` | A straight line between two points. |
| `Step` | `1` | The value of the last point at or before `x`. |
| `Cosine` | `2` | A smooth line between two points. |
| `Cubic` | `3` | A Catmull-Rom spline. The first and the last point only shape the spline, so the curve is flat before the second point and from the second-last point. With less than four points, `Cubic` is the same as `Cosine`. |

`SetType` drops the fraction of its argument, so `2.7` gives `Cosine`.

A wrong argument raises an error that shows the method's usage.
`tostring(curve)` gives `"LuaCurveObject: <address>"`, and
`getmetatable(curve)` is `false`.

You can store your own values on a curve, for example `curve.name =
"fade"`. `Copy` does not copy them. The method names are read-only:
`curve.AddPoint = f` raises an error. Two values of the same curve are equal
(`==`).

### `C_CurveUtil.CreateColorCurve()`

Returns a new curve of colors. It has the same methods as a curve of
numbers, but each point has a color as its `y`.

```lua
local curve = C_CurveUtil.CreateColorCurve()
curve:AddPoint(0, CreateColor(1, 0, 0, 1))
curve:AddPoint(10, CreateColor(0, 0, 1, 1))
local color = curve:Evaluate(5)           -- a ColorMixin, r and b 0.502
local r, g, b, a = curve:EvaluateUnpacked(5)
```

| Method | Description |
|---|---|
| `AddPoint(x, color)` | Adds a point. `color` is a table with `r`, `g`, `b` and `a`, for example from `CreateColor`. All four fields are necessary. |
| `SetPoints(points)` | Replaces all points with a list of `{ x = number, y = color }` tables. |
| `GetPoint(index)` / `GetPoints()` | Give each point as a `{ x = number, y = ColorMixin }` table. |
| `Evaluate(x)` | Returns a new `ColorMixin` table. |
| `EvaluateUnpacked(x)` | Returns the four numbers `r`, `g`, `b` and `a`. |

The curve keeps each channel as a whole number from `0` to `255`. As a
result, a color comes back in steps of 1/255: `0.3` comes back as
`0.3019607961177826`. A channel less than `0` changes to `0`, and a channel
more than `1` changes to `1`.

The curve calculates each channel separately. A `Cubic` curve can go past
`0` or `1` between points, and then the channel wraps around: a value a
little less than `0` comes back near `1`.

`tostring(curve)` gives `"LuaColorCurveObject: <address>"`.

### `C_CurveUtil.EvaluateColorFromBoolean(boolean, valueIfTrue, valueIfFalse)`

Returns a new `ColorMixin` table with the color of `valueIfTrue` when
`boolean` is `true`, and of `valueIfFalse` when it is not. Both colors need
`r`, `g`, `b` and `a`. The result is in steps of 1/255, as in a color curve.

```lua
local red, green = CreateColor(1, 0, 0, 1), CreateColor(0, 1, 0, 1)
C_CurveUtil.EvaluateColorFromBoolean(true, red, green)  -- a new red ColorMixin
```

### `C_CurveUtil.EvaluateColorValueFromBoolean(boolean, valueIfTrue, valueIfFalse)`

Returns `valueIfTrue` when `boolean` is `true`, and `valueIfFalse` when it
is not, as one color channel: limited to the range `0` to `1` and in steps
of 1/255. The two values must be numbers, not strings.

```lua
C_CurveUtil.EvaluateColorValueFromBoolean(true, 0.3, 0.7)  -- 0.3019607961177826
C_CurveUtil.EvaluateColorValueFromBoolean(false, 0.3, 2)   -- 1
```

### `C_CurveUtil.EvaluateGameCurve(curveID, x)`

Always returns `0`: there are no game curves. `curveID` must be a number
from `-2147483648` to `2147483647`, and `x` must be a finite number.

---

## CVar

Every `C_CVar` function is available on the login and character screens as
well as in the world, except `RegisterCVar`, which is in the world only.

A missing `name` or `index`, or one of the wrong type, raises the call's
usage error, for example
`bad argument #1 to '?' (Usage: local value = C_CVar.GetCVarBool(name))`.
A name that isn't a cvar is not an error. A console command isn't a cvar.

**Interface Options.** The AddOns tab of Interface Options has a
**WrathClassicAPI** page. It lists every cvar that WrathClassicAPI adds,
in sections, with what it does, its default and its value. An on/off cvar
has a check box, a cvar with a few named values has a dropdown, and any other
cvar has a box: type a value and press Enter. The change is immediate, and
Okay and Cancel do not undo it. A value that differs from its default shows
in green, with a button that sets that cvar back to its default. **Defaults**
sets every cvar on the page back to its default. The search box shows only
the cvars whose name or description holds the text. A value that holds
control characters, such as that of `nameplateStackingTypes`, shows each one
as `\N` (its byte value) and can't be changed on the page. The page is in
English only.

### `C_CVar.GetCVar(name)` / `C_CVar.SetCVar(name, value [, scriptCVar])` / `C_CVar.GetCVarDefault(name)` / `C_CVar.RegisterCVar(name [, value])`

`GetCVar` returns the cvar's value as a string, or `nil` when no cvar has
that name. `GetCVarDefault` returns its default value, or nothing when no
cvar has that name.

`SetCVar` sets the value and returns `true`. A `nil` value sets `"0"`. It
returns nothing, and changes nothing, for a name that isn't a cvar, a
read-only cvar, and a protected cvar while protected actions aren't
allowed (in combat). When `scriptCVar` is given, it also fires
`CVAR_UPDATE(scriptCVar, value)`.

`RegisterCVar` is the global `RegisterCVar` under the namespace.

```lua
C_CVar.SetCVar("cameraDistanceMax", "25")   -- true
C_CVar.GetCVar("cameraDistanceMax")         -- "25"
C_CVar.GetCVar("doesNotExist")              -- nil
```

### `C_CVar.GetCVarBool(name)`

Returns the cvar's value as `true` or `false`, or `nil` when no cvar has
that name. The global `GetCVarBool` returns `1` or `nil`, so it can't tell
"off" from "no such cvar".

```lua
C_CVar.GetCVarBool("autoLootDefault")   -- true or false
C_CVar.GetCVarBool("doesNotExist")      -- nil
```

`"1"` and other non-zero numbers count as `true`, as does `"true"` in any
case. `"0"`, an empty value and other text count as `false`.

### `C_CVar.GetCVarInfo(name)`

Returns a cvar's value, its default, and what may be done to it:

```lua
local value, defaultValue, isStoredServerAccount, isStoredServerCharacter,
      isLockedFromUser, isSecure, isReadOnly = C_CVar.GetCVarInfo("cameraDistanceMax")
```

| Return | Meaning |
|---|---|
| `value` | The current value. |
| `defaultValue` | The value it started with. |
| `isStoredServerAccount` | `true` when the server stores it for your account. |
| `isStoredServerCharacter` | `true` when the server stores it for this character. |
| `isLockedFromUser` | `true` when the game locks it from change. `SetCVar` refuses to change it. |
| `isSecure` | `true` when `SetCVar` can change it only while protected actions are allowed. |
| `isReadOnly` | `true` when it is read-only. `SetCVar` refuses to change it. |

Returns nothing for a name that isn't a cvar.

### `C_CVar.DoesCVarExist(name)`

Returns whether `GetCVar` and `SetCVar` can see a cvar by that name. A
WrathClassicAPI extension.

```lua
C_CVar.DoesCVarExist("cameraDistanceMax")   -- true
C_CVar.DoesCVarExist("doesNotExist")        -- false
```

It's true exactly when `C_CVar.GetCVarInfo(name)` returns values, and
`false` for anything that isn't a string.

### `C_CVar.AreCVarsLoaded()`

Returns whether the game has loaded its settings. Always `true` by the time
any addon runs, because settings load when the game starts. It's here so
ported code that checks it keeps working.

### `C_CVar.GetCVarBitfield(name, index)` / `C_CVar.SetCVarBitfield(name, index, value)`

Read or write one bit of a cvar, so one cvar can hold many separate on/off
settings. The index counts from 1.

```lua
RegisterCVar("myAddonSeen", "")

C_CVar.SetCVarBitfield("myAddonSeen", 3, true)
C_CVar.GetCVarBitfield("myAddonSeen", 3)   -- true
C_CVar.GetCVarBitfield("myAddonSeen", 4)   -- false
```

The bits use the same format as the game's own Dungeon Finder settings, so
`C_CVar.GetCVarBitfield("lfdSelectedDungeons", dungeonID + 1)` tells you
whether a dungeon is ticked in the Dungeon Finder. Store your own bits in a
cvar you register for them. The value is no longer a readable number.

The index may be 1 to 1524. An index below 1 raises the usage error.
`GetCVarBitfield` returns `false` for an index above 1524, and `nil` for a
name that isn't a cvar.

`SetCVarBitfield` returns `true` when it wrote the bit. It returns nothing
for an index above 1524, a name that isn't a cvar, and a cvar `SetCVar`
would refuse to change. A write is saved the same way `SetCVar` saves, and
setting one bit leaves the others alone. It takes an optional fourth
argument, `scriptCVar`: when given, the write also fires
`CVAR_UPDATE(scriptCVar, newValue)`, where `newValue` is the cvar's whole
new value.

### `C_CVar.SetTempCVar(name, value)` / `C_CVar.RemoveTempCVar(name)`

`SetTempCVar` changes a cvar for this session only. The game uses the new
value at once but never saves it. `RemoveTempCVar` puts back the value the
cvar had before the first `SetTempCVar`. Neither returns anything.

```lua
-- The saved value of cameraDistanceMax is "15".
C_CVar.SetTempCVar("cameraDistanceMax", "40")
GetCVar("cameraDistanceMax")      -- "40"
-- After /reload or logout, the saved value is still "15".
C_CVar.RemoveTempCVar("cameraDistanceMax")
GetCVar("cameraDistanceMax")      -- "15"
```

Use this pair for a mode that changes several cvars and later turns off,
without touching the user's saved settings.

- Calling `SetTempCVar` twice on one cvar: `RemoveTempCVar` puts back the
  value from before the first call.
- `SetCVar` on a cvar with a temp value replaces it. The game saves the new
  value, and `RemoveTempCVar` then leaves the cvar alone.
- A `nil` value sets an empty string.
- `RemoveTempCVar` does nothing for a cvar without a temp value.

Both raise the same errors as `SetCVar`: for a name that isn't a cvar, and
for a read-only cvar. A cvar that only takes effect after a restart can't be
set for the session, so both raise an error for one of those too.

### `CVAR_UPDATE(cvarName, value)`

Fires in the world when a cvar's value changes, however it changed: `SetCVar`,
`C_CVar.SetCVar`, a `/console` command, an Interface Options control, or the
game itself. `cvarName` is the cvar's name and `value` is its value when the
event fires.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CVAR_UPDATE")
f:SetScript("OnEvent", function(self, event, cvarName, value)
    if cvarName == "cameraDistanceMax" then
        print("Max camera distance is now", value)
    end
end)
```

- The event fires at the start of the next frame, not inside the call that
  changed the cvar. A cvar that changes more than once in one frame fires
  once, with the value it has then. One that changes and changes back within
  a frame fires nothing.
- Setting a cvar to the value it already has fires nothing, and so does
  registering a cvar.
- `cvarName` is spelled as the game spells the cvar, whatever case the call
  that changed it used.
- A cvar that `GetCVar` can't see never fires.
- When `SetCVar`, `C_CVar.SetCVar` or `C_CVar.SetCVarBitfield` gets a
  `scriptCVar` argument, `CVAR_UPDATE(scriptCVar, value)` also fires at once,
  inside the call. The change fires again by the cvar's name at the start of
  the next frame.

### `CVarCallbackRegistry`

A callback registry for cvar changes, in the world. Register a function for
one cvar by the cvar's name:

```lua
CVarCallbackRegistry:RegisterCallback("cameraDistanceMax", function(owner, value)
    print("Max camera distance is now", value)
end, MyAddon)

CVarCallbackRegistry:UnregisterCallback("cameraDistanceMax", MyAddon)
```

The function runs when `CVAR_UPDATE` fires for that cvar, and gets the owner
and the new value. Without an owner, `RegisterCallback` makes one and returns
it. `RegisterCallbackForAllCVarUpdates(func [, owner])` registers for every
cvar; its function gets `(owner, cvarName, value)`. The registry is a
`CallbackRegistryMixin`, so its other methods work too.

| Method | Returns |
|---|---|
| `GetCVarValue(cvar)` | The value, as `GetCVar` returns it. |
| `GetCVarValueBool(cvar)` | `false` for `"0"` and for a name that isn't a cvar, else `true`. |
| `GetCVarNumberOrDefault(cvar)` | The value as a number, or the default as a number when the value isn't one. |
| `GetCVarBitfieldIndex(cvar, index)` | One bit of the cvar, as `C_CVar.GetCVarBitfield` reads it. |
| `GetCVarBitfieldDefault(cvar)` | The bits of the cvar's default as one number. Index 1 is the lowest bit. |

`SetCVarBitfieldMask(cvar, mask)` sets all the bits of a cvar from one number,
index 1 being the lowest bit.

`SetCVarCachable(cvar)` makes the registry keep the value it reads, and
update it when `CVAR_UPDATE` fires; `ClearCache(cvar)` drops the kept value.
Only Blizzard's own code fills the cache: for an addon, `GetCVarValue` always
reads the cvar.

### `CreateCVarAccessor(cvar, variableType)`

Returns an object that reads and writes one cvar as one Lua type:
`"boolean"`, `"number"` or `"string"`. Any other type raises an error.

```lua
local autoLoot = CreateCVarAccessor("autoLootDefault", "boolean")
autoLoot:GetValue()          -- true or false
autoLoot:SetValue(true)      -- sets "1"
autoLoot:GetDefaultValue()   -- the default, as a boolean
autoLoot:SetValue("1")       -- error: SetValue requires 'boolean' type
```

| Type | `GetValue()` and `GetDefaultValue()` | `SetValue(value)` |
|---|---|---|
| `"boolean"` | `false` for `"0"`, `true` for any other value | `"1"` or `"0"` |
| `"number"` | `tonumber` of the value | the number as text |
| `"string"` | the value | the string |

For a name that isn't a cvar, `GetValue` returns `nil` for the boolean and
number types and `""` for the string type. `SetValue` raises an error for a
value of another type. `CVarAccessorMixin` is the mixin behind the object.

### CVar helper globals

In the world:

| Function | What it does |
|---|---|
| `SetCVarToDefault(name)` | Sets the cvar to its default. |
| `GetCVarNumberOrDefault(name)` | Returns the value as a number, or the default as a number when the value isn't one. |
| `GetCVarBitfield(name, index)` / `SetCVarBitfield(name, index, value [, scriptCVar])` | `C_CVar.GetCVarBitfield` and `C_CVar.SetCVarBitfield` as globals. |
| `SetCVarTable(name, table)` | Stores a Lua table in the cvar, as text. |
| `GetCVarTable(name)` | Returns the table `SetCVarTable` stored, or `{}` for an empty cvar. |
| `GetCVarTableValue(name, key [, default])` | Returns one value of the stored table, or `default`. |
| `SetCVarTableValue(name, key, value)` | Changes one value of the stored table. |

The table goes through `C_EncodingUtil.SerializeCBOR` and `EncodeBase64`, so
it can hold what `SerializeCBOR` can.

```lua
RegisterCVar("myAddonState", "")
SetCVarTable("myAddonState", { scale = 1.2, locked = true })
GetCVarTableValue("myAddonState", "scale")   -- 1.2
```

---

## Duration

### `C_DurationUtil.CreateDuration()`

Returns a new `LuaDurationObject`: a span of time with a start, a total
length and a mod rate. A new object is a zero span at time `0`. Times are
`GetTime()` seconds.

```lua
local d = C_DurationUtil.CreateDuration()
d:SetTimeFromStart(GetTime(), 8)
d:GetRemainingDuration()   -- 8, then less each frame
d:GetElapsedPercent()      -- 0 to 1
```

| Method | Description |
|---|---|
| `SetTimeFromStart(startTime, duration [, modRate])` | Sets the span to `duration` seconds from `startTime`. |
| `SetTimeFromEnd(endTime, duration [, modRate])` | Sets the span to `duration` seconds that end at `endTime`. |
| `SetTimeSpan(startTime, endTime)` | Sets the span from `startTime` to `endTime`, with a mod rate of `1`. An end before the start gives a zero span at `startTime`. |
| `Reset()` / `SetToDefaults()` | Makes the span a zero span at time `0`, with a mod rate of `1`. |
| `Assign(other)` | Copies the span of another duration object into this one. |
| `Copy()` | Returns a new duration object with the same span. A change to one does not change the other. |
| `GetStartTime([modifier])` / `GetEndTime([modifier])` | Returns the start or the end. |
| `GetTotalDuration([modifier])` | Returns the length. |
| `GetElapsedDuration([modifier])` / `GetRemainingDuration([modifier])` | Returns the time gone and the time left. Before the start, nothing has gone. After the end, nothing is left. |
| `GetElapsedPercent([modifier])` / `GetRemainingPercent([modifier])` | The same, as a part of the length, from `0` to `1`. A zero span is all gone. |
| `HasStarted([modifier])` / `HasExpired([modifier])` / `IsActive([modifier])` | Returns `true` at or after the start, at or after the end, and between the two. A zero span has started and expired. |
| `IsZero()` | Returns `true` when the length is `0`. |
| `GetModRate()` | Returns the mod rate. |
| `FormatElapsedDuration(formatter [, modifier])` / `FormatRemainingDuration(...)` / `FormatTotalDuration(...)` | Returns the time gone, the time left or the length as text, made by a formatter from [`C_StringUtil.CreateNumericRuleFormatter`](#c_stringutilcreatenumericruleformatter), [`CreateAbbreviatedNumberFormatter`](#c_stringutilcreateabbreviatednumberformatter) or [`CreateSecondsFormatter`](#c_stringutilcreatesecondsformatter). |
| `EvaluateElapsedDuration(curve [, modifier])` / `EvaluateRemainingDuration(...)` / `EvaluateTotalDuration(...)` / `EvaluateElapsedPercent(...)` / `EvaluateRemainingPercent(...)` | Returns the value of `curve` (from [`C_CurveUtil`](#curve)) at the time gone, the time left, the length, or the part gone or left (`0` to `1`). A curve of numbers gives a number, and a curve of colors gives a new `ColorMixin`. The curve is necessary. |
| `GetClock()` | Returns `nil`: the span runs on `GetTime()`. |
| `GetClockTime()` | Returns `GetTime()`. |
| `HasSecretValues()` | Returns `false`. |

`modifier` is an `Enum.DurationTimeModifier`: `RealTime` (`0`, the
default) or `BaseTime` (`1`). The mod rate changes only `BaseTime`
answers: in base time the length is the real length divided by the mod
rate. A span set with `SetTimeFromStart` keeps its start, so at 1 second
into a 4 second span with a mod rate of `2`, the base time length is 2
seconds and 1 second is left. A span set with `SetTimeFromEnd` keeps its
end, and its base time start moves later.

A wrong argument raises an error that shows the method's usage. A mod
rate that is not more than `0` counts as `1`. `tostring(duration)` gives
`"LuaDurationObject: <address>"`, and `getmetatable(duration)` is `false`.
You can store your own values on a duration object (`d.name = "cast"`),
except under its method names, which are read-only. `Copy` does not copy
them. Two values of the same duration object are equal (`==`).

`StatusBar:SetTimerDuration` takes a duration object; see
[`StatusBar` timer](#statusbar-timer).

### `UnitCastingDuration(unit)` / `UnitChannelDuration(unit)`

Returns a new duration object for the cast or the channel that
`UnitCastingInfo(unit)` or `UnitChannelInfo(unit)` returns, or nothing
when there is none. The span runs from the cast's start time to its end
time, in seconds.

The object does not change after you get it. When a cast is pushed back,
call the function again for the new end.

```lua
local d = UnitCastingDuration("target")
if d then
    print(d:GetRemainingDuration())
end
```

---

## Encoding

Encoding and serialization under `C_EncodingUtil`. Every string argument
and result is binary-safe: embedded NUL bytes are kept, except where a
function below says its source ends at the first NUL.

A `source` must be a string or a number. Anything else, or a missing
argument, raises the call's usage error, for example
`bad argument #1 to '?' (Usage: local output = C_EncodingUtil.EncodeHex(source))`.
An enum argument must be `nil` or a number in the enum's range.

`Constants.EncodingLimits` holds the limits below:
`EncodingDecompressSizeLimit` (`104857600`, 100 MiB) and
`EncodingStackSizeLimit` (`100`).

### `C_EncodingUtil.EncodeHex` / `DecodeHex`

`EncodeHex(source)` returns two lowercase hex digits per byte.
`DecodeHex(source)` is the inverse and reads either case.

```lua
C_EncodingUtil.EncodeHex("Hi")     -- "4869"
C_EncodingUtil.DecodeHex("4869")   -- "Hi"
```

`DecodeHex` reads its source up to the first NUL byte. An odd number of
characters raises an error. The result is always half as long as the
source: from the first character that isn't a hex digit, the bytes are
zero.

### `C_EncodingUtil.EncodeBase64` / `DecodeBase64`

`EncodeBase64(source [, variant])` and `DecodeBase64(source [, variant])`.
`variant` is an `Enum.Base64Variant`:

- `Enum.Base64Variant.Standard` (`0`, the default): the `+` and `/` alphabet.
- `Enum.Base64Variant.StandardUrlSafe` (`1`): the `-` and `_` alphabet.

Encoding always pads with `=`. Decoding never fails: it reads both
alphabets whatever the variant, skips any other character, and stops at
the first `=`. Characters at the end that don't make a full group of four
and have no `=` after them are dropped.

```lua
C_EncodingUtil.EncodeBase64("Man")                                              -- "TWFu"
C_EncodingUtil.EncodeBase64("\255\255\254", Enum.Base64Variant.StandardUrlSafe) -- "___-"
C_EncodingUtil.DecodeBase64("TWFu")                                             -- "Man"
```

### `C_EncodingUtil.CompressString` / `DecompressString`

`CompressString(source [, method [, level]])` and
`DecompressString(source [, method])`. `method` is an
`Enum.CompressionMethod`, the same for both calls:

- `Enum.CompressionMethod.Deflate` (`0`, the default): raw deflate, no header or checksum.
- `Enum.CompressionMethod.Zlib` (`1`): a zlib header.
- `Enum.CompressionMethod.Gzip` (`2`): a gzip header.

`level` is an `Enum.CompressionLevel`: `Default` (`0`, the default),
`OptimizeForSpeed` (`1`) or `OptimizeForSize` (`2`).

`DecompressString` does not detect the format: pass the method the data
was compressed with. Corrupt or truncated data raises
`DecompressString(): internal decompression error`, and output past 100 MiB
raises a size-limit error.

```lua
local packed = C_EncodingUtil.CompressString(text, Enum.CompressionMethod.Zlib)
C_EncodingUtil.DecompressString(packed, Enum.CompressionMethod.Zlib) == text   -- true
```

### `C_EncodingUtil.SerializeJSON` / `DeserializeJSON`

`SerializeJSON(value [, options])` returns `value` as JSON text.

- `nil` is `null`. Whole numbers are written as integers.
- A table whose keys are exactly `1` to `n` is an array (an empty table
  is `[]`). Any other table is an object, and must have only string keys.
- Object keys come in the order `next` gives them.

These raise an error: infinity or NaN, a key that isn't a string, a table
that contains itself, tables nested more than 100 deep, and a function,
userdata or thread. With `options = { ignoreSerializationErrors = true }`,
such a value is written as `null` and such a key is skipped.

`DeserializeJSON(source)` returns the value. `null` becomes `nil` (a hole
in an array, a missing field in an object), and the last of two equal
keys wins. The source ends at its first NUL byte. A source that doesn't
start with a JSON value raises an error. An error after an array or
object has started ends it and returns what was read: `"[1,2,x"` gives
`{1, 2}`.

```lua
C_EncodingUtil.SerializeJSON({ 1, 2, 3 })          -- "[1,2,3]"
C_EncodingUtil.SerializeJSON({ name = "Bob" })     -- {"name":"Bob"}
local t = C_EncodingUtil.DeserializeJSON('{"x":10,"y":[true,null]}')
-- t.x == 10, t.y[1] == true, t.y[2] == nil
```

### `C_EncodingUtil.SerializeCBOR` / `DeserializeCBOR`

`SerializeCBOR(value [, options])` returns `value` as CBOR bytes.

- Strings are byte strings. Whole numbers are integers; other numbers use
  the shortest float that holds them exactly.
- A table whose keys are all whole numbers from `1` up, with the largest
  key at most twice the number of keys, is an array as long as the largest
  key, with `null` in the holes. Any other table is a map, with keys of
  any type in the order `next` gives them.

A table that contains itself, tables nested more than 100 deep, and a
function, userdata or thread raise an error. With
`options = { ignoreSerializationErrors = true }`, such a value is written
as `undefined`.

`DeserializeCBOR(source)` returns one value for each item in the source,
at most 100. `null` and `undefined` become `nil`; text and byte strings
become strings. Tags, indefinite lengths and incomplete data raise an
error.

```lua
local blob = C_EncodingUtil.SerializeCBOR({ id = 7, tags = { "a", "b" } })
local t = C_EncodingUtil.DeserializeCBOR(blob)
-- t.id == 7, t.tags[1] == "a"
```

---

## Events

### `C_EventUtils.IsEventValid(eventName)`

Returns `true` if `eventName` names an event a frame can register for
(`frame:RegisterEvent(eventName)` would succeed), and `false` for an
unknown or empty name. A non-string argument raises the usage error.

```lua
C_EventUtils.IsEventValid("PLAYER_LOGIN")           -- true
C_EventUtils.IsEventValid("GET_ITEM_INFO_RECEIVED") -- true
C_EventUtils.IsEventValid("NOT_A_REAL_EVENT")       -- false
```

It covers every game event and every event WrathClassicAPI adds.

### `Frame:RegisterUnitEvent(event, unit1 [, unit2, ...])`

Registers the frame for `event`, but only delivers it when the event's
first argument is one of the given unit tokens. Returns `true` when the
registration changed, and `false` when the frame already had this exact
registration or the event does not exist.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_HEALTH", "player", "target")
f:SetScript("OnEvent", function(self, event, unit)
    print(event, unit)  -- only "player" or "target"
end)
```

- Up to four units are read. Reading stops at the first argument that
  is not a string. With no unit, this is a plain `RegisterEvent`.
- Unit tokens compare case-insensitively.
- Events whose first argument isn't a string are delivered unfiltered.
- The last registration wins. `RegisterUnitEvent` replaces the units of
  an earlier registration, or adds them to an unfiltered one.
  `RegisterEvent` removes the units, so the frame gets the event for
  every unit.
- `UnregisterEvent` and `UnregisterAllEvents` remove the filter.

### `Frame:IsEventRegistered(event)`

Returns `true` if the frame is registered for `event`, else `false`.
For a `RegisterUnitEvent` registration, the units follow, in lower case
and in the order they were given. Otherwise the second return is `nil`.

```lua
f:RegisterUnitEvent("UNIT_HEALTH", "player", "target")
f:IsEventRegistered("UNIT_HEALTH")  -- true, "player", "target"
f:RegisterEvent("PLAYER_LOGIN")
f:IsEventRegistered("PLAYER_LOGIN") -- true, nil
f:IsEventRegistered("UNIT_MANA")    -- false, nil
```

### `GET_ITEM_INFO_RECEIVED` event

Payload: `itemID, success`

Fires when item data that a lookup asked for has loaded. A lookup asks
for the data when it finds nothing cached:

- `GetItemInfo(item)` and `C_Item.GetItemInfo(item)`
- The `C_Item.Get*ByID(item)` getters
- `C_Item.GetItemInfoInstant(item)` and `C_Item.DoesItemExistByID(item)`,
  for an item the server adds that the client does not ship

Your carried items and the items in your bank are also requested on
login, and the event fires for each one that was not cached. A lookup
that finds the data cached fires nothing. `success` is `false` if the
server has no such item.

If an item is also requested with `C_Item.RequestLoadItemData(ByID)`
while it loads, `ITEM_DATA_LOAD_RESULT` fires for it as well.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GET_ITEM_INFO_RECEIVED")
f:SetScript("OnEvent", function(self, event, itemID, success)
    print("cache filled for", itemID, "success:", success)
end)
```

### `ITEM_DATA_LOAD_RESULT` event

Payload: `itemID, success`

Fires once for each `C_Item.RequestLoadItemData(ByID)` call, with
`success` set to `false` if the server has no such item. For an item
that is already cached it fires immediately, before the call returns.
Otherwise it fires when the data loads. Several calls for the same item
during one load fire it once.

If a lookup such as `GetItemInfo` also asked for the item while it
loads, `GET_ITEM_INFO_RECEIVED` fires for it as well.

### `QUEST_DATA_LOAD_RESULT` event

Payload: `questID, success`

Fires when quest data asked for with `C_QuestLog.RequestLoadQuestByID` is
available. `success` is `true` once the data has loaded, `false` if the
server has no such quest. After it fires,
`C_QuestLog.GetTitleForQuestID(questID)` returns the title.

It fires for every request, including one for a quest that is
already cached. Repeated requests for the same quest while its data
is still loading share one event.

### `QUEST_TURNED_IN` event

Payload: `questID, xpReward, moneyReward`

Fires when the server confirms a quest turn-in (hooked at the quest-complete
processor that runs on `SMSG_QUESTGIVER_QUEST_COMPLETE`).

`xpReward` and `moneyReward` (copper) are the amounts the player **actually
receives** — the server's XP/money rate multipliers are already applied, so on a
custom-rate server this is the real granted XP, not the base quest value.
`xpReward` is `0` at max level (the server converts it to money).

### `QUEST_REMOVED` event

Payload: `questID`

Fires when a quest leaves the quest log for any reason — turned in,
abandoned, or auto-failed. Derived by diffing the quest log across the
engine's log rebuild, so it's independent of *why* the quest left. On a
turn-in you see `QUEST_TURNED_IN` (when the server confirms the turn-in)
and `QUEST_REMOVED` (when the log updates).

### `BAG_UPDATE_DELAYED` event

Payload: *(none)*

Fires once at the end of any frame in which one or more `BAG_UPDATE` events
fired. Register for this instead of `BAG_UPDATE` and rescan bags a single time
per frame, no matter how many slots changed.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("BAG_UPDATE_DELAYED")
f:SetScript("OnEvent", function() RescanBags() end)   -- runs at most once per frame
```

During a loading screen the event holds; the first in-world frame fires it once
for the settled inventory. Same coalescing behavior as modern WoW.

### `INVENTORY_SEARCH_UPDATE` event

Payload: *(none)*

Fires when `C_Container.SetItemSearch` changes the bag search. Read
`isFiltered` from `C_Container.GetContainerItemInfo` again to show the new
result.

### `PLAYER_SWING` event

Payload: `swingDuration, swingType`

Fires each time one of your attack timers resets.

- **`swingDuration`** (number) — seconds from now until the next attack
  of this type.
- **`swingType`** — an [`Enum.PlayerSwingType`](#enumplayerswingtype)
  value: which timer reset.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SWING")
f:SetScript("OnEvent", function(self, event, swingDuration, swingType)
    if swingType == Enum.PlayerSwingType.MainHand then
        MainHandBar_Start(swingDuration)
    end
end)
```

These change a timer:

- A main-hand or off-hand attack lands or misses: that hand and the
  ranged timer reset. The other hand is held back to at least 0.2
  seconds, so the two never land together.
- An on-next-swing ability (Heroic Strike, Cleave, Maul, Raptor Strike)
  goes off: the same as a main-hand attack, which it replaces.
- Auto Shot or a wand's Shoot fires: every timer resets.
- You finish casting a spell that interrupts auto-attacks: every timer
  resets. An instant cast of a spell that normally has a cast time,
  such as a Pyroblast after Presence of Mind or an Exorcism after Art
  of War, does not reset them.
- You cast a spell that leaves auto-attacks alone, such as Slam: the
  melee timers stop while you cast, and continue when the cast ends or
  is cancelled.
- You start attacking a target in melee range while your off hand is
  ready: the off hand waits until half a main-hand swing after the next
  main-hand attack.

Several attacks can land at the same moment, such as an extra attack
from Windfury. The event still fires once per timer, not once per
attack. When you parry, the server speeds up your next attack, so
`swingDuration` can be shorter than your weapon speed.

The off-hand timer only reports while you dual wield, and the ranged
timer only while a bow, gun, crossbow, thrown weapon or wand is
equipped. An attack you start out of melee range does not fire the
event until a swing can actually land.

### `PLAYER_SWING_RANGE_UPDATE` event

Payload: `swingType, isInRange, checksRange`

Fires when your current target moves into or out of range for a swing
type that has range checking on. See
[`C_SwingTimer.EnableRangeCheck`](#c_swingtimerenablerangecheckswingtype-enable).

- **`swingType`** — the [`Enum.PlayerSwingType`](#enumplayerswingtype)
  value this update is for.
- **`isInRange`** (boolean) — `true` when the target is in range. Ignore
  it when `checksRange` is `false`.
- **`checksRange`** (boolean) — `false` when no range check was
  possible: there is no current target, the target can't be attacked,
  or no weapon is equipped for this swing type.

### `SOUNDKIT_FINISHED` event

Payload: `soundHandle`

Fires when a sound played with `runFinishCallback` set to `true` ends.
`soundHandle` is the handle
[`PlaySound`](#playsoundsoundkitid-channel-forcenoduplicates-runfinishcallback)
returned for it.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("SOUNDKIT_FINISHED")
f:SetScript("OnEvent", function(self, event, soundHandle)
    print("finished:", soundHandle)
end)

PlaySound(8959, "SFX", nil, true)
```

Sounds played without `runFinishCallback` report nothing. The event
arrives on the first frame after the sound ends.

### `PLAYER_ENTERING_WORLD` payload

Payload: `isInitialLogin, isReloadingUi`

`PLAYER_ENTERING_WORLD` tells you why it fired.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_ENTERING_WORLD")
f:SetScript("OnEvent", function(self, event, isInitialLogin, isReloadingUi)
    if isInitialLogin then
        -- logged in from character select
    elseif isReloadingUi then
        -- /reload
    else
        -- came out of a loading screen: instance, portal, boat, etc.
    end
end)
```

| Argument | Meaning |
|---|---|
| `isInitialLogin` | `true` on a login from character select, including logging out and back in. |
| `isReloadingUi` | `true` after a `/reload`. |

Both are `false` after any other loading screen, and they are never both
`true`. Handlers that ignore the arguments work as before.

### `CURSOR_CHANGED` event

Payload: `isDefault, newCursorType, oldCursorType, oldCursorVirtualID`

Fires when the kind of thing the cursor holds changes, and says what it
held before.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("CURSOR_CHANGED")
f:SetScript("OnEvent", function(self, event, isDefault, newType, oldType, oldID)
    if newType == Enum.UICursorType.Item then
        -- an item was just picked up; GetCursorInfo() has the details
    end
end)
```

| Argument | Meaning |
|---|---|
| `isDefault` | `true` when the cursor is now empty. |
| `newCursorType` | What the cursor holds now, as an `Enum.UICursorType` value. |
| `oldCursorType` | What it held before, as an `Enum.UICursorType` value. |
| `oldCursorVirtualID` | The previous content's number: an itemID, spellID, macro slot, merchant slot, equipment set ID, or a money amount in copper. `0` when the cursor was empty, and for a pet action or a stabled pet. |

`Enum.UICursorType` holds every value from `Default` (0) to
`Outfit` (21). The cursor can hold these:

| Value | Name | What's on the cursor |
|---|---|---|
| 0 | `Default` | Nothing |
| 1 | `Item` | An item from your bags, your equipment, or an action bar |
| 2 | `Money` | Money from your purse |
| 3 | `Spell` | A spell, companion or mount |
| 4 | `PetAction` | A pet action bar button |
| 5 | `Merchant` | An item from a merchant |
| 7 | `Macro` | A macro |
| 8 | `Ammo` | The item in your ammo slot |
| 9 | `Pet` | A stabled pet |
| 10 | `GuildBank` | An item from the guild bank |
| 11 | `GuildBankMoney` | Money from the guild bank |
| 12 | `EquipmentSet` | An equipment set |

`CURSOR_UPDATE` still fires as before, so nothing that listens to it
needs changing. Prefer `CURSOR_CHANGED` for new code, because it reports
every kind of cursor. `CURSOR_UPDATE` describes a new holding only for
items: picking up money, a spell, a macro, a pet action, a stabled pet or
an equipment set gives one `CURSOR_UPDATE` that describes an *empty*
cursor, and nothing once the new content is in place.

`CURSOR_CHANGED` fires only when the cursor type changes. Swapping one
held item for another, or one spell for another, keeps the type and
fires nothing. It arrives on the frame after the change.

### `WEAPON_SLOT_CHANGED` event

Payload: *(none)*

Fires when the item in a weapon slot changes: main hand (16), off hand
(17) or ranged (18). Equipping, unequipping and swapping all fire it.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("WEAPON_SLOT_CHANGED")
f:SetScript("OnEvent", function()
    SwingBars_ReadWeapons()
end)
```

Use it instead of `PLAYER_EQUIPMENT_CHANGED` when only the weapons
matter, such as for a swing timer bar or anything that reads
`UnitAttackSpeed` and `UnitRangedDamage` again.

Paladins, Shamans, Druids and Death Knights hold a relic (Libram, Totem,
Idol or Sigil) in slot 18 instead of a ranged weapon. A relic isn't a
weapon, so changing it doesn't fire the event.
`UnitHasRelicSlot("player")` tells you which kind of slot 18 you have.

The event fires at most once a frame. One action that changes two weapon
slots, such as a two-hander replacing a one-hander and an off-hand,
fires it once.

### `HEARTHSTONE_BOUND` event

Payload: *(none)*

Fires each time you bind your hearthstone, including a rebind at the
inn you're already bound to. `GetBindLocation()` returns the new
location by the time the event fires.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("HEARTHSTONE_BOUND")
f:SetScript("OnEvent", function()
    print("Hearthstone set to " .. GetBindLocation())
end)
```

It doesn't fire at login or when you change maps.

### `INCOMING_RESURRECT_CHANGED` event

Payload: `unitTarget`

Fires when a resurrection cast at a unit starts or stops. `unitTarget` is
the unit token. The event gives no value.
[`UnitHasIncomingResurrection`](#unithasincomingresurrectionunit) gives the
new value.

The event fires one time for each token that names the unit, for example
`"party1"` and `"target"`. If the cast is at the corpse of a released player,
`unitTarget` names that player.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("INCOMING_RESURRECT_CHANGED")
f:SetScript("OnEvent", function(self, event, unitTarget)
    print(unitTarget, UnitHasIncomingResurrection(unitTarget))
end)
```

To get the event for some units only, use
[`Frame:RegisterUnitEvent`](#frameregisteruniteventevent-unit1--unit2-).

### `GROUP_ROSTER_UPDATE` event

Payload: *(none)*

Fires once at the end of any frame in which your group changed: a member
joined or left, the leader or loot method changed, members moved between
raid subgroups, or you joined or left a group. Register for this instead of
`PARTY_MEMBERS_CHANGED` and `RAID_ROSTER_UPDATE` and rebuild your group
display a single time per frame.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GROUP_ROSTER_UPDATE")
f:SetScript("OnEvent", function() RebuildRoster() end)
```

### `GROUP_JOINED` / `GROUP_FORMED` / `GROUP_LEFT` events

Payload: `category`

`GROUP_JOINED` fires when you join a group, and `GROUP_LEFT` fires when you
leave one. `GROUP_FORMED` fires right after each `GROUP_JOINED`.
`category` names the group, as for [`IsInGroup`](#isingroupgrouptype):

| `category` | Group |
|---|---|
| `LE_PARTY_CATEGORY_HOME` (1) | Your own party or raid |
| `LE_PARTY_CATEGORY_INSTANCE` (2) | Your battleground or arena group |

Entering a battleground while you're in a party fires `GROUP_JOINED` with
category `2` alone, because your home group stays. Leaving the battleground
fires `GROUP_LEFT` with category `2`.

These events fire before the `GROUP_ROSTER_UPDATE` of the same change. A
`/reload` fires none of them. After a login, the first roster update fires
`GROUP_JOINED` for each group that you're in. The second payload value of
these events, `partyGUID`, is always `nil`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("GROUP_LEFT")
f:SetScript("OnEvent", function(self, event, category)
    if category == LE_PARTY_CATEGORY_HOME then
        ClearRaidMarks()
    end
end)
```

### `UNIT_POWER_UPDATE` / `UNIT_POWER_FREQUENT` / `UNIT_MAXPOWER` events

Payload: `unitTarget, powerType`

`UNIT_POWER_UPDATE` and `UNIT_POWER_FREQUENT` fire when a unit's power
changes. `UNIT_MAXPOWER` fires when its maximum power changes. `powerType`
is the token of the power that changed, the second value that
`UnitPowerType` returns:

`"MANA"`, `"RAGE"`, `"FOCUS"`, `"ENERGY"`, `"HAPPINESS"`, `"RUNIC_POWER"`

They fire for every change of every power type, the same as `UNIT_MANA`,
`UNIT_RAGE`, `UNIT_MAXMANA` and the others, so one handler covers all power
types. Each event fires one time for each token that names the unit, for
example `"player"` and `"target"`.

```lua
local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_POWER_UPDATE", "player")
f:SetScript("OnEvent", function(self, event, unitTarget, powerType)
    if powerType == "RUNIC_POWER" then
        UpdateRunicPowerBar()
    end
end)
```

Rune changes fire `RUNE_POWER_UPDATE`, not these events.

---

## Expansion

### `GetClassicExpansionLevel()`

Returns the integer identifying the expansion this client targets.
Fixed at compile time for WrathClassicAPI:

```lua
GetClassicExpansionLevel()  -- always 2 (LE_EXPANSION_WRATH_OF_THE_LICH_KING)
```

### `ClassicExpansionAtLeast(level)`

Returns `true` iff `level <= GetClassicExpansionLevel()`. Useful for
addons that want to guard "this code path is for WotLK or later":

```lua
if ClassicExpansionAtLeast(LE_EXPANSION_WRATH_OF_THE_LICH_KING) then
    -- WotLK-or-newer code path
end
```

### `ClassicExpansionAtMost(level)`

Returns `true` iff `level >= GetClassicExpansionLevel()`. Mirror of
`ClassicExpansionAtLeast` for upper-bound checks.

---

## Font Strings

### Font string metrics

These methods measure a font string's text, and limit how many lines it can
wrap to.

| Method | Description |
|---|---|
| `FontString:GetUnboundedStringWidth()` | Returns the width of the whole text on one line, as if nothing limited the width. Returns `0` when there is no text or no font. |
| `FontString:GetLineHeight()` | Returns the height of one line of text. The line spacing (`GetSpacing`) is not included. Returns `0` when there is no font. |
| `FontString:GetNumLines()` | Returns the number of lines the whole text wraps to at the font string's current width. `SetMaxLines` does not change it. Returns `0` when there is no text or no font. |
| `FontString:GetWrappedWidth()` | Returns the width of the widest line of the text as it wraps at the font string's current width. Returns `0` when there is no text or no font. |
| `FontString:IsTruncated()` | Returns `true` when the text does not fit and is shown shortened, ending in `...`. |
| `FontString:SetTextToFit([text])` | Sets the text, as `SetText` does, and removes the font string's own width, so that it is as wide as the text on one line. With no `text`, the text is cleared. |
| `FontString:SetMaxLines(maxLines)` | Sets the most lines the text can wrap to. Text past the last line is shortened to end in `...`. `0` removes the limit. `maxLines` is required. |
| `FontString:GetMaxLines()` | Returns the line limit, or `0` when there is none. |

The width, height and truncation are for the size the text is drawn at, after
any pending layout change. You can call them right after `SetText`,
`SetWidth` or `SetPoint`.

```lua
-- A one-line label that shows the whole name in a tooltip when it is cut off.
label:SetWidth(120)
label:SetMaxLines(1)
label:SetText(name)
if label:IsTruncated() then
    owner.fullName = name
end

-- Show a "more" button when the description wraps past three lines.
body:SetText(description)
moreButton:SetShown(body:GetNumLines() > 3)
```

In XML, use the font string attribute `maxLines="2"`.

---

## Frames

### `Frame:SetPropagateKeyboardInput(propagate)` / `Frame:GetPropagateKeyboardInput()`

A frame with an `OnKeyDown`, `OnKeyUp` or `OnChar` script normally keeps
every key it gets. Movement keys and key bindings stop working while it is
shown. When `propagate` is true, the frame's scripts still run, and then the
key also goes to the frames below it and to the key bindings.

```lua
local watcher = CreateFrame("Frame", nil, UIParent)
watcher:EnableKeyboard(true)
watcher:SetScript("OnKeyDown", function(self, key)
    -- Keep ESCAPE; let every other key through.
    self:SetPropagateKeyboardInput(key ~= "ESCAPE")
    if key == "ESCAPE" then
        CloseMyPanel()
    end
end)
```

The frame reads the setting after its `OnKeyDown` or `OnChar` script runs,
so the script can decide about the key it was given.

`propagate` is required. A value other than `false` and `nil` counts as
true. `GetPropagateKeyboardInput()` returns `true` or `false`.

The frame keeps the key up for a key that it kept, and only for that key.
A protected frame always keeps its keys. An edit box passes on its key
presses but never the text that is typed into it.

In XML, use the frame attribute `propagateKeyboardInput="true"`.

### `Frame:SetClipsChildren(clipsChildren)` / `Frame:DoesClipChildren()`

When `clipsChildren` is true, the frame's own textures and font strings, and
every frame under it, draw only inside the frame's rect. The mouse reaches
them only there. A list or panel can hold content that is larger than the
panel and show only the part inside it.

```lua
local viewport = CreateFrame("Frame", nil, UIParent)
viewport:SetSize(200, 120)
viewport:SetPoint("CENTER")
viewport:SetClipsChildren(true)

local content = CreateFrame("Frame", nil, viewport)
content:SetSize(200, 400)
content:SetPoint("TOPLEFT")
-- Rows below the first 120 pixels are hidden until content moves up.
```

`clipsChildren` is required. A value other than `false` and `nil` counts as
true. `DoesClipChildren()` returns `true` or `false`.

The clipped frames keep their own strata and levels. A frame clipped by more
than one frame draws only where all of their rects meet. The rect is the
frame's hit rect, so `SetHitRectInsets` also changes the clip.

In XML, use the frame attribute `clipChildren="true"`.

### Mouse clicks and mouse motion

A frame takes two kinds of mouse input, and each can be turned on or off on
its own:

- **Clicks:** `OnMouseDown`, `OnMouseUp`, `OnClick` and drags.
- **Motion:** `OnEnter`, `OnLeave`, tooltips on hover, and `GetMouseFocus()`.

Hover goes to the top frame under the cursor whose motion is on. A click goes
to the top frame under the cursor whose clicks are on, even when another
frame holds the hover. A frame that takes neither lets the click through to
the frames below it, or to the world.

| Method | Description |
|---|---|
| `Frame:SetMouseClickEnabled([enabled])` | Turns clicks on or off. Missing counts as `false`. |
| `Frame:SetMouseMotionEnabled([enabled])` | Turns motion on or off. Missing counts as `false`. |
| `Frame:EnableMouseMotion([enable])` | The same as `SetMouseMotionEnabled`. |
| `Frame:IsMouseClickEnabled()` | Returns `true` when the frame takes clicks. |
| `Frame:IsMouseMotionEnabled()` | Returns `true` when the frame takes motion. |
| `Frame:SetPropagateMouseClicks(propagate)` | When `true`, a click on the frame also goes to the next frame under the cursor that takes clicks. `propagate` is required. |
| `Frame:CanPropagateMouseClicks()` | Returns `true` when the frame passes its clicks on. |
| `Frame:SetPassThroughButtons([button, ...])` | Names the mouse buttons the frame lets through. A click with one of them goes to the frame below it, or to the world. With no names, the frame takes every button again. |

`EnableMouse(enable)` turns both halves on or off together. `IsMouseEnabled()`
returns `1` only when both halves are on.

```lua
-- A highlight that shows a tooltip but lets clicks reach the button under it.
overlay:SetMouseMotionEnabled(true)
overlay:SetMouseClickEnabled(false)

-- A list row that handles left clicks and lets right clicks reach the list.
row:SetPassThroughButtons("RightButton")

-- A frame that reacts to a click and lets the frame below handle it too.
watcher:EnableMouse(true)
watcher:SetPropagateMouseClicks(true)
```

Button names are `LeftButton`, `RightButton`, `MiddleButton`, and `Button4`
to `Button31`. A name that is not a button is ignored. An argument that is
not a string raises an error.

When a click propagates, each frame gets `OnMouseDown`, then `OnMouseUp`
when the button is released, in order from the top. Each frame can start its
own drag.

When a frame's clicks are turned off during a press, it gets no `OnMouseUp`
for that press. When its motion is turned off while the cursor is over it,
it gets `OnLeave`.

During combat, addon code cannot change these settings on a protected frame,
as with `EnableMouse`. The attempt raises `ADDON_ACTION_BLOCKED`.

In XML, use these frame attributes:

| Attribute | Effect |
|---|---|
| `enableMouseClicks="true"` | Turns clicks on. |
| `enableMouseMotion="true"` | Turns motion on. |
| `propagateMouseInput="Clicks"` (or `"Both"`) | Passes clicks on. |
| `propagateMouseInputMask="Clicks"` (or `"Both"`) | Stops the frame from passing clicks on, even after `SetPropagateMouseClicks(true)`. |
| `passThroughButtons="LeftButton, RightButton"` | Lets those buttons through. |

### Mouse motion through stacked frames

A frame can pass mouse motion on to the frame under it. Then both frames have
the hover at the same time: both get `OnEnter` and `OnLeave`, and both show
their tooltips and highlights. The frame below can pass motion on again, so
any number of stacked frames can share the hover.

| Function | Description |
|---|---|
| `Frame:SetPropagateMouseMotion(propagate)` | When `true`, the next frame under the cursor that takes motion also gets the hover. `propagate` is required. The hover changes at the next mouse move. |
| `Frame:CanPropagateMouseMotion()` | Returns `true` when the frame passes motion on. |
| `Frame:IsMouseMotionFocus()` | Returns `true` when the frame has the hover. |
| `GetMouseFoci()` | Returns a table of the frames that have the hover, from the top down. The table is empty when no frame has it. |

`GetMouseFocus()` returns the top frame of `GetMouseFoci()`.

When the cursor moves, the frames that lose the hover get `OnLeave` first,
from the top down. Then the frames that get the hover get `OnEnter`, from the
top down. A frame that keeps the hover gets neither. A frame that is hidden,
or whose motion is turned off, gets `OnLeave` at once.

```lua
-- A glow over an action button: it reacts to the hover, and the button
-- still shows its tooltip and takes its clicks.
glow:SetMouseClickEnabled(false)
glow:SetMouseMotionEnabled(true)
glow:SetPropagateMouseMotion(true)
glow:SetScript("OnEnter", function(self) self.texture:Show() end)
glow:SetScript("OnLeave", function(self) self.texture:Hide() end)
```

During combat, addon code cannot call `SetPropagateMouseMotion` on a protected
frame. The attempt raises `ADDON_ACTION_BLOCKED`.

In XML, `propagateMouseInput="Motion"` (or `"Both"`) passes motion on.
`propagateMouseInputMask="Motion"` (or `"Both"`) stops the frame from passing
motion on, even after `SetPropagateMouseMotion(true)`.

---

## Friend List

### `C_FriendList.GetNumFriends()` / `GetNumOnlineFriends()`

`GetNumFriends` returns how many players are on your friends list, online
and offline together. `GetNumOnlineFriends` returns how many of them are
online right now.

```lua
C_FriendList.GetNumFriends()         -- e.g. 12
C_FriendList.GetNumOnlineFriends()   -- e.g. 3
```

### `C_FriendList.GetFriendInfo(name)`

Returns a `FriendInfo` table for the friend with the given character name,
or `nil` if that name is not on your list. The name match is
case-insensitive.

```lua
local info = C_FriendList.GetFriendInfo("Sarahnity")
-- {
--   name = "Sarahnity", connected = true, level = 80,
--   className = "Druid", classFilename = "DRUID", area = "Dalaran",
--   guid = "0x000000000000ABCD", notes = "raid healer",
--   afk = false, dnd = false,
--   mobile = false, referAFriend = false, rafLinkType = 0,
-- }
```

Table fields:

- `name` — the friend's character name.
- `connected` — `true` when the friend is online.
- `level` — the friend's level, or `0` when unknown.
- `className` — localized class name, or `nil` when unknown.
- `classFilename` — locale-independent class token (`"WARRIOR"`,
  `"MAGE"`, …), or `nil` when unknown. Present whenever `className` is.
  This is the key for `RAID_CLASS_COLORS` and other class tables, so you
  can color a friend's name without matching the localized class name.
- `area` — localized zone name, or `nil` when unknown. A friend inside a
  sub-area reports the zone it belongs to.
- `guid` — the friend's GUID string.
- `notes` — your note for this friend, or `nil` if none. Set it with
  [`SetFriendNotes`](#c_friendlistsetfriendnotesname-notes).
- `afk` / `dnd` — the friend's status flags.
- `referAFriend` — `true` when you and this friend are linked through
  Recruit-A-Friend.
- `mobile` / `rafLinkType` — always `false` / `0`.

Level, class, and area are only known for friends who are online. An
offline friend reports `level = 0` and no `className`, `classFilename`, or
`area`.

### `C_FriendList.GetFriendInfoByIndex(index)`

The same `FriendInfo` table, addressed by a 1-based list index instead of
a name. Returns `nil` for an index below 1 or above
[`GetNumFriends`](#c_friendlistgetnumfriends--getnumonlinefriends).

```lua
for i = 1, C_FriendList.GetNumFriends() do
    local info = C_FriendList.GetFriendInfoByIndex(i)
    print(info.name, info.connected, info.className, info.area)
end
```

See [`C_FriendList.GetFriendInfo`](#c_friendlistgetfriendinfoname) for the
field list.

### `C_FriendList.SetFriendNotes(name, notes)`

Sets your note for the friend with the given character name. Pass an
empty string to clear it. Returns `true` if the friend was found and the
note applied, `false` if that name is not on your list.

```lua
C_FriendList.SetFriendNotes("Sarahnity", "raid healer")
C_FriendList.SetFriendNotes("Sarahnity", "")   -- clears the note
```

The note is saved with your friends list and read back through the
`notes` field of [`GetFriendInfo`](#c_friendlistgetfriendinfoname).
`FRIENDLIST_UPDATE` fires when it changes, so the friends UI and
note-aware addons refresh.

### `C_FriendList.SetFriendNotesByIndex(index, notes)`

The same as
[`SetFriendNotes`](#c_friendlistsetfriendnotesname-notes), addressed by a
1-based list index instead of a name. Returns `false` for an index below 1
or above [`GetNumFriends`](#c_friendlistgetnumfriends--getnumonlinefriends).

```lua
C_FriendList.SetFriendNotesByIndex(1, "tank")
```

### `C_FriendList.IsFriend(token)`

Returns `true` if the player is on your friends list, `false` if not.

```lua
C_FriendList.IsFriend(UnitGUID("target"))    -- true if the target is a friend
C_FriendList.IsFriend("0x000000000000ABCD")
C_FriendList.IsFriend("Sarahnity")
C_FriendList.IsFriend("target")
```

`token` is a GUID string — the `"0x…"` form that `UnitGUID` returns. You
can also pass a character name or a unit token such as `"target"`. A GUID
or a name matches any friend, online or offline.

### `C_FriendList.IsIgnored(token)`

Returns `true` if the player is on your ignore list, `false` if not.

```lua
C_FriendList.IsIgnored("Bob")
C_FriendList.IsIgnored("0x000000000000ABCD")
C_FriendList.IsIgnored("target")
```

`token` is a GUID string, a character name, or a unit token such as
`"target"`. The ignore list stores GUIDs, not names. A GUID always
matches. A name matches only a player the client has seen this session —
the same players `GetIgnoreName` can name.

### `C_FriendList.IsIgnoredByGuid(guid)`

Returns `true` if the player with the given GUID is on your ignore list,
`false` if not.

```lua
C_FriendList.IsIgnoredByGuid(UnitGUID("target"))
C_FriendList.IsIgnoredByGuid("0x000000000000ABCD")
```

`guid` is a GUID string — the `"0x…"` form that `UnitGUID` returns. This
is the exact key the ignore list uses, so it works for every ignored
player.

---

## Glyphs

A **glyphID** names one glyph, such as Glyph of Fireball, whichever socket
it is in. `GetGlyphSocketInfo` returns the glyphID of the glyph in a socket,
and the calls below take it.

### `GetGlyphSocketInfo(socket [, talentGroup])` — glyphID

Returns a fifth value after `enabled, glyphType, glyphSpellID, icon`: the
`glyphID` of the glyph in the socket, or `nil` when the socket is empty.

```lua
local enabled, glyphType, glyphSpellID, icon, glyphID = GetGlyphSocketInfo(1)
```

### `C_GlyphInfo.GetGlyphInfoByID(glyphID)`

Returns `name, glyphType, isKnown, icon, spellID, link` for a glyph, or
nothing for an unknown glyphID or a glyph that no glyph item applies.

| Value | Type | Description |
|-------|------|-------------|
| `name` | string | The glyph's name, such as `"Glyph of Fireball"` |
| `glyphType` | number | `1` major, `2` minor, as `GetGlyphSocketInfo` returns it |
| `isKnown` | boolean | Always `false`: glyphs are items, not learned |
| `icon` | string | The icon texture path of the glyph's spell |
| `spellID` | number | The spell the glyph gives you |
| `link` | string | A glyph link, as `GetGlyphLink` makes it |

The first call reads the spell data once, so it can take a moment.

```lua
local name, glyphType, _, icon, spellID, link = C_GlyphInfo.GetGlyphInfoByID(glyphID)
```

### `C_GlyphInfo.GetGlyphLink(glyphIndex, glyphID)`

Returns a glyph link for `glyphID` in your socket `glyphIndex` (1 to 6).
Returns `""` for an empty socket, an unknown glyph, or `glyphIndex` 7 to 9,
and nothing for a higher index. A non-number argument raises a usage error.

```lua
local _, _, _, _, glyphID = GetGlyphSocketInfo(2)
if glyphID then
    ChatEdit_InsertLink(C_GlyphInfo.GetGlyphLink(2, glyphID))
end
```

### `GetPendingGlyphInfo()`

Returns the name of the glyph you are placing: after you use a glyph item,
until you click a socket or cancel. Returns nothing when you are not placing
a glyph.

```lua
local newGlyph = GetPendingGlyphInfo()
if newGlyph then
    print("Choose a socket for " .. newGlyph)
end
```

---

## Gossip

Table-shaped access to the open gossip window and to a quest giver's
greeting panel ("Current Quests / Available Quests"). The getters return
empty results when neither window is open. The selectors do nothing then.

A bad argument raises the call's usage error, for example
`bad argument #1 to 'SelectOption' (Usage: C_GossipInfo.SelectOption(optionID [, text, confirmed]))`.

### `C_GossipInfo.GetText()`

Returns the NPC's greeting text, or `""` when no gossip or greeting
window is open.

### `C_GossipInfo.GetOptions()`

Returns an array of `GossipOptionUIInfo` tables in display order:

| Field | Type | Notes |
|-------|------|-------|
| `gossipOptionID` | number | The option's ID. `SelectOption` takes it. |
| `name` | string | Option text. |
| `icon` | string | Texture path of the option's gossip-type icon, for example `Interface\GossipFrame\vendorGossipIcon`. Pass it to `SetTexture`. |
| `status` | number | Always `0` (Available). |
| `flags` | number | Always `0`. |
| `selectOptionWhenOnlyOption` | boolean | `true` when the window can skip itself and take this option if it is the only one: a non-gossip option (vendor, trainer, taxi, ...) on an NPC that does not force gossip. |
| `orderIndex` | number | 1-based display position. `SelectOptionByIndex` takes it, and it is the first argument of `GOSSIP_CONFIRM` and `GOSSIP_ENTER_CODE`. |
| `moneyCost` | number | Copper the option charges; `0` for a free option. |

### `C_GossipInfo.GetAvailableQuests()` / `GetActiveQuests()`

Return arrays of `GossipQuestUIInfo` tables. `GetAvailableQuests` lists
the quests the NPC offers. `GetActiveQuests` lists the quests in your log
that the NPC takes. Fields:

| Field | Type | Notes |
|-------|------|-------|
| `questID` | number | |
| `title` | string | |
| `questLevel` | number | |
| `isTrivial` | boolean | `true` for a grey (low-level) quest. |
| `frequency` | number | `Enum.QuestFrequency`: `Default` (0), `Daily` (1) or `Weekly` (2). |
| `repeatable` | boolean | `true` for a repeatable quest. |
| `isComplete` | boolean | Active quests only. `true` when the quest is ready to turn in. Same test as `C_QuestLog.ReadyForTurnIn`. |
| `isLegendary` | boolean | Always `false`. |
| `isIgnored` | boolean | Always `false`. |
| `isImportant` | boolean | Always `false`. |
| `isMeta` | boolean | Always `false`. |
| `questInfoID` | number | Always `0`. |

### `C_GossipInfo.GetNumOptions()` / `GetNumAvailableQuests()` / `GetNumActiveQuests()`

Return the number of entries that `GetOptions`, `GetAvailableQuests` and
`GetActiveQuests` would return.

### `C_GossipInfo.SelectOption(optionID [, text, confirmed])`

Selects the option whose `gossipOptionID` is `optionID`.

- `text` is the code for an option that asks for one. Without it, the
  call fires `GOSSIP_ENTER_CODE` and selects nothing.
- `confirmed` answers an option's confirm popup. Without a true value, an
  option that has a popup fires `GOSSIP_CONFIRM` and selects nothing.
- An option that costs more copper than you have shows the "not enough
  money" error.

The call does nothing when the ID is not in the current option list.

`GOSSIP_CONFIRM` and `GOSSIP_ENTER_CODE` pass the option's `orderIndex`,
not its `gossipOptionID`. To complete the popup, pass that value to
`SelectOptionByIndex`:

```lua
f:RegisterEvent("GOSSIP_CONFIRM")
f:SetScript("OnEvent", function(self, event, orderIndex, text, cost)
    C_GossipInfo.SelectOptionByIndex(orderIndex, "", true)
end)
```

### `C_GossipInfo.SelectOptionByIndex(orderIndex [, text, confirmed])`

Selects the option at the 1-based display position `orderIndex` (the
`orderIndex` field of `GetOptions`). `text` and `confirmed` work as in
`SelectOption`.

### `C_GossipInfo.SelectAvailableQuest(questID)` / `SelectActiveQuest(questID)`

Opens the offered quest, or the turn-in of the active quest, whose ID is
`questID`. Does nothing when the quest is not in that list.

### `C_GossipInfo.CloseGossip()`

Closes the gossip window, as clicking its close button does.

---

## Group

You can belong to two groups at once. Your own group is the **home**
group. Inside a battleground or an arena you're also in that match's
group, the **instance** group, and your home group waits for you
outside. `groupType` picks which one to ask about:

| `groupType` | Asks about |
|---|---|
| *(none)* | `IsInGroup`: either group. `IsInRaid`: your instance group when you're in one, else your home group |
| `LE_PARTY_CATEGORY_HOME` (1) | Your home group |
| `LE_PARTY_CATEGORY_INSTANCE` (2) | Your battleground or arena group |

A Dungeon Finder group is a home group.

### `IsInGroup([groupType])`

Returns `true` if you're in a party or a raid.

```lua
if IsInGroup() then
    SendChatMessage("ready check", IsInRaid() and "RAID" or "PARTY")
end

if IsInGroup(LE_PARTY_CATEGORY_INSTANCE) then
    SendChatMessage("incoming", "BATTLEGROUND")
end
```

### `IsInRaid([groupType])`

Returns `true` if you're in a raid. A party returns `false`.

```lua
local channel = IsInRaid() and "RAID" or "PARTY"
```

With no `groupType`, it asks about the group you're playing in: inside an
arena party, it returns `false` even while your home raid waits outside.

---

## Item

Every "ByID" call takes an `itemInfo`: an item ID, an item link or
`"item:N..."` string, an item name (of a cached item), or an item GUID
string. A missing argument, or one that is not a number or string, raises
the call's usage error; an item that doesn't exist returns nothing.

Every location-based call takes an `itemLocation` — see
[Argument shapes](#argument-shapes) below. A missing or malformed location,
or one that holds no item, raises the call's usage error (for example
`bad argument #1 to 'GetItemID' (Usage: local itemID = C_Item.GetItemID(itemLocation))`).
Check `C_Item.DoesItemExist` first when the slot may be empty.

### `C_Item.GetItemID(itemLocation)`

Returns the integer `itemID` at the given inventory location.

```lua
C_Item.GetItemID({equipmentSlotIndex = 16})           -- main hand item ID
C_Item.GetItemID({bagID = 0, slotIndex = 1})          -- first backpack slot
C_Item.GetItemID("0x4000000083ECA16C")                -- by GUID
```

### `C_Item.GetItemGUID(itemLocation)`

Returns the engine GUID string for the item at the given location,
in the form `"0xHHHHHHHHHHHHHHHH"` (uppercase, 18 chars including
the `0x` prefix). The returned string is stable across inventory moves and can be fed
back to any `C_Item.*` accessor that takes an `itemLocation`.

```lua
local guid = C_Item.GetItemGUID({equipmentSlotIndex = 16})
-- e.g. "0x4000000083ECA16C"
C_Item.GetItemQuality(guid)  -- works
```

### `C_Item.GetItemLocation(itemGUID)`

Inverse of `GetItemGUID`. Takes a GUID string
(`"0xHHHHHHHHLLLLLLLL"`, with or without the `0x` prefix) and
returns an `ItemLocation` object for where that item currently
lives in the player's inventory, or `nil` if it isn't held by the
player.

```lua
local guid = C_Item.GetItemGUID({bagID = 0, slotIndex = 1})
local loc = C_Item.GetItemLocation(guid)
loc:GetBagAndSlot()      -- 0, 1
C_Item.GetItemName(loc)  -- works on the returned object directly
```

The object is an `ItemLocationMixin`, the same as
`ItemLocation:CreateFromEquipmentSlot` / `CreateFromBagAndSlot` build:

- `equipmentSlotIndex` for items in character-pane slots 1..19
- `bagID` / `slotIndex` for items in the backpack (`0`), equipped bags
  (`1..4`), the keyring (`-2`), and — while the bank is open — the bank
  (`-1`) and bank bags (`5..11`)

It returns `nil` for unknown or malformed GUIDs, non-item GUIDs, items the
player doesn't hold (trade items, auction listings, mail), and equipped bags
themselves.

### `C_Item.GetItemInfo(item)`

Returns the full 18-value item info tuple, or nothing if the item isn't cached
yet or doesn't exist:

```lua
local itemName, itemLink, itemQuality, itemLevel, itemMinLevel, itemType,
      itemSubType, itemStackCount, itemEquipLoc, itemTexture, sellPrice,
      classID, subclassID, bindType, expansionID, setID, isCraftingReagent,
      itemDescription = C_Item.GetItemInfo(item)
```

`item` accepts any of retail's forms — item ID, item link, item name (of a
cached item), or an item GUID string.

```lua
C_Item.GetItemInfo(6948)
-- "Hearthstone", "|cffffffff|Hitem:6948:0:...|h[Hearthstone]|h|r", 1, 1, 1,
--  "Miscellaneous", "Junk", 1, "", "Interface\\Icons\\INV_Misc_Rune_01", 0,
--  15, 0, 0, 254, nil, false, ""
```

Notes on the 3.3.5 mapping:

- `itemTexture` is the icon **path** string (`"Interface\\Icons\\…"`), not a
  numeric fileID — same as the other `C_Item` icon accessors, so it feeds
  straight into `texture:SetTexture`.
- `bindType` is `0` none, `1` Bind on Pickup, `2` Bind on Equip, `3` Bind on
  Use, `4` Quest.
- `expansionID` is `254` (the Classic sentinel), and `isCraftingReagent` is
  always `false` — 3.3.5's item data has no such flag.
- `setID` is `nil` for an item that belongs to no set.
- `itemLink` is the same link the stock `GetItemInfo` returns. A link passed
  in keeps its enchant, gems, random suffix and seed, and a **random-enchant**
  link (e.g. `"… of the Bear"`) gives the suffixed `itemName` too. A bare item
  ID has none of these.

Sourced from the server-populated item-stats cache (the same record the stock
`GetItemInfo` reads). On a cache miss it starts a background query and returns
`nil` this call, so a follow-up after `GET_ITEM_INFO_RECEIVED` returns the data
— the modern async contract. For the fields available with no server round-trip,
use `GetItemInfoInstant`.

### `C_Item.GetItemInfoInstant(item)`

Returns 7 values from client-side data, with no server item query:

```lua
local itemID, itemType, itemSubType, equipLoc, icon, classID, subClassID
    = C_Item.GetItemInfoInstant(itemInfo)
```

`item` accepts any of retail's forms — item ID, item link, item name (of a
cached item), or an item GUID string. For any item shipped with the 3.3.5
client this is genuinely instant and never returns `nil` — you don't have to
have seen, hovered, or cached the item first.

```lua
C_Item.GetItemInfoInstant(6948)
-- 6948, "Miscellaneous", "Junk", "", "Interface\\Icons\\INV_Misc_Rune_01", 15, 0

C_Item.GetItemInfoInstant(7005)
-- 7005, "Weapon", "Miscellaneous", "INVTYPE_WEAPON", "Interface\\Icons\\INV_Weapon_ShortBlade_01", 2, 14
```

The one exception is a server-added custom item the client doesn't ship: that
returns `nil` on the first call and starts a background query, so a follow-up
after `GET_ITEM_INFO_RECEIVED` returns its data.

### `C_Item.DoesItemExist(itemLocation)` / `DoesItemExistByID(item)`

`DoesItemExist` returns `true` iff the location resolves to a
populated inventory slot on the active player, and `false` for an empty
slot. Unlike the other location calls it accepts an empty location; a
missing or malformed one still raises the usage error.

`DoesItemExistByID` returns `true` iff the item exists. Items that
ship with the client return `true` right away, with no server query.
`item` accepts any of retail's forms — item ID, item GUID string, item
link, or item name (of a cached item). For an item the server hasn't
sent yet it returns `false` and requests the item, so a follow-up call
after `GET_ITEM_INFO_RECEIVED` lands the value.

### `C_Item.GetItemQuality(itemLocation)` / `GetItemQualityByID(item)`

Returns the item quality (0 = poor / 1 = common / 2 = uncommon /
3 = rare / 4 = epic / 5 = legendary / 6 = artifact / 7 = heirloom).
The ByID form returns nothing while the item isn't cached.

### `C_Item.GetItemMaxStackSize(itemLocation)` / `GetItemMaxStackSizeByID(item)`

Returns the item's maximum stack count. The ByID form returns nothing
while the item isn't cached.

### `C_Item.GetCurrentItemLevel(itemLocation)` / `GetDetailedItemLevelInfo(item)`

`GetCurrentItemLevel` returns the item's level.
`GetDetailedItemLevelInfo` returns `actualItemLevel, previewLevel,
sparseItemLevel`: the item's level, `false`, and its level again (items don't
scale or upgrade, so the actual and base levels are always equal).

```lua
C_Item.GetDetailedItemLevelInfo(40395)  -- 226, false, 226
```

### `C_Item.GetItemInventoryType(itemLocation)` / `GetItemInventoryTypeByID(item)`

Returns the integer `INVTYPE` enum value (0 = non-equip, 1 = head,
2 = neck, …, 17 = ranged, etc.). For the string form (e.g.
`"INVTYPE_WEAPON"`), use `GetItemInfoInstant`'s 4th return.

### `C_Item.GetItemIcon(itemLocation)` / `GetItemIconByID(item)`

Returns the full icon texture path: `"Interface\Icons\<basename>"`.
The ByID form returns nothing while the item isn't cached.

```lua
C_Item.GetItemIconByID(6948)
-- "Interface\\Icons\\INV_Misc_Rune_01"
```

### `C_Item.GetItemName(itemLocation)` / `GetItemNameByID(item)`

Returns the item's name, without color codes. `GetItemName` names the
item you hold, so a random-suffix item reads `"Ironspine Belt of the Bear"`;
`GetItemNameByID` returns the base name. The ByID form returns nothing while
the item isn't cached.

### `C_Item.GetItemLink(itemLocation)`

Returns the full colored link of the item you hold
(`"|cffXXXXXX|Hitem:…|h[Name]|h|r"`), with its enchant, socketed gems and
random suffix — the same string `GetContainerItemLink` and
`GetInventoryItemLink` return for that slot.

### `C_Item.IsItemDataCached(itemLocation)` / `IsItemDataCachedByID(item)`

Returns `true` iff the item-stats cache currently has data for the
item. Does NOT trigger a network query — for that, use
`RequestLoadItemData(ByID)`.

### `C_Item.RequestLoadItemData(itemLocation)` / `RequestLoadItemDataByID(item)`

Loads the item's data if it isn't cached. `ITEM_DATA_LOAD_RESULT`
fires when the data is available — immediately if it is already
cached. Returns nothing.

### `C_Item.IsLocked(itemLocation)`

Returns `true` while the item is locked: picked up on the cursor, being
moved, or placed in a trade or mail window — the same state
`GetContainerItemInfo` reports as `locked`.

### `C_Item.GetItemSpell(item)`

Returns `spellName, spellID` for the item's first on-use spell, or
nothing for an item with no on-use spell. For an item that isn't cached
yet it returns nothing and requests the item, so a follow-up call after
`GET_ITEM_INFO_RECEIVED` returns the spell.

```lua
C_Item.GetItemSpell(6948)  -- "Hearthstone", 8690
C_Item.GetItemSpell(2589)  -- (nothing: Linen Cloth has no spell)
```

3.3.5 already has the stock `GetItemSpell(item)` global, but it
returns `(name, rank)` instead of `(name, spellID)` — the older
shape. This namespaced version returns the modern shape, leaving
the stock global untouched. Useful for spellID-based item
identification (e.g. "does this item cast the Hearthstone spell?"
— compare `select(2, C_Item.GetItemSpell(itemID))` against `8690`).

### `C_Item.IsBound(itemLocation)`

Returns `true` if the item is currently bound to the player.
Matches modern semantics: covers both soulbound items (regular
BoP after pickup, BoE after equip, quest items, etc.) **and**
account-bound heirlooms.

```lua
C_Item.IsBound({equipmentSlotIndex = 16})  -- main hand: true once equipped
C_Item.IsBound({bagID = 0, slotIndex = 1}) -- backpack slot 1
```

Heirlooms count as bound, since they can't leave the account.

### `C_Item.GetItemIDForItemInfo(item)`

Returns the itemID that `item` names. `item` is an itemID, an item link or the
name of an item in the item cache. A name the cache doesn't have returns `0`.

```lua
C_Item.GetItemIDForItemInfo("|cffffffff|Hitem:6948:0:0:0:0:0:0:0:80|h[Hearthstone]|h|r")  -- 6948
```

### `C_Item.GetItemFamily(item)`

Returns the bag families the item can go in, as bit flags (for example `32`
for a herb). `0` means the item goes only in ordinary bags. For an item that
isn't cached yet it returns `nil` and requests the item.

### Item checks

Each of these takes an `item` (itemID, link or name) and returns `true` or
`false`:

| Function | `true` when |
|---|---|
| `C_Item.IsConsumableItem(item)` | Using the item uses it up: ammo, thrown weapons, and items whose use spell has limited charges or takes reagents |
| `C_Item.IsEquippableItem(item)` | The item can be equipped |
| `C_Item.IsDressableItem(item)` | The item can be tried on in the dressing room: equippable items, and recipes that make one |
| `C_Item.IsHelpfulItem(item)` | The item's spell is cast at friendly targets |
| `C_Item.IsHarmfulItem(item)` | The item's spell is cast at hostile targets |
| `C_Item.ItemHasRange(item)` | The item's spell has a range |

An item that isn't cached yet returns `false`, and the call requests the item.
`IsEquippableItem` answers at once for every item the game client ships.

### `C_Item.GetItemUniqueness(item)` / `GetItemUniquenessByID(item)`

`GetItemUniqueness` returns `limitCategory, limitMax`:

- `-1, 1` for a unique-equipped item.
- The limit category's ID and how many items of that category you can have,
  for an item in a limit category (such as Jeweler's Gems).
- Nothing for any other item.

`GetItemUniquenessByID` returns
`isUnique, limitCategoryName, limitCategoryCount, limitCategoryID`:

- `true, nil, nil, nil` for a unique-equipped item.
- `true` and the category's name, count and ID for an item in a limit
  category.
- `false, nil, nil, nil` for any other item.

Both return nothing for an item that isn't cached yet, and request it.

### `C_Item.GetItemGem(link, index)` / `GetItemGemID(item, index)`

`GetItemGem` returns `gemName, gemLink` for the gem in socket `index` (1 to 3).
`link` is an item link, or the name of an item you carry (the first one with
that name). It returns nothing for an empty socket or a gem that isn't cached
yet.

`GetItemGemID` returns the itemID of the gem in socket `index` of an item link.
It returns nothing for an empty socket, or for an `item` that isn't a link.

### `C_Item.GetItemNumSockets(item)` / `GetItemNumAddedSockets(item)`

`GetItemNumSockets` returns how many sockets the item has: its own sockets,
plus the ones an enchant in the link adds (such as an Eternal Belt Buckle).
`GetItemNumAddedSockets` returns only the added sockets. The item's own
sockets count only once the item is cached; the call requests it.

### `C_Item.GetItemQualityColor(quality)`

Returns `r, g, b, qualityString` for an item quality from `0` to `8`.
`qualityString` is the color as `"ffRRGGBB"`, with no `"|c"` in front. Any
other `quality` raises a usage error.

```lua
C_Item.GetItemQualityColor(4)  -- 0.639, 0.208, 0.933, "ffa335ee"
```

### `C_Item.GetItemClassInfo(classID)` / `GetItemSubClassInfo(classID, subClassID)`

`GetItemClassInfo` returns the name of an item class, or `nil` for an unknown
class. `GetItemSubClassInfo` returns `subClassName, subClassUsesInvType`, or
nothing for an unknown subclass. `subClassUsesInvType` is `true` for the armor
subclasses the auction house divides by slot.

```lua
C_Item.GetItemClassInfo(2)        -- "Weapon"
C_Item.GetItemSubClassInfo(2, 7)  -- "One-Handed Swords", false
C_Item.GetItemSubClassInfo(4, 1)  -- "Cloth", true
```

### `C_Item.GetItemInventorySlotInfo(inventoryType)` / `GetItemInventorySlotKey(inventoryType)`

`GetItemInventorySlotKey` returns the global string name of an inventory type
from `0` to `34`, such as `"INVTYPE_HEAD"`. `GetItemInventorySlotInfo` returns
that string's text, such as `"Head"`, or `""` when the game has no text for
it. Any other `inventoryType` raises a usage error.

### `C_Item.GetItemSetInfo(setID)`

Returns the name of an item set, or `nil` for an unknown set.

```lua
C_Item.GetItemSetInfo(209)  -- "Battlegear of Might"
```

### `C_Item.GetItemCount(item [, includeBank, includeUses])`

Returns how many of the item you have in your bags and equipment.

- `includeBank`: also count the bank.
- `includeUses`: for an item that doesn't stack, count the uses left instead.
  An item whose charges run out counts its charges. An item whose spell takes
  reagents counts how many casts your reagents allow.

`C_Item.GetItemCount` also accepts the two flags `includeReagentBank` and
`includeAccountBank` after these. They change nothing, because the game has no
reagent bank or account bank. Each flag counts as set for any value except
`false` and `nil`.

```lua
C_Item.GetItemCount(6948)          -- 1 (Hearthstone)
C_Item.GetItemCount(2589, true)    -- Linen Cloth in bags and bank
```

### `C_Item.GetStackCount(itemLocation)`

Returns the stack size of the item at `itemLocation`. An empty or invalid
location raises a usage error.

```lua
C_Item.GetStackCount({bagID = 0, slotIndex = 1})
```

### `C_Item.IsEquippedItem(item)` / `IsEquippedItemType(type)`

`IsEquippedItem` returns `true` when you wear an item with the itemID that
`item` names.

`IsEquippedItemType` returns `true` when you wear an item of type `type`. The
type can be:

- An inventory type, by its global string name (`"INVTYPE_HEAD"`) or its text
  (`"Head"`).
- An item class or subclass name (`"Mail"`, `"Shields"`).

Case is ignored.

### `C_Item.IsUsableItem(item)`

Returns `usable, noMana`. `usable` is `true` when you carry the item and can
use it now. `noMana` is `true` when only the spell's cost is missing. An item
that has no spell is usable when you carry it. In an arena, items with limited
charges or a cooldown of more than 15 minutes are not usable.

### `C_Item.IsCurrentItem(item)`

Returns `true` while a cast you started with the item is in progress.

### `C_Item.IsItemInRange(item, unit)`

Returns `true` when `unit` is in range of the item's spell, `false` when it is
not. It returns `nil` when there is no answer: the item has no spell, `unit`
names no unit, or the spell has no range check.

```lua
C_Item.IsItemInRange(6450, "target")  -- Silk Bandage: true, false, or nil with no target
```

### `C_Item.UseItemByName(item [, target])`

Uses an item you carry, preferring one you wear. `target` is a unit token,
`"cursor"`, or nothing for your current target. A token that names no unit
uses nothing. An item that places a spell on the ground places it at the unit,
or at the cursor for `"cursor"`, with no click.

Using an item that casts a spell is protected: only secure code can do it, and
an addon that calls it is blocked.

```lua
C_Item.UseItemByName(6948)                      -- Hearthstone
C_Item.UseItemByName("Silk Bandage", "player")  -- bandage yourself
```

### `C_Item.EquipItemByName(item [, slot])`

Equips an item you carry, preferring one in your bags. With no `slot`, the item
goes to its own slot. `slot` is an equipment slot from `1` to `19`; any other
value raises an error. Nothing happens for a locked item, or one already in
that slot. Equipping is protected in combat.

```lua
C_Item.EquipItemByName(ringID)       -- to its own slot
C_Item.EquipItemByName(ringID, 12)   -- to the second ring slot
```

### `C_Item.PickupItem(item)`

Clears the cursor and puts the item on it as a link, the way you drag an item
to an action bar. The item does not need to be in your bags.

### `C_Item.DropItemOnUnit(unit)`

Drops the item on the cursor on a unit:

- On yourself, it equips the item.
- On a friendly player, it starts a trade with the item, or adds the item to
  the trade you have open with that player.
- On your pet, it feeds the item to the pet.

### `C_Item.LockItem(itemLocation)` / `UnlockItem(itemLocation)` / `LockItemByGUID(itemGUID)` / `UnlockItemByGUID(itemGUID)`

Lock or unlock an item on this client, by location or by item GUID. A locked
item shows greyed out, `C_Item.IsLocked` and `GetContainerItemInfo` report it as
locked, and `ITEM_LOCK_CHANGED` fires. The server does not know about the lock.

The game also locks an item while it moves, trades or mails it, and unlocks it
when that finishes. Both kinds of lock are the same: an unlock clears either.

An empty or invalid location raises a usage error. A GUID that names no loaded
item changes nothing.

```lua
local location = ItemLocation:CreateFromBagAndSlot(0, 1)
C_Item.LockItem(location)
C_Item.IsLocked(location)   -- true
C_Item.UnlockItem(location)
```

### Item confirmations

These answer the dialogs the game opens before it does something to an item
that you might not want: bind it, replace its enchant, or end its refund or
trade window. Each takes effect on the item the dialog is about. They are the
calls the standard dialogs make when you click Accept.

| Function | Dialog it answers |
|---|---|
| `C_Item.ConfirmBindOnUse()`, `C_Item.ConfirmOnUse()`, `C_Item.ConfirmNoRefundOnUse()` | Using the item binds it to you (`USE_BIND_CONFIRM`). Uses the item. |
| `C_Item.BindEnchant()`, `C_Item.ActionBindsItem()` | The enchant binds the item to you (`BIND_ENCHANT`). Applies the enchant. |
| `C_Item.ReplaceEnchant()` | The enchant replaces the item's enchant (`REPLACE_ENCHANT`). |
| `C_Item.ReplaceTradeEnchant()` | The same, on the item in the trade window (`TRADE_REPLACE_ENCHANT`). |
| `C_Item.EndRefund(type)` | The change ends the item's refund window (`END_REFUND`). `type` is the event's argument: `1` for an enchant, `2` for gems. |
| `C_Item.EndBoundTradeable(type)` | The change ends the item's trade window (`END_BOUND_TRADEABLE`). `type` is the event's argument: `"itemenchant"`, `"gem"` or `"spellenchant"`. |

Applying an enchant casts a spell, so these are protected like
`C_Item.UseItemByName`.

### `C_Item.CanBeRefunded(itemLocation)`

Returns `true` while you can still sell the item back to a vendor for a full
refund: you bought it with a refund, it has no enchant, and less than two hours
of play time have passed since you bought it. An empty or invalid location
raises a usage error.

### Item globals

`GetItemInfoInstant`, `GetDetailedItemLevelInfo`, `GetItemClassInfo`,
`GetItemSubClassInfo`, `GetItemInventorySlotInfo`, `GetItemSetInfo`,
`ActionBindsItem`, `ConfirmOnUse` and `ConfirmNoRefundOnUse` are the same
functions as their `C_Item` versions.

### `GetInventoryItemRepairCost(invSlot)`

Returns the copper it costs to repair the item you have equipped in
`invSlot`. It's the same value `GameTooltip:SetInventoryItem` returns
third.

```lua
local cost = GetInventoryItemRepairCost(INVSLOT_CHEST)
if cost > 0 then
    print(GetCoinTextureString(cost))
end
```

Returns `0` for an empty slot and for an item that doesn't need or
can't take repair. While a merchant window is open, the cost includes
that merchant's reputation discount; otherwise it's the full price.

### `ContinuableContainer`

Waits for the data of several items to load, then runs one callback.
Add `Item` objects (from `Item:CreateFromItemID`, `Item:CreateFromItemLink`,
`Item:CreateFromBagAndSlot` and so on), then call `:ContinueOnLoad`. If
all the data is already cached, the callback runs before `ContinueOnLoad`
returns.

```lua
local container = ContinuableContainer:Create()
for _, itemID in ipairs({ 6948, 2589, 33312 }) do
    container:AddContinuable(Item:CreateFromItemID(itemID))
end
container:ContinueOnLoad(function()
    for _, itemID in ipairs({ 6948, 2589, 33312 }) do
        print(C_Item.GetItemNameByID(itemID))
    end
end)
```

| Method | Does |
|---|---|
| `ContinuableContainer:Create()` | Returns a new, empty container |
| `container:AddContinuable(item)` | Adds an `Item` and requests its data |
| `container:ContinueOnLoad(callback)` | Runs `callback` once every added item has loaded |
| `container:Cancel()` | Drops the pending callback; it never runs |
| `container:AreAnyLoadsOutstanding()` | `true` while any added item has not loaded yet |
| `container:GetNumOutstandingLoads()` | The number of added items that have not loaded yet |

If the server has no such item for one of the added items, the callback
never runs.

---

## Login

These functions log in from the login screen and keep cached credentials, so
that a player can log in again without the password. They are available only
on the login screen. In the world, `C_Login` does not exist.

### Cached credentials

Cached credentials are not the password. They are a hash that the game makes
from the account name and the password, and the login server accepts it in
place of the password. The hash cannot log in to a different server, and it
does not show the password. Anyone who reads the hash can still log in to
this server with it.

The game caches the credentials of an account only after a login with a typed
password succeeds. The login must also remember the account name: after the
login call, `GetSavedAccountName()` must return that account. The "Remember
account name" check box on the login screen sets this name. If the login
fails, the game caches nothing. If the cached credentials are already
correct, the game does not write them again.

Each realmlist has its own cached credentials. The realmlist is the address
in `realmlist.wtf`, not the realm name. An account that has cached
credentials on one realmlist does not show on a different realmlist.

Cached credentials are kept in the Windows Credential Manager, under
"Generic Credentials", with names that start with `WrathClassicAPI/SRP6/`.
Windows encrypts them for your Windows user. Other Windows users cannot read
them. Programs that run as your Windows user can read them. You can remove
them there, or with `C_Login.DeleteCachedCredentials`.

Accounts that log in with an email address (`name@example.com`) are not
cached.

### `C_Login.Login(accountName, passwordEditBox)`

Logs in with `accountName` and the text of the edit box `passwordEditBox`.
The function reads the password from the edit box and then empties the edit
box. The password does not go through Lua as a string.

If the account name or the password is empty, the login screen shows the
usual error. If `accountName` is not a string or `passwordEditBox` is not an
edit box, the call is an error.

```lua
function AccountLogin_Login()
    C_Login.Login(AccountLoginAccountEdit:GetText(), AccountLoginPasswordEdit)
    if AccountLoginSaveAccountName:GetChecked() then
        SetSavedAccountName(AccountLoginAccountEdit:GetText())
    else
        SetSavedAccountName("")
    end
end
```

### `C_Login.CachedLogin(accountName)`

Logs in with the cached credentials of `accountName` on the current
realmlist. The login screen shows the same dialogs as for a typed login. If
the account has no cached credentials, nothing occurs.

```lua
C_Login.CachedLogin(self.account)
```

### `C_Login.GetCachedCredentials()`

Returns a table with the names of the accounts that have cached credentials
on the current realmlist. The names are in upper case and in alphabetical
order. If there are none, the table is empty.

```lua
for _, account in ipairs(C_Login.GetCachedCredentials()) do
    print(account)
end
```

### `C_Login.GetLastLoginTime(accountName)`

Returns the time of the last login of `accountName` on the current
realmlist, in seconds since 1970-01-01 UTC. The game records this time for
each login that succeeds with an account that has cached credentials. The
time comes from the clock of your computer. If no time is recorded, the
function returns `nil`.

The time is kept in the Windows registry of your Windows user, under
`HKEY_CURRENT_USER\Software\WrathClassicAPI\CachedLogins`.
`C_Login.DeleteCachedCredentials` also removes the time.

### `C_Login.DeleteCachedCredentials(accountName)`

Removes the cached credentials of `accountName` on the current realmlist.
The case of `accountName` is not important. If the account has no cached
credentials, nothing occurs.

```lua
C_Login.DeleteCachedCredentials("OLDACCOUNT")
```

---

## Loot History

The history of group-loot rolls while you are in a party or raid. Each
item that a roll starts on is added at index `1`, so the indexes of the
older items move up by one. Each item has a list of the players in your
group when the roll started.

The history keeps at least `numItemsToSave` items. An item past that
number is removed when it is older than `secondsToSave` (see
[`SetExpiration`](#c_loothistorysetexpirationnumitemstosave-secondstosave--getexpiration)).
The history is cleared when you log out.

The `LOOT_ROLL_TYPE_PASS` (`0`), `LOOT_ROLL_TYPE_NEED` (`1`),
`LOOT_ROLL_TYPE_GREED` (`2`) and `LOOT_ROLL_TYPE_DISENCHANT` (`3`)
globals name the roll types.

### `C_LootHistory.GetNumItems()`

Returns the number of items in the history.

### `C_LootHistory.GetItem(itemIdx)`

Returns `rollID, itemLink, numPlayers, isDone, winnerIdx, isMasterLoot,
isCurrency` for the item at `itemIdx`, or nothing when there is no item at
that index.

| Value | Meaning |
|---|---|
| `rollID` | the roll's ID, the same ID that `START_LOOT_ROLL` gives. Unlike `itemIdx`, it does not change |
| `itemLink` | the item's link |
| `numPlayers` | the number of players in the item's list |
| `isDone` | `true` when the item has a winner, or when all players passed |
| `winnerIdx` | the winner's index in the player list; `nil` while the roll is open and when all players passed |
| `isMasterLoot` | always `false` |
| `isCurrency` | always `false` |

### `C_LootHistory.GetPlayerInfo(itemIdx, playerIdx)`

Returns `name, class, rollType, roll, isWinner, isMe` for a player in the
item's list, or nothing when either index is out of range.

| Value | Meaning |
|---|---|
| `name` | the player's name, as `Name-Realm` for a player from a different realm. `nil` when the client does not know the player yet |
| `class` | the class token, for example `"PRIEST"`; `nil` when `name` is `nil` |
| `rollType` | a `LOOT_ROLL_TYPE_*` value. `nil` while the roll is open and the player has not selected; `LOOT_ROLL_TYPE_PASS` for that player after the roll ends |
| `roll` | the dice result, from `1` to `100`; `nil` while the roll is open and for a player with no dice result |
| `isWinner` | `true` for the winner |
| `isMe` | `true` for you |

When the roll ends, the list is sorted: the winner first, then need,
greed, then pass and disenchant, then the higher dice result.

### `C_LootHistory.SetExpiration(numItemsToSave, secondsToSave)` / `GetExpiration()`

`SetExpiration` sets how many items the history keeps, and for how long it
keeps the items past that number. It removes the items that are now too
old. `GetExpiration` returns the two values. The defaults are `10` items
and `600` seconds.

### `C_LootHistory.CanMasterLoot(itemIdx, playerIdx)` / `GiveMasterLoot(itemIdx, playerIdx)`

No item in the history is master loot, so `CanMasterLoot` returns nothing
and `GiveMasterLoot` does nothing.

### `LOOT_HISTORY_*` events

| Event | Payload | When |
|---|---|---|
| `LOOT_HISTORY_FULL_UPDATE` | *(none)* | An item was added to the history, or old items were removed. Every index can be different: read the full history again |
| `LOOT_HISTORY_ROLL_CHANGED` | `historyIndex, playerIndex` | A player selected need, greed, disenchant or pass, or rolled the dice |
| `LOOT_HISTORY_ROLL_COMPLETE` | *(none)* | An item has a winner, or all players passed. The item's player list is now sorted |
| `LOOT_HISTORY_AUTO_SHOW` | `rollID, isMasterLoot` | A roll started on an item that binds when picked up. `isMasterLoot` is always `false` |

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("LOOT_HISTORY_ROLL_COMPLETE")
f:SetScript("OnEvent", function()
    for i = 1, C_LootHistory.GetNumItems() do
        local _, itemLink, _, isDone, winnerIdx = C_LootHistory.GetItem(i)
        if isDone and winnerIdx then
            print(itemLink, "->", (C_LootHistory.GetPlayerInfo(i, winnerIdx)))
        end
    end
end)
```

---

## Loss of Control

The effects that take control away from the player: stuns, fears,
silences, roots, disarms, school lockouts after an interrupt, and the
like. Only the player has a list; for any other unit the list is empty.

### `C_LossOfControl.GetActiveLossOfControlDataCount()` / `GetActiveLossOfControlDataCountByUnit(unitToken)`

Returns the number of effects on the player. The `ByUnit` form returns `0`
for a unit that is not the player.

### `C_LossOfControl.GetActiveLossOfControlData(index)` / `GetActiveLossOfControlDataByUnit(unitToken, index)`

Returns a `LossOfControlData` table for the effect at `index`, or `nil`
when there is no effect at that index. Index `1`
(`Constants.LossOfControlConsts.LOSS_OF_CONTROL_ACTIVE_INDEX`) is the
effect to show first.

| Field | Value |
|---|---|
| `locType` | `"POSSESS"`, `"CONFUSE"`, `"CHARM"`, `"FEAR"`, `"STUN"`, `"PACIFY"`, `"ROOT"`, `"SILENCE"`, `"PACIFYSILENCE"`, `"DISARM"` or `"SCHOOL_INTERRUPT"` |
| `spellID` | the spell of the effect; `0` for a school lockout |
| `displayText` | the text to show, for example `"Stunned"` or `"Polymorphed"` |
| `iconTexture` | the spell's icon path; `""` for a school lockout |
| `startTime`, `duration`, `timeRemaining` | in seconds, on the `GetTime()` clock; `nil` for an effect with no timer. `timeRemaining` is `0` when the timer has ended but the effect has not |
| `lockoutSchool` | the locked spell schools of a school lockout, as a school mask; `0` for other effects |
| `priority` | `5` for the effects that take full control, then `4` (`PACIFYSILENCE`), `3` (`PACIFY`, `SILENCE`, `DISARM`), `2` (`SCHOOL_INTERRUPT`) and `1` (`ROOT`) |
| `displayType` | `2` to show on the full screen (`POSSESS`, `CONFUSE`, `CHARM`, `FEAR`, `STUN`), `1` to show as an alert, `0` not to show (`ROOT`) |
| `auraInstanceID` | the aura of the effect; `nil` for a school lockout |

The list order: an effect with display type `2` goes before every effect
with a lower priority, every effect that does not take full control, and
every effect of the same priority that ends sooner. Other effects go at the
end.

A school lockout is known when the server locks more than one spell of the
school.

### `C_LossOfControl.GetActiveLossOfControlDuration(unitToken, index)`

Returns a duration object for the timer of the effect at `index`, or `nil`
when there is no effect at that index.

### `LOSS_OF_CONTROL_ADDED` / `LOSS_OF_CONTROL_UPDATE`

`LOSS_OF_CONTROL_ADDED(unitTarget, effectIndex)` fires when an effect
starts, and when an effect's timer is extended. `effectIndex` is the
effect's index for `GetActiveLossOfControlData`.

`LOSS_OF_CONTROL_UPDATE(unitTarget)` fires once in each frame in which an
effect started, changed or ended.

`unitTarget` is `"player"`. Both events fire to `RegisterUnitEvent` too.

```lua
local frame = CreateFrame("Frame")
frame:RegisterEvent("LOSS_OF_CONTROL_ADDED")
frame:SetScript("OnEvent", function(_, _, unit, index)
    local data = C_LossOfControl.GetActiveLossOfControlData(index)
    print(data.displayText, data.duration)
end)
```

### Loss of control on a spell or action

These functions give the effect that stops the player from casting a
spell, in the shape of a cooldown. An action button can show it as a
cooldown swipe.

| Function | Returns |
|---|---|
| `C_Spell.GetSpellLossOfControlCooldownInfo(spellIdentifier)` | a `SpellLossOfControlInfo` table; `nil` for a spell that does not exist |
| `C_Spell.GetSpellLossOfControlCooldownDuration(spellIdentifier)` | a duration object; a zero duration when no effect with a timer stops the spell; nothing for a spell that does not exist |
| `C_ActionBar.GetActionLossOfControlCooldownInfo(actionID)` | the `SpellLossOfControlInfo` of the spell the action casts; nothing for an action slot outside `1` to `144` |
| `C_ActionBar.GetActionLossOfControlCooldownDuration(actionID)` | the duration object of the spell the action casts |
| `GetSpellLossOfControlCooldown(spell)` | `startTime, duration`; `spell` is a spell ID, a spellbook slot and its book type, or a spell name; nothing when it names no spell |
| `C_Spell.GetSpellLossOfControlCooldown(spellIdentifier)`, `C_ActionBar.GetActionLossOfControlCooldown(actionID)`, `GetActionLossOfControlCooldown(actionID)` | `startTime, duration` of the info |

`SpellLossOfControlInfo`:

| Field | Value |
|---|---|
| `startTime` | when the effect started, in `GetTime()` seconds; `0` when no effect stops the spell |
| `duration` | the effect's duration in seconds; `0` when no effect stops the spell |
| `modRate` | always `1` |
| `isActive` | `true` when an effect with a timer stops the spell |
| `shouldReplaceNormalCooldown` | `true` when the effect ends after the spell's own cooldown, or the spell has no cooldown. Then show the loss-of-control cooldown in place of the normal one |

When more than one effect stops the spell, the one that ends last counts.
An effect with no timer gives a start of now and a duration of `0`.

Which effects stop which spells:

| Effect | Stops |
|---|---|
| `STUN`, `FEAR`, `CONFUSE` | every spell, except spells that can be cast in that state |
| `CHARM`, `POSSESS` | every spell |
| `SILENCE` | spells that a silence stops |
| `PACIFY` | spells that a pacify stops |
| `PACIFYSILENCE` | spells that a silence or a pacify stops |
| `SCHOOL_INTERRUPT` | spells of a locked school |
| `ROOT`, `DISARM` | no spell |

An effect does not stop a spell that removes the effect, for example a
shapeshift that removes a polymorph.

A pet spell on an action button never shows an effect.

```lua
local info = C_ActionBar.GetActionLossOfControlCooldownInfo(1)
if info.isActive then
    button.lossOfControlCooldown:SetCooldown(info.startTime, info.duration)
end
```

---

## Lua

Additions to the Lua language and its libraries. They are available in
the glue screens too.

### `xpcall(f, msgh, ...)`

Calls `f(...)` in protected mode, with `msgh` as the message handler.
Returns `true` and the results of `f`, or `false` and the return of `msgh`
after an error.

- The values after `msgh` go to `f` as its arguments.
- `msgh` must be given (`nil` is accepted). Without it, the error is
  `bad argument #2 to 'xpcall' (value expected)`.

```lua
local ok, settings = xpcall(LoadProfile, CallErrorHandler, profileName)
```

### `mapvalues(func, ...)`

Calls `func` with each value and returns the results, in the order of the
values.

- Each value gives exactly one result: the first value that `func`
  returns, or `nil` when it returns nothing.
- `func` must be a function. An error in `func` stops `mapvalues`, and the
  error goes to the caller.

```lua
local a, b, c = mapvalues(tostring, 1, nil, true) -- "1", "nil", "true"
```

### `strsplittable(separators, str [, pieces])`

Splits `str` as `strsplit` does, and returns the pieces in a new table,
from index 1.

- Each character of `str` that is one of the characters of `separators`
  ends a piece.
- `pieces` limits the number of pieces. The last piece holds the rest of
  `str`, with its separators. `0` or no value means no limit. `1` or a
  negative number gives all of `str` as one piece.
- A table has no limit on the number of pieces. Use this function for text
  that has too many pieces for `strsplit` to return.

```lua
local fields = strsplittable(",", "a,b,,c") -- { "a", "b", "", "c" }
```

### `strcmputf8i(string1, string2)`

Compares two UTF-8 strings and ignores case. Returns a number: negative
when `string1` sorts first, `0` when the strings are equal, and positive
when `string2` sorts first.

- Case is ignored for the Latin letters, the Latin-1 letters, `œ` and the
  Cyrillic alphabet. Other characters compare by their code points.
- Both values must be strings or numbers. Another value causes the error
  `Usage: strcmputf8i(string1, string2)`.

```lua
table.sort(names, function(a, b) return strcmputf8i(a, b) < 0 end)
```

### `table.count(tbl)`

Returns `numTableNodes, numArrayNodes, maxArrayIndex`, which count the
entries of `tbl`:

| Value | Meaning |
|---|---|
| `numTableNodes` | The number of entries. |
| `numArrayNodes` | The number of entries whose key is a whole number from 1 to 2147483647. |
| `maxArrayIndex` | The largest of those keys, or `0` when there is none. |

- Only the entries of `tbl` count, not the values that its metatable
  supplies.
- A value that is not a table returns nothing. `nil` or no value causes a
  usage error.

```lua
table.count({ 1, 2, 3, x = true, [10] = 5 }) -- 5, 4, 10
```

### `table.create(arraySizeHint [, nodeSizeHint])`

Returns a new empty table with space for `arraySizeHint` entries at the
indexes 1, 2, 3 and so on, and for `nodeSizeHint` other entries. To fill
the table up to those sizes, Lua does not have to make it larger.

- Each hint is a whole number. A negative hint is `0`. An
  `arraySizeHint` larger than `1048575` is `1048575`, and a
  `nodeSizeHint` larger than `262144` is `262144`.
- `nodeSizeHint` is `0` when it is not given.

```lua
local list = table.create(#items)
```

### `C_TableUtil.FindIndexedMismatch(t1, t2)`

Returns the first index from 1 where `t1` and `t2` hold values that are
not equal, or `nil` when all the values are equal.

- The comparison is `==`, so `__eq` metamethods apply. Keys that are not
  indexes are not compared.
- The comparison continues up to the larger length (`#`). An index past
  the end of the shorter table compares against `nil`.

```lua
if C_TableUtil.FindIndexedMismatch(oldOrder, newOrder) then
    -- the order changed
end
```

### Error call stack heights

`GetCallstackHeight()`, `GetErrorCallstackHeight()` and
`SetErrorCallstackHeight([height])` let an error handler find the code
that caused the error.

- `GetCallstackHeight()` returns the height of the function that calls
  it: the number of call levels from the bottom of the stack up to that
  function. A function that it calls has a height 1 larger.
- `GetErrorCallstackHeight()` returns the height of the function that
  caused the error that is being handled: the Lua function nearest to the
  error, so `error` and `assert` do not count. It returns `nil` when no
  error is being handled.
- `SetErrorCallstackHeight(height)` sets the height that
  `GetErrorCallstackHeight()` returns. The set height also applies during
  an error, until `SetErrorCallstackHeight(nil)` clears it.

In an error handler, this `debugstack` starts at the function that caused
the error:

```lua
seterrorhandler(function(message)
    local errorHeight = GetErrorCallstackHeight()
    if errorHeight then
        print(message, debugstack(GetCallstackHeight() - (errorHeight - 1)))
    end
end)
```

`CallErrorHandler(...)` sets the height to its caller before it calls the
error handler, and clears it after. Use it as the `msgh` of `xpcall`.

### `StringToBoolean(text [, default])` / `ValueToBoolean(value [, unused, default])`

`StringToBoolean` reads a slash command argument as a boolean. Case is
ignored.

- `false`: text that starts with `0`, `n` or `f`, and `off` and `disabled`.
- `true`: text that starts with a digit from `1` to `9`, `y` or `t`, and `on`
  and `enabled`.
- Any other text returns `default`.

`ValueToBoolean` returns `false` for `nil`, a boolean as it is, `true` for a
number that is not 0, `StringToBoolean(value, default)` for a string, and
`default` for any other type. Its second argument is not used.

```lua
StringToBoolean("yes")        -- true
StringToBoolean("Off")        -- false
StringToBoolean("maybe", 1)   -- 1
```

### `KeyCommand`

Runs a function when a key, or a combination of keys, goes down or comes up.
A key command reads the keys only when `KeyCommand_Update` runs, so call that
from an `OnUpdate` script.

- `KeyCommand_Create(command, runOnUp, key)` returns a key command.
  `command` is the function. `runOnUp` is `KeyCommand.RUN_ON_DOWN` (run when
  the whole combination is down) or `KeyCommand.RUN_ON_UP` (run when it is
  released). `key` is `KeyCommand_CreateKey(...)`, a list of key names: each
  one is `SHIFT`, `CTRL`, `ALT` or a name that
  [`IsKeyDown`](#iskeydownkeyormousename--excludecurrentbindingstate) knows.
- `KeyCommand_Update(commands)` checks each key command in the table.

A command that runs on down marks its keys as used. A command that runs on up
does not run while one of its keys is marked, so releasing Ctrl after Ctrl-C
does not also run a command on Ctrl.

```lua
local commands = {
    KeyCommand_Create(function() print("Alt") end, KeyCommand.RUN_ON_DOWN, KeyCommand_CreateKey("LALT")),
    KeyCommand_Create(function() print("Ctrl-C") end, KeyCommand.RUN_ON_DOWN, KeyCommand_CreateKey("CTRL", "C")),
}
frame:SetScript("OnUpdate", function() KeyCommand_Update(commands) end)
```

---

## Macro

### `GetMacroIcons` / `GetMacroItemIcons` / `GetLooseMacroIcons` / `GetLooseMacroItemIcons`

The macro icon–picker enumeration surface. Each fills its table argument (or a
fresh table when the arg is omitted or `nil`) with icon texture paths and
returns it, so you can accumulate multiple calls into one table. Any other
argument raises the usage error (`Usage: GetMacroIcons([table])`).


```lua
local icons = {}
GetMacroIcons(icons)      -- spell / ability icons
GetMacroItemIcons(icons)  -- item icons appended after them
-- icons[1] = "Interface\\Icons\\INV_Misc_QuestionMark"
-- ...      = "Interface\\Icons\\Ability_...", "Interface\\Icons\\Spell_...", "Interface\\Icons\\INV_..."
```

- `GetMacroIcons` returns the spell/ability icons (~1100).
- `GetMacroItemIcons` returns the item icons (`INV_*`, several thousand).
- `GetLooseMacroIcons` / `GetLooseMacroItemIcons` return the table unchanged.
  Icons from loose files on disk are already in the two lists above, so a
  combined list stays duplicate-free.

Entries are full `Interface\Icons\<Name>` **path strings**, usable directly
with `texture:SetTexture`. The `INV_Misc_QuestionMark`
placeholder that the engine seeds each list with is filtered out, so an icon
picker can supply its own leading "?" without it appearing twice.

### Macro conditionals

Macros, `SecureCmdOptionParse` and secure state drivers accept these
conditionals as well. Each takes the `no` prefix, like the others.

| Conditional | True when |
|---|---|
| `[known:spell]` | You know the spell. Give a spell ID or a spell name. Separate alternatives with `/`: the conditional is true when you know any of them. A name can end in `(Rank N)`. With no spell given, it is false. |
| `[resting]` | You are resting (in an inn or a city). |
| `[canexitvehicle]` | You can leave the vehicle seat you are in. |
| `[petbattle]` | You are in a pet battle. This is never true. |
| `[possessbar]` | The action bar shows the abilities of a unit you control: a possessed unit, or a vehicle seat that shows its abilities. |
| `[shapeshift]` | The action bar shows the spells of your form (a form that brings its own spells). |
| `[overridebar]` | The action bar shows a set of spells that replaces yours for an encounter or a quest. |
| `[extrabar]` | An extra action button is shown. This is never true. |

```lua
/cast [known:Frostfire Bolt] Frostfire Bolt; Frostbolt
/cast [known:48785/48784] Flash of Light
/use [resting] Hearthstone
/click [canexitvehicle] VehicleMenuBarLeaveButton
/run RegisterStateDriver(MyBar, "visibility", "[overridebar][possessbar] hide; show")
```

### Slash commands

| Command | What it does |
|---|---|
| `/stopspelltarget [conditions]` | Cancels the spell that waits for you to pick a target or a place. |
| `/petdismiss` | Dismisses your pet. A hunter's pet is dismissed with the Dismiss Pet spell. |
| `/tm [conditions] marker` or `/targetmarker` | Sets raid target marker `marker` (1 to 8) on your target, or on the unit that `[@unit]` names, as `SetRaidTarget` does. `/tm 0` clears the unit's marker. `/tm !N` does nothing when the unit already has marker N. `/tm ~N` does nothing when the unit has any marker. |
| `/randompet [conditions]` | Summons one of your companions at random. |

`/stopspelltarget` and `/petdismiss` work in macros during combat, as `/cast`
does. `Constants.SpellBookSpellIDs.SPELL_ID_DISMISS_PET` is the spell ID of
Dismiss Pet (2641).

```lua
/stopspelltarget
/tm [@mouseover] 8
/tm ~1
```

---

## Mixins

The table-mixin primitives — global functions for composing a table from
reusable sets of methods and fields.

### `Mixin(object, ...)` / `CreateFromMixins(...)`

`Mixin(object, ...)` shallow-copies every key/value from each following table
argument onto `object` and returns `object`. `CreateFromMixins(...)` is
`Mixin({}, ...)` — it returns a fresh table with the mixins applied. Every
argument must be a table: a `nil` or other non-table argument (usually a
misspelt or not-yet-loaded mixin) raises a usage error.

```lua
local o = Mixin({ x = 1 }, { y = 2 }, { z = 3 })
-- o = { x = 1, y = 2, z = 3 }

local color = CreateFromMixins(ColorMixin)  -- fresh object carrying the mixin's methods
```

### `CreateAndInitFromMixin(mixin, ...)`

Creates an object from a single `mixin` (via `CreateFromMixins`), calls its
`:Init(...)` method with the trailing arguments, and returns the object.

```lua
local obj = CreateAndInitFromMixin(SomeMixin, arg1, arg2)
-- local o = CreateFromMixins(SomeMixin); o:Init(arg1, arg2); return o
```

### `CreateSecureMixinCopy(mixin)`

Returns a shallow copy of `mixin` whose metatable is locked:
`getmetatable(copy)` returns `false`, and `setmetatable(copy, ...)` raises an
error. Code that keeps a private copy of a mixin at load uses it, so that
later changes to the shared mixin don't reach the copy.

```lua
local PrivateMixin = CreateSecureMixinCopy(SomeMixin)
```

---

## Model Scene

A `ModelScene` is a frame that shows any number of 3D models, called
actors, through a camera you place yourself. It has its own light and
fog. Create one with `CreateFrame("ModelScene")` or a `<ModelScene>`
XML element.

```lua
local scene = CreateFrame("ModelScene", nil, UIParent)
scene:SetSize(400, 300)
scene:SetPoint("CENTER")

-- A camera 14 yards back and 2 yards up, looking at the origin.
scene:SetCameraPosition(-14, 0, 2)
scene:SetCameraOrientationByYawPitchRoll(0, 0.1, 0)

local horse = scene:CreateActor()
horse:SetModelByCreatureDisplayID(2404)  -- Brown Horse
horse:SetYaw(math.pi / 4)
```

Coordinates are yards, with +Z up. The camera starts at the origin and
looks along +X.

### `ModelScene` frame methods

A `ModelScene` has every `Frame` method. `IsObjectType("Model")` is
false: it has none of the `Model` methods.

A missing or wrong argument raises the method's usage error, such as
`Usage: self:SetCameraPosition(position)`. A number argument must be
finite.

| Method | Description |
|---|---|
| `CreateActor([name [, template]])` | Adds an actor and returns it. `name` makes a global; `"$parent"` in it stands for the scene's name. `template` names an `<Actor virtual="true">` template. |
| `GetNumActors()` | Returns how many actors the scene has. |
| `GetActorAtIndex(index)` | Returns an actor, in creation order, or nothing for an index out of range. A non-number `index` raises `<name>:GetActorAtIndex(): Invalid index passed`. |
| `SetCameraPosition(x, y, z)` / `GetCameraPosition()` | Moves the camera. |
| `SetCameraOrientationByYawPitchRoll(yaw, pitch, roll)` | Points the camera. Yaw turns about +Z; a positive pitch looks down. |
| `SetCameraOrientationByAxisVectors(fx, fy, fz, rx, ry, rz, ux, uy, uz)` | Points the camera by its forward, right and up axes. The axes must be orthonormal: otherwise the camera does not change, and the call raises `<name>:SetCameraOrientationByAxisVectors(): Each vector must be orthonormal`. |
| `GetCameraForward()` / `GetCameraRight()` / `GetCameraUp()` | Return the camera's axes. |
| `SetCameraFieldOfView(fov)` / `GetCameraFieldOfView()` | Field of view in radians, from `0` to `2π`. Default `0.9424778`. |
| `SetCameraNearClip(near)` / `GetCameraNearClip()` | Default `0.2`. A value below `0` is `0`. |
| `SetCameraFarClip(far)` / `GetCameraFarClip()` | Default `100`. A value below `0` is `0`. |
| `Project3DPointTo2D(x, y, z)` | Returns `x, y, depth`: where a scene point appears, from the frame's bottom-left, in the frame's units times its effective scale. Returns nothing for a point at the camera. |
| `SetDrawLayer(layer)` / `GetDrawLayer()` | The layer the models draw on. Default `"ARTWORK"`. `GetDrawLayer` returns the layer and `0` (the sublevel). |
| `SetPaused(paused [, affectsGlobalPause])` | Pauses or resumes each actor that has a model now, as the actor's own `SetPaused` does. `affectsGlobalPause` (default `true`) also sets each actor's global pause. Actors created later are not paused. |
| `SetViewInsets(left, right, top, bottom)` / `GetViewInsets()` | Fits the camera's picture into the frame less these insets. Models still draw to the frame's edges. |
| `SetViewTranslation(x, y)` / `GetViewTranslation()` | Moves the camera's picture in the frame. |
| `SetAllowOverlappedModels(allow)` / `GetAllowOverlappedModels()` | Stored for compatibility. Default `false`. `allow` is required. |
| `SetLightType(type)` / `GetLightType()` | `Enum.ModelLightType`: `Directional` (0, default) or `Point` (1). |
| `SetLightVisible(visible)` / `IsLightVisible()` | Default `true`. |
| `SetLightDirection(x, y, z)` / `GetLightDirection()` | Default `(0, 1, 0)`. The direction is normalized. |
| `SetLightPosition(x, y, z)` / `GetLightPosition()` | Used by a point light. |
| `SetLightAmbientColor(r, g, b)` / `GetLightAmbientColor()` | Default `0.698` for each channel. |
| `SetLightDiffuseColor(r, g, b)` / `GetLightDiffuseColor()` | Default `(0.8, 0.8, 0.639)`. Both light colours are clamped to `0`-`1` and kept in steps of `1/255`. |
| `SetFogColor(r, g, b)` / `GetFogColor()` | Sets the fog colour and turns the fog on. |
| `SetFogNear(near)` / `GetFogNear()` / `SetFogFar(far)` / `GetFogFar()` | Fog distances. The defaults are too far away to fog anything. |
| `ClearFog()` | Turns the fog off. |

XML attributes: `drawLayer`, `fogNear`, `fogFar`. Child elements:
`<FogColor r="" g="" b=""/>` and `<ViewInsets left="" right="" top="" bottom=""/>`.

### `ModelSceneActor` methods

`GetObjectType()` returns `"ModelSceneActor"`. `GetParent()` returns the
scene. An actor is not a `Frame` or a `Region`.

| Method | Description |
|---|---|
| `SetModelByCreatureDisplayID(displayID)` | Shows a creature display, dressed as the world dresses it. Returns `true` on success. |
| `SetModelByPath(path)` | Shows a model file, such as `"Creature\\Murloc\\Murloc.m2"`. Returns `true` on success. A path that gives no model returns `false` and keeps the old model. |
| `SetModelByUnit(unit [, sheatheWeapons [, autoDress [, hideWeapons [, usePlayerNativeForm]]]])` | Shows a unit, such as `"player"` or `"target"`. Returns `true` on success, `false` when the unit does not exist or its model is not ready yet; try again on `UNIT_MODEL_CHANGED`. A player in its native form is shown dressed in what it wears (`autoDress`, default `true`), with weapons sheathed (`sheatheWeapons`, default `false`) or left off (`hideWeapons`, default `false`). With `usePlayerNativeForm` `false` (default `true`), a player in another form, such as cat form, is shown in that form. Any other unit is shown as it looks in the world. |
| `GetModelUnitGUID()` | The GUID of the unit shown, or `nil`. |
| `IsGeoReady()` | `true` once the model and its clothing are ready to show. |
| `TryOn(item [, handSlotName [, spellEnchantmentID]])` | Puts an item on a player shown by `SetModelByUnit`. `item` is an item ID, an item link, an `item:` string, a profession `enchant:` link (the item its recipe makes) or the name of an item. `handSlotName` is `"MAINHANDSLOT"` or `"SECONDARYHANDSLOT"`; without it a one-hander alternates between the hands. `spellEnchantmentID` sets a weapon's glow; the default is the link's enchant. Returns an `Enum.ItemTryOnReason`: `Success` (0), `NotEquippable` (2), or `DataPending` (3) while the item's data loads, after which the item goes on by itself. |
| `Undress([includeWeapons])` | Takes everything off, the weapons too unless `includeWeapons` is `false`. |
| `UndressSlot(inventorySlot)` | Takes off one slot, by inventory slot number (1 head ... 16 main hand, 17 off hand, 19 tabard). |
| `DressPlayerSlot(inventorySlot)` | Puts the unit's own item back in one slot. |
| `Dress()` | Shows the unit again, dressed in what it wears. |
| `SetSheathed(sheathed [, hidden])` / `GetSheathed()` | Weapons at the sheath points or in the hands; `hidden` takes them off until the next call. |
| `SetAutoDress(autoDress)` / `GetAutoDress()` | Whether a unit is shown dressed. `SetModelByUnit` sets it from its argument. |
| `AttachToMount(rider, animation [, spellKitVisualID])` | Seats `rider`, another actor of the same scene, on this actor's saddle, playing `animation` (`0` plays `91`, mounted). `spellKitVisualID` shows a spell visual kit on the rider; without it, the rider's kit is removed. The rider then moves with the mount, and its position, rotation and scale are relative to the saddle. Returns `false` when either actor has no model or the mount has no saddle. A new model on either actor takes the rider off. |
| `DetachFromMount(rider)` | Takes the rider off this actor. The rider keeps its animation. Returns `false` when the rider is not on this actor. |
| `CalculateMountScale(rider)` | The size of this mount, the scale of its creature display (`1` for a model not set by `SetModelByCreatureDisplayID`). The rider fits the mount at `1 / scale`. |
| `ClearModel()` | Removes the model. |
| `IsLoaded()` | `true` once the model is ready to show. |
| `GetModelPath()` | The model's file, or `""`. |
| `SetPosition(x, y, z)` / `GetPosition()` | Where the actor stands. |
| `SetYaw(yaw)` / `SetPitch(pitch)` / `SetRoll(roll)` and their getters | Radians. Yaw turns about +Z. |
| `SetScale(scale)` / `GetScale()` | Default `1`. A scale below `0.01` is `0.01`. |
| `SetAlpha(alpha)` / `GetAlpha()` | `0` to `1`, times the scene's alpha. |
| `SetUseCenterForOrigin(x, y, z)` / `IsUsingCenterForOrigin()` | For each axis, centres the model's current bounding box on the actor's position. |
| `Show()` / `Hide()` / `SetShown(shown)` / `IsShown()` | |
| `IsVisible()` | Shown, and the scene is visible. |
| `SetAnimation(animID [, variation [, speed [, offsetSeconds]]])` | Plays an animation. It loops. A non-number `animID` raises `<name>:SetAnimation(): Invalid animation type used`; an ID of `1866` or more is ignored. |
| `GetAnimation()` / `GetAnimationVariation()` | The variation reads `4294967295` when none was given. |
| `SetAnimationBlendOperation(op)` / `GetAnimationBlendOperation()` | `Enum.ModelBlendOperation`: `None` (0) or `Anim` (1, default), whether a new animation blends from the old one. Any other value raises the usage error. |
| `SetPaused(paused [, affectsGlobalPause])` / `GetPaused()` | Holds the animation on its current frame. `GetPaused` returns the actor's flag, then the global one. |
| `SetSpellVisualKit([kitID [, oneShot]])` / `GetSpellVisualKit()` | Shows a spell visual kit's effects on the model, at the model's attachment points, with the kit's tint and alpha. With `oneShot` the effects play once; without it they stay until the kit or the model changes. `0` or no ID removes the kit. A new model shows the same kit. |
| `PlayAnimationKit(animationKit [, isLooping])` / `StopAnimationKit()` | Have no effect: this client has no animation kits. |
| `GetActiveBoundingBox()` | Six numbers, bottom `x, y, z` then top `x, y, z`, of the current animation, in model space. Six `nil`s until the model loads. |
| `GetMaxBoundingBox()` | The same for the whole model. |
| `GetObjectType()` / `IsObjectType(type)` / `GetName()` / `GetParent()` | |
| `HasScript(type)` / `GetScript(type)` / `SetScript(type, func)` / `HookScript(type, func)` | |

Actor scripts: `OnLoad`, `OnUpdate(self, elapsed)`, `OnModelLoading`
(a model was set), `OnModelLoaded`, `OnModelCleared` and
`OnAnimFinished` (each time the animation reaches its end).

```lua
local murloc = scene:CreateActor()
murloc:SetScript("OnModelLoaded", function(self)
    local bx, by, bz, tx, ty, tz = self:GetActiveBoundingBox()
    print("height", tz - bz)
end)
murloc:SetModelByPath("Creature\\Murloc\\Murloc.m2")
murloc:SetAnimation(4)  -- walk
```

An actor template is a top-level `<Actor>` element. It takes `name`,
`virtual="true"`, `inherits`, `mixin`, `alpha`, `scale` and `file`, and
`<KeyValues>` and `<Scripts>` children. A script element has a body, a
`function="GlobalName"` attribute or a `method="Name"` attribute (see
[XML Templates](#xml-templates)).

```xml
<Actor name="MyActorTemplate" virtual="true" scale="1.5">
    <Scripts>
        <OnLoad>self:SetAlpha(0.8)</OnLoad>
    </Scripts>
</Actor>
```

```lua
local actor = scene:CreateActor(nil, "MyActorTemplate")
```

### Scene templates

These templates give a scene the standard behaviour: an orbit camera and
actors laid out from scene data.

| Template | Behaviour |
|---|---|
| `NonInteractableModelSceneMixinTemplate` | Lays the scene out from scene data. The mouse does nothing. |
| `ModelSceneMixinTemplate` | The same, plus mouse control: drag with the left button to turn the camera, use the wheel to zoom. |
| `NoZoomModelSceneMixinTemplate` | Mouse control without zoom. |
| `PanningModelSceneMixinTemplate` | Mouse control, and the right button moves the camera target. |
| `NoCameraControlModelSceneMixinTemplate` | The mouse does not move the camera. |
| `StoreModelSceneMixinTemplate` | `ModelSceneMixinTemplate` with `allowOverlappedModels` set. |
| `ModelSceneActorTemplate` | The actor template the scene templates use. It scales a model to its scene data. |

`scene:TransitionToModelSceneID(modelSceneID, cameraTransitionType,
cameraModificationType [, forceEvenIfSame])` sets up the scene's camera
and actors from the scene data:

- `cameraTransitionType` is `CAMERA_TRANSITION_TYPE_IMMEDIATE` or
  `CAMERA_TRANSITION_TYPE_INTERPOLATION`.
- `cameraModificationType` is `CAMERA_MODIFICATION_TYPE_DISCARD` or
  `CAMERA_MODIFICATION_TYPE_MAINTAIN`.

`scene:GetActorByTag(tag)` then gives an actor by the tag the scene data
uses. `scene:GetActiveCamera()` gives the orbit camera.

```xml
<ModelScene name="MyMountPreview" inherits="ModelSceneMixinTemplate" parent="UIParent">
    <Size x="300" y="300"/>
    <Anchors><Anchor point="CENTER"/></Anchors>
</ModelScene>
```

```lua
MyMountPreview:TransitionToModelSceneID(4, CAMERA_TRANSITION_TYPE_IMMEDIATE,
    CAMERA_MODIFICATION_TYPE_DISCARD, true)
local mount = MyMountPreview:GetActorByTag("unwrapped")
mount:SetModelByCreatureDisplayID(2404)
```

`scene:AttachPlayerToMount(mountActor, animation, isSelfMount,
disablePlayerMountPreview [, spellVisualKitID [, usePlayerNativeForm]])`
shows your character on the mount, on the scene's `player-rider` actor,
with weapons sheathed and left off. With `isSelfMount` or
`disablePlayerMountPreview` it clears the rider instead.

```lua
MyMountPreview:AttachPlayerToMount(mount, 91, false, false)
```

The scene data covers these scenes:

| Scene | Use | Actor tags |
|---|---|---|
| 4 | A mount | `unwrapped` (the mount), `wrapped`, `player-rider` |
| 44 | A large mount, such as a Qiraji battle tank | `unwrapped`, `wrapped`, `player-rider` |
| 596 | A character | `player` and one tag for each race and gender, such as `orc` or `tauren-male` |

Each scene has one camera, tagged `primary`.

### `C_ModelInfo`

The scene data that the scene templates read.

| Function | Returns |
|---|---|
| `C_ModelInfo.GetModelSceneInfoByID(modelSceneID)` | `modelSceneType, modelCameraIDs, modelActorsIDs, flags`. The two ID lists are arrays. |
| `C_ModelInfo.GetModelSceneCameraInfoByID(modelSceneCameraID)` | `{ modelSceneCameraID, scriptTag, cameraType, target, yaw, pitch, roll, zoomDistance, minZoomDistance, maxZoomDistance, zoomedTargetOffset, zoomedYawOffset, zoomedPitchOffset, zoomedRollOffset, flags }`. `cameraType` is `"OrbitCamera"`; `flags` is `Enum.ModelSceneSetting`. |
| `C_ModelInfo.GetModelSceneActorInfoByID(modelActorID)` | `{ modelActorID, scriptTag, position, yaw, pitch, roll, normalizeScaleAggressiveness, useCenterForOriginX, useCenterForOriginY, useCenterForOriginZ, modelActorDisplayID }`. `normalizeScaleAggressiveness` and `modelActorDisplayID` can be `nil`. |
| `C_ModelInfo.GetModelSceneActorDisplayInfoByID(modelActorDisplayID)` | `{ animation, animationVariation, animSpeed, animationKitID, spellVisualKitID, alpha, scale }`. The two kit IDs can be `nil`. |
| `C_ModelInfo.AddActiveModelScene` / `AddActiveModelSceneActor` / `ClearActiveModelScene` / `ClearActiveModelSceneActor` | Nothing. They have no effect. |

An unknown ID returns nothing. A missing or non-number ID raises the
function's usage error. `target`, `zoomedTargetOffset` and `position`
are `Vector3D` objects.

- `Enum.ModelSceneSetting`: `AlignLightToOrbitDelta` (1).
- `Enum.UIModelSceneActorFlag`: `Deprecated1` (1), `UseCenterForOriginX`
  (2), `UseCenterForOriginY` (4), `UseCenterForOriginZ` (8).
- `Enum.ModelSceneType`, the `modelSceneType` values: `MountJournal` (0)
  to `AzeriteRewardGlow` (15). Scene 596 is `PartyPose` (12).
- `Enum.UIModelSceneFlags`, the scene `flags`: `SheatheWeapon` (1),
  `HideWeapon` (2), `Autodress` (4), `NoCameraSpin` (8).

### Vectors, rectangles, splines and cursor helpers

The Lua library that the scene templates use. Addons can use it too.

| Function | Description |
|---|---|
| `CreateVector3D(x, y, z)` | A `Vector3DMixin` object, with `GetXYZ`, `SetXYZ`, `ScaleBy`, `DivideBy`, `Add`, `Subtract`, `Cross`, `Dot`, `GetLength`, `GetLengthSquared`, `Normalize`, `IsEqualTo` and `Clone`. |
| `Vector3D_Add`, `Vector3D_Subtract`, `Vector3D_Cross`, `Vector3D_Dot`, `Vector3D_Normalize` and the other `Vector3D_*` functions | The same operations on plain numbers. |
| `CreateVector2D(x, y)` | A `Vector2DMixin` object, with `GetXY`, `SetXY`, `ScaleBy`, `DivideBy`, `Add`, `Subtract`, `Cross`, `Dot`, `IsZero`, `GetLength`, `GetLengthSquared`, `Normalize`, `RotateDirection`, `IsEqualTo` and `Clone`. `AreVector2DEqual(left, right)` compares two of them, or `nil`s. |
| `Vector2D_Add`, `Vector2D_Subtract`, `Vector2D_Cross`, `Vector2D_Dot`, `Vector2D_Normalize`, `Vector2D_RotateDirection`, `Vector2D_CalculateAngleBetween` and the other `Vector2D_*` functions | The same operations on plain numbers. |
| `CreateRectangle(left, right, top, bottom)` | A `RectangleMixin` object, with `GetLeft`, `GetRight`, `GetTop`, `GetBottom`, `GetWidth`, `GetHeight`, `GetCenter`, `SetSides`, `SetSize`, `SetCenter`, `Move`, `Stretch`, `Lerp`, `EnclosesPoint`, `EnclosesRect`, `IntersectsRect`, `IsEmpty`, `IsInsideOut` and `Reset`. |
| `CreateCatmullRomSpline(numDimensions)` | A Catmull-Rom spline of 1 to 4 dimensions: `AddPoint`, `GetPoint`, `GetNumPoints`, `ClearPoints`, `CalculatePointOnGlobalCurve(t)`. |
| `GetCursorDelta()` | How far the cursor moved since the last frame, in `GetCursorPosition` units. Every handler in a frame gets the same value. |
| `InputUtil.GetCursorPosition(parent)` / `InputUtil.GetCursorDelta(parent)` | The same, divided by `parent`'s effective scale. |
| `GetScaledCursorDelta()` | `GetCursorDelta()` divided by `UIParent`'s effective scale. |
| `GetAppropriateTopLevelParent()` | `UIParent`, or the frame set with `SetAlternateTopLevelParent(frame)` while it is shown. `ClearAlternateTopLevelParent()` removes that frame. |

---

## Nameplates

The game's own nameplates, with the nameplate API and events addons use
to find and decorate them.

### `C_NamePlate.GetNamePlates()`

Returns a new array of the nameplate frames now shown, in no set order.
Each frame is the same Lua object every time, so fields an addon sets on
it stay there.

```lua
for _, plate in ipairs(C_NamePlate.GetNamePlates()) do
    plate:SetAlpha(0.8)
end
```

### `C_NamePlate.GetNamePlateForUnit(unitToken [, includeForbidden])`

Returns the nameplate frame of the unit `unitToken` names, or `nil` when
that unit has no nameplate. Any unit token works: `"target"`,
`"mouseover"`, `"nameplate3"`, `"party1target"`. A `unitToken` that is
not a string raises an error. `includeForbidden` changes nothing.

```lua
local plate = C_NamePlate.GetNamePlateForUnit("target")
if plate then plate:SetScale(1.2) end
```

### `nameplateN` unit tokens

`"nameplate1"`, `"nameplate2"` and so on name the units that have a
nameplate. A unit that gets a nameplate takes the lowest free number and
keeps it until it loses the nameplate. Other nameplates keep their numbers
when one goes away, and its number goes to the next unit that gets a
nameplate.

- A token names its unit from that unit's `NAME_PLATE_UNIT_ADDED` to the
  end of its `NAME_PLATE_UNIT_REMOVED`. Between them, `UnitName`,
  `UnitHealth`, `UnitGUID` and every other unit function take it, and so
  do macro conditions such as `[@nameplate2]`.
- Unit events fire for the token too: a unit with a nameplate fires
  `UNIT_HEALTH`, `UNIT_AURA` and the rest once with `arg1 == "nameplateN"`,
  as well as once for each other token that names it. `UNIT_*` events
  registered with `Frame:RegisterUnitEvent(event, "nameplate3")` work.
- The engine's trailing hops work: `"nameplate3target"`.
- `UnitTokenFromGUID` and `GameTooltip:GetUnit` answer `"nameplateN"` for
  a unit with a nameplate, unless the unit is you, your vehicle, your pet,
  or a party or raid member or pet.

```lua
UnitName("nameplate1")                 -- the name of the unit nameplate 1 shows
UnitTokenFromGUID(UnitGUID("target"))  -- "nameplate4" for a mob with a nameplate
```

### `NAME_PLATE_CREATED` / `NAME_PLATE_UNIT_ADDED` / `NAME_PLATE_UNIT_REMOVED` events

| event | payload | fires |
|---|---|---|
| `NAME_PLATE_CREATED` | `namePlateFrame` | the first time a nameplate frame is shown. Build your additions to the frame here; the frame is shown again for other units later |
| `NAME_PLATE_UNIT_ADDED` | `unitToken` | when a unit gets a nameplate. `unitToken` is its `"nameplateN"` token, which names the unit from now on |
| `NAME_PLATE_UNIT_REMOVED` | `unitToken` | when a unit loses its nameplate: it goes out of range, dies, or nameplates are turned off. The token and `GetNamePlateForUnit` still answer for the unit during the event, and not after |

A frame's `NAME_PLATE_CREATED` comes before its first
`NAME_PLATE_UNIT_ADDED`. When a unit moves to another nameplate frame, its
`NAME_PLATE_UNIT_REMOVED` for the old token comes before its
`NAME_PLATE_UNIT_ADDED` for the new one. After `/reload`, every frame
shown fires `NAME_PLATE_CREATED` again, then `NAME_PLATE_UNIT_ADDED`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("NAME_PLATE_CREATED")
f:RegisterEvent("NAME_PLATE_UNIT_ADDED")
f:RegisterEvent("NAME_PLATE_UNIT_REMOVED")
f:SetScript("OnEvent", function(self, event, arg)
    if event == "NAME_PLATE_CREATED" then
        arg.myText = arg:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
        arg.myText:SetPoint("BOTTOM", arg, "TOP")
    elseif event == "NAME_PLATE_UNIT_ADDED" then
        local plate = C_NamePlate.GetNamePlateForUnit(arg)
        plate.myText:SetText(UnitLevel(arg))
    else
        C_NamePlate.GetNamePlateForUnit(arg).myText:SetText("")
    end
end)
```

### Nameplate distance (`nameplateMaxDistance`)

The `nameplateMaxDistance` CVar is the farthest, in yards, that a unit
shows a nameplate. It is `41` by default and takes `0` to `1000`; a
value outside that range counts as the nearest end. It is saved with your
settings and takes effect at once. In arenas, nameplates show at any
distance.

Units the game has not loaded around you have no nameplate, however large
the value.

```lua
SetCVar("nameplateMaxDistance", "60")
```

### Which units have nameplates

The friendly and enemy nameplate switches (`nameplateShowFriends`,
`nameplateShowEnemies`, set by the nameplate key bindings and options)
decide whether each side has nameplates at all. These CVars then choose by
kind. All are `1` by default, so they hide nameplates only when turned off,
and all are saved with your settings.

| CVar | `0` hides the nameplates of |
|---|---|
| `nameplateShowFriendlyPlayers` | friendly players, and the pets, guardians and totems of friendly players |
| `nameplateShowFriendlyNpcs` | other friendly units |
| `nameplateShowFriendlyPlayerPets` | the pets of friendly players |
| `nameplateShowFriendlyPlayerGuardians` | the guardians of friendly players |
| `nameplateShowFriendlyPlayerTotems` | the totems of friendly players |
| `nameplateShowEnemyPets` | the pets of enemy players |
| `nameplateShowEnemyGuardians` | the guardians of enemy players |
| `nameplateShowEnemyTotems` | the totems of enemy players |

The pet, guardian and totem CVars apply to units that a player controls
or created. Units of non-players are never chosen by kind.

Setting `nameplateShowEnemyMinions` sets `nameplateShowEnemyPets`,
`nameplateShowEnemyGuardians` and `nameplateShowEnemyTotems` to the same
value. `nameplateShowFriendlyPlayerMinions` does the same for the three
friendly-player kinds.

```lua
SetCVar("nameplateShowFriendlyNpcs", "0")  -- friendly nameplates for players only
SetCVar("nameplateShowEnemyMinions", "0")  -- no nameplates for enemy pets, guardians and totems
```

### Class-coloured friendly names (`nameplateUseClassColorForFriendlyPlayerUnitNames`)

When the `nameplateUseClassColorForFriendlyPlayerUnitNames` CVar is `1`,
the name on a friendly player's nameplate shows in the player's class
colour in place of white. It is `0` by default, is saved with your
settings, and takes effect at once on the nameplates that show.

- A friendly player is a player for whom `UnitIsFriend("player", unit)` is
  true. A member of your party that you can attack, such as in a duel, is
  not one.
- When a player stops being friendly, for example at the start of a duel,
  the name turns white again. It takes the class colour again when the
  player is friendly again.
- The yellow name of the nameplate under the mouse and the red flash when
  the unit takes damage still show. The class colour comes back after
  them.
- The class colours are the ones that nameplates use for the health bars
  of enemy players when class colours for nameplates are on.

```lua
SetCVar("nameplateUseClassColorForFriendlyPlayerUnitNames", "1")
```

### Nameplate stacking (`nameplateStackingTypes`)

`nameplateStackingTypes` is a bitfield CVar that selects which nameplates
stack. A nameplate that stacks moves up when it overlaps another nameplate,
so the two do not cover each other. Read and set the bits with
`C_CVar.GetCVarBitfield` and `C_CVar.SetCVarBitfield`, by
`Enum.NamePlateStackType`:

| Bit | Nameplates that stack |
|---|---|
| `1` (`Enemy`) | units the player can attack |
| `2` (`Friendly`) | all other units |

No bit is set by default. The value is saved with your settings.

- Nameplates are placed in order of their `nameplateN` number. A nameplate
  with a higher number moves up and sits on top of each lower one that it
  overlaps.
- Two nameplates overlap when their boxes touch. A box is the nameplate's
  width times `nameplateOverlapH` (default `0.8`) and its height times
  `nameplateOverlapV` (default `1.1`), centred on the nameplate. A lower
  `nameplateOverlapH` lets nameplates that are side by side come closer
  before one moves. A higher `nameplateOverlapV` puts more space between
  stacked nameplates.
- In a stack of 6 or more nameplates, each nameplate moves only 0.7 of
  that distance, so tall stacks are closer together.
- A nameplate glides to its new position and back down when it no longer
  overlaps. A nameplate that moved up stays below 92% of the screen height.
- While a bit is set, `nameplateAllowOverlap` has no effect.

```lua
C_CVar.SetCVarBitfield("nameplateStackingTypes", Enum.NamePlateStackType.Enemy, true)
SetCVar("nameplateOverlapV", "0.8")  -- stacked nameplates sit closer together
```

### `C_NamePlate.SetNamePlateSize(width, height)` / `GetNamePlateSize()`

`SetNamePlateSize` sets the size of every nameplate, in the units
`Frame:SetSize` takes. It resizes the nameplates now shown, and every
nameplate takes the size when it is shown for a unit. The size is the
area the cursor finds a nameplate in, for hover and clicks. The
nameplate's health bar, cast bar and level grow and shrink with it; the
name text keeps its size. The size lasts until you exit the game,
`/reload` included.

`GetNamePlateSize` returns `width, height`: the size set last, or the
game's own nameplate size before any.

A missing or non-number argument raises an error.

```lua
C_NamePlate.SetNamePlateSize(140, 40)   -- a larger area to click
print(C_NamePlate.GetNamePlateSize())   -- 140 40
```

### `C_NamePlateManager.SetNamePlateHitTestInsets(type, left, right, top, bottom)` / `GetNamePlateHitTestInsets(type)`

`SetNamePlateHitTestInsets` sets how far in from each edge the nameplates
of a type stop taking the cursor. `type` is `0` for friendly nameplates
and `1` for enemy nameplates: a nameplate is an enemy nameplate when you
can attack its unit. Any other `type` means `0`. The insets are in the
units `Frame:SetSize` takes, times the nameplate's scale. A positive
inset makes the area smaller; a negative one cannot make it larger than
the nameplate. The insets are `0` again after `/reload`.

`GetNamePlateHitTestInsets(type)` returns `left, right, top, bottom`.

A missing or non-number argument raises an error.

```lua
-- enemy nameplates take the cursor only on their lower half
local _, height = C_NamePlate.GetNamePlateSize()
C_NamePlateManager.SetNamePlateHitTestInsets(1, 0, 0, height / 2, 0)
```

---

## New Items

Bag interfaces use these functions to show a glow on items that are new.

An item becomes new when the server gives it to you. Items that you loot,
create, buy, or get as a reward become new. Loot that goes onto a stack
that you already have makes that stack new. These items do not become new:

- Items that you take from mail or get in a trade.
- Items that you move between bags, the bank, and your equipment.
- The new stack that you make when you split a stack.
- Currency tokens, such as emblems.

The flag stays with the item when it moves to a different slot. The flag
stays until `C_NewItems.RemoveNewItem` or `C_NewItems.ClearAll` clears it,
or until you exit the game. It stays when you reload the UI, and when you
log out and log in again. A maximum of 50 items get the flag. Items that
you sold or destroyed and that still have the flag count in this number.

### `C_NewItems.IsNewItem(containerIndex, slotIndex)`

Returns `true` if the item in bag `containerIndex` slot `slotIndex` has the
new flag. Otherwise it returns `false`. `containerIndex` is a bag number from
[`Enum.BagIndex`](#enumbagindex). Slot numbers start at `1`, as in
`C_Container.GetContainerItemInfo`. An empty slot, a slot that is not in the
bag, and a number that names no bag return `false`.

Both arguments are necessary and must be numbers. A negative slot is an
error.

```lua
if C_NewItems.IsNewItem(0, 3) then
    -- show the "new" glow on backpack slot 3
end
```

### `C_NewItems.RemoveNewItem(containerIndex, slotIndex)`

Clears the new flag of the item in that slot. The arguments are the same as
for `C_NewItems.IsNewItem`. An empty slot or an item without the flag
changes nothing. The item does not get the flag again when it moves to a
different slot.

### `C_NewItems.ClearAll()`

Clears every new flag.

### `BAG_NEW_ITEMS_UPDATED` event

Fires each time an item gets the new flag, also when the item has the flag
already. The event has no arguments. It does not fire when a flag is
cleared.

When the event fires, the item is in your bags and `C_NewItems.IsNewItem`
returns `true` for it. The event fires before the `BAG_UPDATE_DELAYED` for
the item. For an item in an empty slot, both come in the same frame. For
items added to a stack, `BAG_UPDATE_DELAYED` can come one or more frames
later.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("BAG_NEW_ITEMS_UPDATED")
f:SetScript("OnEvent", function()
    MyBagFrame:UpdateNewItemGlows()
end)
```

---

## Numbers

Functions that write numbers as text, with the separators, words and
abbreviations of the client's language.

### `BreakUpLargeNumbers(number[, natural])`

Returns `number` as text. The `breakUpLargeNumbers` setting changes the
result. It is `0` by default.

When `breakUpLargeNumbers` is `1`, a number from 1000 up (or from -1000
down) gets a separator between each group of three digits, and loses its
fraction. In English the separator is `,`. A smaller number keeps one
decimal when it has a fraction.

When `breakUpLargeNumbers` is `0`, the result has no separators and no
minus sign.

```lua
-- /console breakUpLargeNumbers 1
BreakUpLargeNumbers(1234567)   -- "1,234,567"
BreakUpLargeNumbers(-1234.9)   -- "-1,234"
BreakUpLargeNumbers(5.26)      -- "5.3"
-- /console breakUpLargeNumbers 0
BreakUpLargeNumbers(-1234567)  -- "1234567"
BreakUpLargeNumbers(1234.5)    -- "1234.5"
```

When `natural` is `true`, the function first removes the fraction. Then,
when `breakUpLargeNumbers` is `1`, a number of a million or more becomes a
number word. When the whole part has fewer than three digits, the text
keeps one decimal, cut and not rounded. A decimal of 0 does not show. A
smaller number, and every negative number, is written as above. In Korean
and Chinese, the words count ten thousands and hundred millions. When
`breakUpLargeNumbers` is `0`, the result is the whole number.

```lua
BreakUpLargeNumbers(1234567, true)    -- "1.2 million"
BreakUpLargeNumbers(1050000, true)    -- "1 million"
BreakUpLargeNumbers(123456789, true)  -- "123 million"
BreakUpLargeNumbers(999999, true)     -- "999,999"
```

The result has at most 31 characters. When `number` is not a number, the
function raises `Usage: BreakUpLargeNumbers(number[, natural])`.

### `AbbreviateNumbers(number[, options])`

Returns `number` shortened with an abbreviation. The function uses the
first breakpoint that `number` reaches. It divides `number` by the
breakpoint's `significandDivisor`, rounds the result down, divides it by
`fractionDivisor` and adds the abbreviation. Below every breakpoint, the
result is `number` as `tostring` writes it.

```lua
AbbreviateNumbers(1234)     -- "1.2K"
AbbreviateNumbers(12345)    -- "12K"
AbbreviateNumbers(1999999)  -- "1.9M"
AbbreviateNumbers(-12345)   -- "-12345"
```

The default breakpoints are the ones that
[`C_StringUtil.GetDefaultAbbreviationBreakpoints`](#c_stringutilgetdefaultabbreviationbreakpointslocale)
returns. `options` is an optional table:

| Field | Description |
|---|---|
| `breakpointData` | A list of breakpoints to use in place of the defaults, largest first. An empty list uses no breakpoints. |
| `locale` | Use the defaults of this locale, such as `"zhCN"`. Korean and Chinese have their own. When this field is missing, or names no locale, the client's locale is used. |

A breakpoint is a table:

| Field | Description |
|---|---|
| `breakpoint` | Required. The smallest number that the breakpoint applies to. |
| `abbreviation` | Required. The name of a global string, such as `"FIRST_NUMBER_CAP_NO_SPACE"`, or the text itself. A name with no global string adds nothing. |
| `significandDivisor` | Required. The number is divided by this and rounded down. |
| `fractionDivisor` | Required. The rounded result is divided by this, which gives its decimals. |
| `abbreviationIsGlobal` | `false` to add `abbreviation` as it is. Default `true`. |

```lua
local hours = { breakpoint = 100, abbreviation = "h", significandDivisor = 10,
    fractionDivisor = 10, abbreviationIsGlobal = false }
AbbreviateNumbers(123456, { breakpointData = { hours } })  -- "1234.5h"
```

A field with the wrong type raises an error that names the field, such as
`Current Field: [breakpointData,significandDivisor]`. The `config` field is
not supported: a value other than `nil` raises the usage error.

### `AbbreviateLargeNumbers(number[, options])`

Works as [`AbbreviateNumbers`](#abbreviatenumbersnumber-options), with
other default breakpoints: whole thousands from 100000 and whole millions
from 100 million. The result is rounded to a whole number. In Korean and
Chinese, a breakpoint with a `fractionDivisor` above 1 keeps two decimals.
Below every breakpoint, the result is `BreakUpLargeNumbers(number)`.

```lua
AbbreviateLargeNumbers(123456)     -- "123 K"
AbbreviateLargeNumbers(12345678)   -- "12345 K"
AbbreviateLargeNumbers(123456789)  -- "123 M"
AbbreviateLargeNumbers(1234.5)     -- "1,234" when breakUpLargeNumbers is 1
```

### `C_StringUtil.GetDefaultAbbreviationBreakpoints([locale])`

Returns the default breakpoints of `AbbreviateNumbers`, largest first, for
`locale` or for the client's locale. Each breakpoint is a table with all
five fields. The locales are `enUS`, `koKR`, `frFR`, `deDE`, `zhCN`, `zhTW`,
`esES`, `esMX`, `ruRU`, `ptBR` and `itIT`, in upper or lower case. Another
string raises an error that starts `Invalid locale name`.

```lua
local breakpoints = C_StringUtil.GetDefaultAbbreviationBreakpoints()
-- breakpoints[1]: breakpoint 1e13, abbreviation "FOURTH_NUMBER_CAP_NO_SPACE",
-- significandDivisor 1e12, fractionDivisor 1, abbreviationIsGlobal true
```

---

## Player Info

### `C_PlayerInfo.CanUseItem(item)`

Returns `true` iff the local player meets the item's use/equip requirements — the
"is the item red in the tooltip" gate. This is distinct from `IsUsableItem`
(whether the item's on-use ability is castable right now). `item` is an item ID,
link or name. Any other value raises
`Usage: local isUseable = C_PlayerInfo.CanUseItem(itemID)`; an unknown item
returns `false`.

```lua
C_PlayerInfo.CanUseItem(6948)    -- Hearthstone → true (no requirements)
C_PlayerInfo.CanUseItem(12640)   -- Lionheart Helm (plate) → true on a Warrior, false on a Mage
C_PlayerInfo.CanUseItem(49623)   -- Shadowmourne → false below level 80 / without the weapon skill
```

All of these must pass:

- **Proficiency** — the player is trained in the item's weapon/armor subclass
  (the plate-on-a-Mage gate).
- **Required level** — `RequiredLevel <= player level`.
- **Class / race** — the item's allowable-class and allowable-race masks include
  the player.
- **Required skill** — the player has the item's skill line at rank ≥ required
  (e.g. a mount "Requires Riding (150)").
- **Required spell** — the player knows the item's prerequisite spell (e.g. a
  crafting specialization "Requires Armorsmith").
- **Required reputation** — the player's standing with the item's faction reaches
  the required reaction band.

An item that is not cached yet returns `false` and does not start a load;
call `GetItemInfo` on it first if needed.

### `C_PlayerInfo.GetAlternateFormInfo()`

Returns `hasAlternateForm, inAlternateForm`: whether the player's race has
a second form, and whether the player is in it. No race has one, so both
are `false`.

### `C_Glue.IsOnGlueScreen()`

`true` at the login and character screens, `false` in the world.

### `GetSheathState()`

Returns which kind of weapon you have drawn:

| Value | Meaning |
|---|---|
| `1` | None: your weapons are put away. |
| `2` | A melee weapon is drawn. |
| `3` | A ranged weapon is drawn. |

```lua
if GetSheathState() == 3 then
    -- the ranged weapon is out
end
```

Returns `nil` before you've entered the world. A `ToggleSheath()` shows up
right away. To change the state, use `ToggleSheath()`.

### `GetShapeshiftFormID()`

Returns the ID of your current shapeshift form, stance or stealth, or
`nil` when you aren't in one.

| Class | Form IDs |
|---|---|
| Druid | `1` Cat, `2` Tree of Life, `3` Travel, `4` Aquatic, `5` Bear, `8` Dire Bear, `27` Swift Flight, `29` Flight, `31` Moonkin |
| Warrior | `17` Battle, `18` Defensive, `19` Berserker |
| Shaman | `16` Ghost Wolf |
| Rogue | `13` Shadow Dance, `30` Stealth |
| Priest | `28` Shadowform, `32` Spirit of Redemption |
| Warlock | `22` Metamorphosis |

```lua
if GetShapeshiftFormID() == 1 then
    -- in Cat Form
end
```

Returns `nil` before you've entered the world. A `CancelShapeshiftForm()`
shows up right away. `UPDATE_SHAPESHIFT_FORM` fires when the form changes.

### `GetAverageItemLevel()`

Returns `avgItemLevel, avgItemLevelEquipped, avgItemLevelPvp`.

- `avgItemLevel` is the average item level of the best gear that you own
  and can use: your equipped items, your bags, the bank and the bank
  bags. The bank window does not have to be open.
- `avgItemLevelEquipped` is the average item level of the items that you
  wear.
- `avgItemLevelPvp` is the same as `avgItemLevel`. Items have no separate
  PvP item level.

```lua
local overall, equipped = GetAverageItemLevel()
print(("Item level %d (equipped %d)"):format(overall, equipped))
```

An item counts only if you can use it. An item that is red in its tooltip
does not count. Shirts, tabards, bags, quivers and ammo do not count.

The function keeps the best item for each kind of slot. For rings,
trinkets, one-hand weapons and two-hand weapons it also keeps the second
best, because you can wear two of them. Each item counts in one slot
only. An empty slot counts as item level 0.

The average uses the better of two weapon choices:

- One-hand: the main hand and the off hand, divided over 17 slots.
- Two-hand: the best two-hand weapon, divided over 16 slots.

The main hand and the off hand come from the weapons that you can hold
together. If you can dual wield, the off hand can be a second one-hand
weapon. With Titan's Grip, both hands can hold a two-hand weapon. If you
cannot dual wield, the off hand is a shield or an off-hand item.

If the data for an item is not loaded, the function requests it. Until
all of it loads, the function returns the last result, or `0, 0, 0`
before the first one. `PLAYER_AVG_ITEM_LEVEL_UPDATE` fires when the new
result is ready.

### `PLAYER_AVG_ITEM_LEVEL_UPDATE` event

Payload: *(none)*

Fires when the values that `GetAverageItemLevel` returns change. Your
gear changes them when you equip, remove, buy, sell, loot or move an
item. Your level, spells, skills and reputation change them when they
change which items you can use or which weapons you can hold together.
The event also fires when the data of a requested item loads, and once
after login or `/reload` when the first result is ready (unless all of
its values are 0). It fires at most once per frame, at the end of the
frame.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_AVG_ITEM_LEVEL_UPDATE")
f:SetScript("OnEvent", function()
    local overall, equipped = GetAverageItemLevel()
    print(overall, equipped)
end)
```

---

## Quest Log

A mix of modern accessors. Two flavors:

* **Active-log** (`GetQuestIDForLogIndex`, `ReadyForTurnIn`) read the
  player's current quest log array — the same data 3.3.5's
  `GetQuestLogTitle(index)` exposes, but reshaped to match retail's
  questID-keyed surface.
* **Static-info** (`GetTitleForQuestID`, `RequestLoadQuestByID`) read
  the `questcache.wdb` store keyed by questID; works for any quest
  the engine has seen, even ones not in the player's log. Pair them:
  call `RequestLoadQuestByID` when you want a quest, listen for
  `QUEST_DATA_LOAD_RESULT`, then read with `GetTitleForQuestID` once
  the event fires.

### `C_QuestLog.GetQuestIDForLogIndex(questLogIndex)`

Returns the `questID` for the given 1-based slot in the player's
quest log, or `nil` if the slot is empty / out of range / a category
header.

```lua
for i = 1, GetNumQuestLogEntries() do
    local id = C_QuestLog.GetQuestIDForLogIndex(i)
    if id then
        print(i, id, GetQuestLogTitle(i))
    end
end
```

The quest log alternates real quests with category-header rows
("Elwynn Forest", "Westfall", ...). Headers return `nil` to match
retail semantics — modern callers walk by index and skip whatever
the index getter rejects, instead of having to inspect the
`isHeader` return from `GetQuestLogTitle` directly.

An index can change whenever the quest log changes (a quest added,
removed or re-sorted). Keep the questID, not the index, if you need a
lasting reference.

### `C_QuestLog.ReadyForTurnIn(questID)`

Returns `true` iff `questID` is in the player's quest log AND ready
to be handed in to a turn-in NPC.

```lua
C_QuestLog.ReadyForTurnIn(70)    -- true if "Hare Today, Gone Tomorrow" is complete
C_QuestLog.ReadyForTurnIn(99999) -- false for quests not in the log
```

A quest is ready when its objectives are met, or when it has none
(a "talk to NPC X" quest). This is the same test the quest giver uses
when it marks an active quest as complete. The quest's data must be
loaded; for a quest in your log it almost always is.

Returns `false` for a quest that is not in your log, still in progress,
failed or expired. A missing or non-number `questID` raises the usage
error.

### `C_QuestLog.GetTitleForQuestID(questID)`

Returns the locale-applied quest title from the engine's quest
static-info cache, or `nil` if the cache hasn't loaded the record yet.

```lua
C_QuestLog.GetTitleForQuestID(70)    -- "Hare Today, Gone Tomorrow" (if cached)
C_QuestLog.GetTitleForQuestID(99999) -- nil for unknown / uncached
```

Title-only getter — doesn't auto-warm the cache. For quests that
might not be cached yet (because the player has never visited the
giver and the title hasn't come up via tooltip / chatlink), pair
this with `C_QuestLog.RequestLoadQuestByID(questID)` and listen for
[`QUEST_DATA_LOAD_RESULT`](#quest_data_load_result-event).

Cache state is independent of the player's active quest log —
quests the player has never seen can still resolve once their
`SMSG_QUEST_QUERY_RESPONSE` has been processed (e.g. after a
hyperlink hover, a chat-link click, or our explicit request path).

### `C_QuestLog.RequestLoadQuestByID(questID)`

Kicks off a `CMSG_QUEST_QUERY` for `questID` if its data isn't
already cached, then fires
[`QUEST_DATA_LOAD_RESULT(questID, success)`](#quest_data_load_result-event)
when the response arrives (or immediately, if it was already
cached). A request made at login or during a loading screen is
sent when the player enters the world, so the event still fires.

```lua
local function ReadyTitle(questID, callback)
    if C_QuestLog.GetTitleForQuestID(questID) then
        callback(C_QuestLog.GetTitleForQuestID(questID))
        return
    end
    local f = CreateFrame("Frame")
    f:RegisterEvent("QUEST_DATA_LOAD_RESULT")
    f:SetScript("OnEvent", function(_, _, id, success)
        if id == questID then
            f:UnregisterAllEvents()
            callback(success and C_QuestLog.GetTitleForQuestID(id) or nil)
        end
    end)
    C_QuestLog.RequestLoadQuestByID(questID)
end
```

Returns nothing — same as modern WoW. The completion event is the
contract.

### `C_QuestLog.IsQuestFlaggedCompleted(questID)`

Returns `true` if you have completed the quest, else `false`. The answer
comes at once, with no request or event to wait for. A quest counts as
completed as soon as the server confirms your turn-in. Whether daily and
repeatable quests you have turned in count is up to the server.

The client gets your completed quests from the server shortly after you
log in, after `PLAYER_LOGIN` has fired. Until they arrive, every quest
returns `false`. When they arrive, `QUEST_QUERY_COMPLETE` fires, and from
then on the stock `GetQuestsCompleted` returns the same quests. Code that
runs at login should wait for `QUEST_QUERY_COMPLETE`.

A missing or non-number `questID` raises a usage error.

```lua
if not C_QuestLog.IsQuestFlaggedCompleted(70) then
    print("Hare Today, Gone Tomorrow is still to do")
end
```

### `C_QuestLog.GetAllCompletedQuestIDs()`

Returns an array of the questIDs of every quest you have completed, in
ascending order. It follows the same rules as
`C_QuestLog.IsQuestFlaggedCompleted`, and is empty until your completed
quests arrive after login.

```lua
local done = C_QuestLog.GetAllCompletedQuestIDs()
print(#done .. " quests completed")
```

---

## Regions

### `Region:SetShown([shown])`

Shows the frame, texture or font string when `shown` is true, and hides it
when `shown` is false, `nil` or missing. Any value other than `false` and
`nil` counts as true.

```lua
closeButton:SetShown(isEditable)
icon:SetShown(texturePath ~= nil)
label:SetShown(not compact)
```

A protected frame obeys the same rules as `Show` and `Hide`: during combat,
addon code cannot show or hide it, and the attempt raises
`ADDON_ACTION_BLOCKED`.

### `Region:GetSourceLocation()`

Returns where a frame, texture or font string was made, as `"file:line"`:

- made by a script (`CreateFrame`, `CreateTexture`, `CreateFontString`): the
  script file and the line of the call;
- defined in XML: the XML file and the line of the element's opening tag.

```lua
local f = CreateFrame("Frame")   -- line 12 of Interface\AddOns\MyAddon\Core.lua
f:GetSourceLocation()             -- "Interface\AddOns\MyAddon\Core.lua:12"
UIParent:GetSourceLocation()      -- "Interface\FrameXML\UIParent.xml:" and a line
```

The file is the nearest one in the call stack. A call from a `/run` line or
other string code counts as the file that ran it, and a file named with
[`AddSourceLocationExclude`](#addsourcelocationexcludefilename) counts as the
file that called into it.

- `CreateFrame` with a template: the frame, and the frames its template makes,
  take the line of the call. The template's textures and font strings keep
  their XML elements. `OnLoad` can already ask.
- `CreateTexture` or `CreateFontString` with a template: the template's
  element.
- An XML object that inherits templates: its own element.
- A texture or font string with no location of its own (one the game makes)
  answers with its frame's. Anything else with no location returns
  `"UnknownFile:0"`.

The `enableSourceLocationLookup` cvar (default `1`) turns file names on. At
`0` the file reads `UnknownFile` and the line stays, and an object made while
it is `0` keeps `UnknownFile` after it is set back to `1`.

### `GetSourceLocation()`

Returns `"@file:line"` for the code that called the function that calls
`GetSourceLocation()`: two calls up. The file keeps its leading `@`.

```lua
local function Where()
    local location = GetSourceLocation()
    return location
end
Where()   -- "@Interface\AddOns\MyAddon\Core.lua:" and the line of this call
```

A C function two calls up gives `"=[C]:-1"`. Past the top of the call stack
it returns nothing.

### `AddSourceLocationExclude(fileName)`

Makes `Region:GetSourceLocation` skip every file whose path ends with
`fileName`, case and all, so the objects a helper file makes report the code
that called the helper.

```lua
-- In Interface\AddOns\MyAddon\Factory.lua:
AddSourceLocationExclude("Factory.lua")
```

It raises the usage error for a `fileName` that isn't a string, and an empty
one does nothing. The names last until the interface reloads. The library's
`Pools.lua` excludes itself, so a frame from `CreateFramePool` reports the
line that acquired it.

### `Region:GetDebugName([preferParentKey])`

Returns a name for a frame, texture or font string that the debug tools can
print:

- an object with a global name: that name;
- an object that its parent's table holds under a key: the parent's debug
  name, a dot and the key (`"CharacterFrame.TitleBg"`). A key that starts with
  a capital letter wins over one that does not;
- an object with a parent but no key: the parent's debug name, a dot and the
  object's address in lowercase hex (`"UIParent.1a2b3c4d"`);
- an object with no parent: its address alone.

With `preferParentKey`, a named object that has a parent uses the parent and
key form too, or `"ParentName, ObjectName"` when no key holds it. The choice
applies at every level of the chain. A parent whose debug name is `""` makes
the result `""`.

```lua
local f = CreateFrame("Frame", "MyFrame", UIParent)
f.Icon = f:CreateTexture()
f.Icon:GetDebugName()           -- "MyFrame.Icon"
f.Child = CreateFrame("Frame", "MyChild", f)
f.Child:GetDebugName()          -- "MyChild"
f.Child:GetDebugName(true)      -- "UIParent, MyFrame.Child"
```

In the last call, `MyFrame` also takes the parent form: `UIParent` holds it
under no key, so it reads `"UIParent, MyFrame"`.

### `Region:IsForbidden()` / `CanAccessObject(object)`

`IsForbidden` returns whether insecure code is kept from using the frame,
texture or font string. No object is forbidden, so it returns `false`.
`CanAccessObject(object)` returns whether the calling code may use the
object: `issecure() or not object:IsForbidden()`.

```lua
if CanAccessObject(frame) then frame:Show() end
```

### `C_Widget.IsWidget(value)` / `IsFrameWidget(value)` / `IsRenderableWidget(value)`

Each takes any value and returns `true` or `false`. They do not raise an
error.

| Function | `true` for |
|---|---|
| `IsWidget` | a frame, texture or font string |
| `IsFrameWidget` | a frame of any type |
| `IsRenderableWidget` | a texture or font string |

Animations, animation groups, Font objects and plain tables give `false`.

```lua
C_Widget.IsWidget(UIParent)              -- true
C_Widget.IsRenderableWidget(UIParent)    -- false
C_Widget.IsWidget(GameFontNormal)        -- false
```

---

## Reputation

`C_Reputation.*` plus `GetFactionIDByIndex` — factionID-keyed accessors for the
reputation pane's data.

The "displayed list" these index into is the 1-based, expandable list the
reputation pane shows: real factions interleaved with category header rows.
Indices shift when headers collapse or expand, so cache the factionID, not the
index.

### `GetFactionIDByIndex(factionIndex)`

Returns the factionID at a 1-based displayed-list index, or `nil` for an
out-of-range index. A category header that is a faction ("Alliance", "Wrath of
the Lich King") returns its own factionID; the "Other" and "Inactive" rows
return `0`.

```lua
GetFactionIDByIndex(1)   -- e.g. 72 (Stormwind)
```

### `C_Reputation.GetFactionDataByIndex(factionSortIndex)`

Returns a [`FactionData`](#factiondata-table-shape) table for a 1-based
displayed-list index, or `nil` for an out-of-range index. Every row in the list
returns a table, so a loop to `GetNumFactions()` never gets `nil`. The "Other"
and "Inactive" rows return a header table with `factionID` `0`, their localized
name, `isHeader` `true` and `isCollapsed` set; `reaction` is `1`, the standing fields `0`
and their other flags `false`.

A missing or non-number index raises the usage error.

```lua
local d = C_Reputation.GetFactionDataByIndex(1)
-- d.factionID == 72, d.name == "Stormwind", d.reaction == 5, d.currentStanding == 6685
```

### `C_Reputation.GetWatchedFactionData()`

Returns the [`FactionData`](#factiondata-table-shape) for the faction tracked
above the XP bar, or `nil` when none is tracked. `isWatched` is `true`.

### `C_Reputation.SetWatchedFactionByID(factionID)`

Tracks the given faction above the XP bar; `0` clears it. The choice is saved to
the server, the same as ticking the reputation pane's watch box.

```lua
C_Reputation.SetWatchedFactionByID(72)   -- track Stormwind
C_Reputation.SetWatchedFactionByID(0)    -- clear
```

### `C_Reputation.GetFactionStandings()`

Returns a flat `{ [factionID] = currentStanding }` table over every faction the
player has a reputation record for. Skips category headers, and doesn't require
the reputation pane to have been opened.

```lua
for factionID, standing in pairs(C_Reputation.GetFactionStandings()) do
    print(factionID, standing)
end
```

### `C_Reputation.GetLastStandingChange()`

Returns `(factionID, newStanding, repGained)` for the reputation change currently
being dispatched, or `nil` outside one. Valid only inside a
`FACTION_STANDING_CHANGED` or `CHAT_MSG_COMBAT_FACTION_CHANGE` handler.

### `FACTION_STANDING_CHANGED` event

Payload: `factionID, newStanding, repGained`

Fires once per reputation change, after the "+N reputation with <faction>"
message. `newStanding` is the faction's new total standing and `repGained` the
signed change (negative on a loss). Does not fire for the initial faction sync
at login.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("FACTION_STANDING_CHANGED")
f:SetScript("OnEvent", function(_, _, factionID, newStanding, repGained)
    print(("%+d rep with %d -> %d"):format(repGained, factionID, newStanding))
end)
```

### `FactionData` table shape

| Field | Type | Notes |
|-------|------|-------|
| `factionID` | number | Faction ID. |
| `name` | string | Localized faction name. |
| `description` | string | Localized description (`""` if none). |
| `reaction` | number | 1..8 — Hated, Hostile, Unfriendly, Neutral, Friendly, Honored, Revered, Exalted. |
| `currentReactionThreshold` | number | Standing at which the current reaction band starts. |
| `nextReactionThreshold` | number | Standing at which the next band starts. |
| `currentStanding` | number | Current standing. |
| `atWarWith` | boolean | Player is at war with the faction. |
| `canToggleAtWar` | boolean | The at-war flag can be toggled. |
| `isHeader` | boolean | A category header row, not a faction. |
| `isHeaderWithRep` | boolean | A header that itself has a reputation bar; `false` for every row that is not a header. |
| `isCollapsed` | boolean | Header is collapsed in the pane. |
| `isWatched` | boolean | Tracked above the XP bar. |
| `canSetInactive` | boolean | Can be moved to the Inactive list. |
| `isChild` | boolean | A sub-faction under a header. |
| `hasBonusRepGain` | boolean | Always `false`. |
| `isAccountWide` | boolean | Always `false`. |

---

## Secure Calls

These global functions call code for you and keep its problems away from
you. An error in the called code goes to the error handler and does not
stop your code. The called code starts with your taint. After the call,
you have your own taint again, so the called code cannot taint your code.
The results of the call have your taint.

The functions are available in the glue screens too.

### `securecallfunction(func, ...)`

Calls `func(...)` and returns its results.

- If `func` has an error, the error goes to the error handler and
  `securecallfunction` returns nothing.
- `func` must be a value that you can call. The call does not find a
  function by its name: a string is an error, which goes to the error
  handler.

```lua
local value = securecallfunction(rawget, someTable, "key")
```

### `securecallmethod(object, method, ...)`

Calls `object[method](object, ...)` and returns its results.

- `object` must be a table and `method` a string. Another value causes an
  error such as `bad argument #1 to 'securecallmethod' (table expected,
  got nil)`.
- The call reads `object[method]` without the metatable of `object`. A
  method that `object` gets only through `__index` is not found.
- If `object[method]` is not a function, or the method has an error, the
  error goes to the error handler and `securecallmethod` returns nothing.

```lua
if securecallmethod(pool, "Release", object) then
    -- released
end
```

### `secureexecuterange(tbl, func, ...)`

Calls `func(key, value, ...)` for each key and value of `tbl`, in the
order that `next` gives. Returns nothing.

- `tbl` must be a table and `func` a function. Another value causes the
  error `Usage: secureexecuterange(table, callback)`.
- An error in one call goes to the error handler. The calls for the other
  entries still occur.
- `func` can change or remove the values of keys that `tbl` has. Do not
  add keys to `tbl` during the calls: as with `next`, the entries that
  follow are then not known.

```lua
secureexecuterange(callbacks, function(owner, callback, ...)
    callback(owner, ...)
end, event, arg1)
```

---

## Soft Targeting

Soft targeting picks the best enemy, the best friendly unit and the best
object to interact with near you. Each pick has a unit token. The
**Interact With Target** key binding uses the picked object: this is the
Interact Key. A target that you chose never changes because of soft
targeting. Your spells and attacks with no unit given go to the soft
units: see [Spells and attacks](#spells-and-attacks). The soft enemy can
also become a hidden target: see
[Loose targets and `SoftTargetForce`](#loose-targets-and-softtargetforce).

All three are off by default. To turn them on:

```
/console SoftTargetInteract 3
/console SoftTargetEnemy 3
/console SoftTargetFriend 3
```

**Interface Options.** The Game tab of Interface Options has an
**Interact Key** page and an **Action Targeting** page. Each cvar in this
section has a control on one of them. A control changes its cvar
immediately, and Okay and Cancel do not undo it. **Defaults** sets the
cvars of the page back to their defaults. The pages are in English only.

The picks are made again 10 times each second. Between two picks, a soft
target can only be removed, for example when it goes out of range. The
best candidate is near the center of the view and near to you.

### Soft interact (`softinteract` / `anyinteract`)

**What it picks.** It picks only an object that shows an interact cursor
when you put the mouse over it. For example: an NPC with a service, a
corpse that you can loot or skin, a mailbox, a chest, or an herb or mining
node. It does not pick an enemy that you can only attack, or a player's
corpse. A game object or a dead unit must be within 16 yards. The object
must be on the screen and inside the arc. While you fish, your bobber is
picked first, wherever it is on the screen. When `SoftTargetMatchLocked`
is `1` or `2`, a target that you chose is picked when you can interact
with it now.
The NPC whose window is open (gossip, vendor, loot and so on) is not
picked, unless `SoftTargetWithLocked` is `2`.

**Unit tokens.**

- `"softinteract"` is the object that soft interact picked. It is empty
  when nothing qualifies or when soft interact is off.
- `"anyinteract"` is your target when you chose it and you can interact
  with it now, also when it is behind you. Otherwise it is
  `"softinteract"`. If `"softinteract"` is empty, `"anyinteract"` is your
  target.
- `"anyleftinteract"` is the same as `"anyinteract"`.

Both tokens can point at a game object. `UnitGUID` returns the GUID of
that object. Functions that read unit data, such as `UnitName`, return
nothing for a game object.

| cvar | default | values |
|---|---|---|
| `SoftTargetInteract` | `0` | `0` off, `1` gamepad, `2` keyboard and mouse, `3` always. Only `2` and `3` turn soft interact on. |
| `SoftTargetInteractArc` | `0` | `0`: directly in front. The object is very near, or the center line of the camera or of your character goes through it. `1`: also inside a small cone in front of the camera. `2`: anywhere on the screen. |
| `SoftTargetInteractRange` | `10` | The maximum distance in yards. A soft object farther away is removed. |
| `SoftTargetInteractRangeIsHard` | `0` | `0`: an object that you can interact with now is kept also when it is past the range. `1`: the range always applies. |

When the picked object changes,
[`PLAYER_SOFT_INTERACT_CHANGED`](#player_soft_interact_changed-event)
fires.

```
/dump UnitGUID("softinteract"), UnitGUID("anyinteract")
```

### Soft enemy and soft friend (`softenemy` / `softfriend` / `anyenemy` / `anyfriend`)

**What they pick.** Soft enemy picks a living unit that you can attack.
When you are not flagged for PvP, it does not pick a unit that is flagged
for PvP, except in a duel, in free-for-all PvP, or on a battleground. Soft
friend picks a living, friendly unit that you can assist, for example a
party member. Neither picks you or a unit that you control. The unit must
be on the screen, in line of sight (for an enemy that is not a player),
not far behind you, and inside the arc. Units farther from where you and
the camera face must be nearer: the full distance (51 yards) is allowed
only near the front. A unit in melee range, a unit in the center of the
camera, and an enemy that is in combat with you while you attack count for
more. Critters count for much less.

**PvP.** In a duel, in free-for-all PvP, or on a battleground, PvP units
count for much more. A PvP player is a player that is flagged for PvP, in
free-for-all PvP, or in a duel with you. `TargetPriorityPvp` sets which
units count for more:

- `1`: PvP players and bosses. They also count as enemies in combat with
  you.
- `2`: the same, and every other unit that is flagged for PvP.
- `3`: PvP players only.
- `0`: no unit.

**Your target.** When `SoftTargetMatchLocked` is `1` or `2`, a target
that you chose is the soft unit when it qualifies, also when another unit
is better and also when that side is off. When `SoftTargetWithLocked` is `0`, there are
no soft targets while you have a target. When you attack your target, it
is not the soft enemy, unless `SoftTargetWithLocked` is `2`.

**Unit tokens.**

- `"softenemy"` is the unit that soft enemy picked. It is empty when
  nothing qualifies or when soft enemy is off.
- `"softfriend"` is the unit that soft friend picked, in the same way.
- `"anyenemy"` is your target when you chose it and it is an enemy that
  soft enemy accepts, or when there is no soft enemy. Otherwise it is
  `"softenemy"`.
- `"anyfriend"` is the same, for `"softfriend"`.
- `"anytarget"` is your target when you chose it. With no target or a
  loose target, it is the first of `"softenemy"` and `"softfriend"` that
  exists. With no target and neither of them, it is `"softinteract"`.

Every soft and any token also takes the suffixes that `"target"` takes,
for example `"softenemytarget"`.

**Unit events.** Every unit event fires with `arg1 == "softenemy"` for the
soft enemy, the same as it does for `"target"`. The same applies to
`"softfriend"` and to a `"softinteract"` unit. This includes
`UNIT_HEALTH`, `UNIT_AURA` and `UNIT_SPELLCAST_START`. A unit that is your
target and your soft enemy fires each event two times: one time with
`"target"` and one time with `"softenemy"`. The `"any…"` tokens fire no
unit events.

| cvar | default | values |
|---|---|---|
| `SoftTargetEnemy` | `0` | `0` off, `1` gamepad, `2` keyboard and mouse, `3` always. Only `2` and `3` turn soft enemy on. |
| `SoftTargetFriend` | `0` | The same values, for soft friend. |
| `SoftTargetEnemyArc` / `SoftTargetFriendArc` | `2` | `0`: directly in front. The unit is very near, or the center line of the camera or of your character goes through it. `1`: also inside a small cone in front of the camera. `2`: anywhere on the screen. |
| `SoftTargetEnemyRange` / `SoftTargetFriendRange` | `45` | The maximum distance in yards. A soft unit farther away is removed. `0` turns that side off. |
| `SoftTargetMatchLocked` | `1` | `1` or `2`: your target is the soft target when it qualifies. `0`: the soft target is always the best candidate. |
| `SoftTargetWithLocked` | `1` | `0`: no soft targets while you have a target. `1`: they are picked also while you have a target. `2`: the same, and your attacked target can also be the soft enemy, and an NPC whose window is open can be the soft interact object. |
| `TargetPriorityCombatLock` | `1` | `1`: while you attack, an enemy that is in combat counts for more. `2`: only an enemy in combat that attacks. |
| `TargetPriorityCombatLockContextualRelaxation` | `1` | `1`: enemies in combat count for more only when one of them is in front of the camera. `0`: always. |
| `TargetPriorityPvp` | `1` | In a duel, in free-for-all PvP, or on a battleground: `1` PvP players and bosses count for more, `2` also every unit that is flagged for PvP, `3` PvP players only, `0` no unit. |

When a picked unit changes,
[`PLAYER_SOFT_ENEMY_CHANGED` or `PLAYER_SOFT_FRIEND_CHANGED`](#player_soft_enemy_changed--player_soft_friend_changed-events)
fires.

```
/dump UnitName("softenemy"), UnitName("anyenemy"), UnitName("softfriend")
```

### Loose targets and `SoftTargetForce`

Each target remembers why it was set. A target that you chose, for
example with a click, Tab or `TargetUnit`, is locked. A target that the
game set is loose:

- `SoftTargetForce` set it.
- The Interact Key, or `C_PlayerInteractionManager.InteractUnit` with
  `looseTargeting`, set it.
- Your spell landed on the soft enemy or the soft friend (see
  [Spells and attacks](#spells-and-attacks)).
- A unit attacked you while you had no target (`TargetEnemyAttacker`),
  and `TargetAutoLock` is `0`.

A loose target never replaces a locked target. A loose target is removed
when it leaves your view or your range. In combat, a loose enemy in melee
range stays. When you choose a loose target again, for example with a
click, it becomes locked.

**`SoftTargetForce`.** While you have no target or a loose target, the
soft enemy becomes your target. When the loose target before it came from
the Interact Key, the new target shows as usual. Otherwise it is hidden:

- The `"target"` token and every `"target…target"` chain name nobody.
  `UnitExists("target")` is false, and the target frame does not show.
- `PLAYER_TARGET_CHANGED` does not fire, and unit events do not fire with
  `"target"`.

When you attack, the attack moves to each new soft enemy. When your
spell lands on the hidden target and `TargetAutoEnemy` is `1`, the target
shows.

When there is no soft enemy and `SoftTargetEnemyArc` is `0`, the hidden
target is removed. The same rules apply to the soft friend with
`SoftTargetForce` `2`.

**What you see.** A loose target has the smaller, paler circle of a soft
target, not the circle of your target. It does not glow. Other nameplates
are not dimmed while your target is loose, and the nameplates of the soft
targets are never dimmed.

**`ClearTarget()`** returns `nil` when your target is a loose soft target
and you are not attacking. So Escape opens the game menu instead of
clearing that target. The target is cleared, and `SoftTargetForce` sets it
again in the next frame.

| cvar | default | values |
|---|---|---|
| `SoftTargetForce` | `1` | `1`: the soft enemy becomes your hidden target. `2`: the soft friend. `0`: off. |
| `TargetAutoLock` | `1` | `1`: a target that the game sets when a unit attacks you is locked. `0`: it is loose. |

#### `IsTargetLoose()`

Returns `true` when your target is loose. Returns `false` when your target
is locked, or when you have no target.

```
/dump IsTargetLoose(), UnitExists("target"), UnitName("softenemy")
```

#### `TargetToggle()`

Changes your target between loose and locked:

- A loose target becomes locked. The target does not change.
- A locked target is cleared.
- Then, when you have no target or a loose one, the soft enemy becomes
  your locked target. With no soft enemy, the soft friend does. With
  neither and no target, the soft interact object does.

When the soft enemy was your locked target, it becomes your target again
after the clear.

```
/run TargetToggle()
```

### Spells and attacks

**Spells.** When you cast a spell with no unit given, or at your target,
the spell goes to a soft unit. This applies to action buttons, macros,
`CastSpellByName`, the spellbook and items that you use.

- A harmful spell goes to your target when it is an enemy that soft enemy
  accepts. Otherwise it goes to `"anyenemy"`.
- A helpful spell goes to your target when it is a friendly unit that soft
  friend accepts, or yourself. Otherwise it goes to `"anyfriend"`. The soft
  friend comes before `autoSelfCast`. A helpful spell that can be cast on
  the dead, for example Raise Ally, also goes to your target when it is
  dead.
- When that side has no unit, or the spell is neither harmful nor
  helpful, the spell goes to your target. With no target, it goes to
  `"anytarget"`.
- A spell that you aim at the ground does not change.

A spell that goes to a soft unit does not change your target. The usual
range and target checks apply to that unit. A unit given by name or by
another token, for example `/cast [@focus]`, is not changed.

`IsActionInRange(slot)` checks the range to the same unit. So a heal
button shows out of range for a soft friend that is too far away, also
while your target is a hidden enemy, and a button shows a range when you
have no target.

**Melee.** `AttackTarget()`, `StartAttack()` and the abilities that start
an attack (for example Heroic Strike) attack `"anyenemy"` when no unit is
given. When the attacked unit is the soft enemy, your target does not
change. When you attack another unit, it becomes your locked target. With
no soft enemy, the attack works as before: with no enemy target, it
targets the nearest enemy.

With a ranged weapon and `autoRangedCombat` on, the attack shoots at
`"anyenemy"` while you are out of melee range, and swings at it in melee
range.

**Pets and emotes.** With no target or a loose target, a pet action with
no unit given goes to `"anytarget"`. This applies to `PetAttack()`, the
pet bar, `CastPetAction` and pet spells. Your target does not change when
the pet attacks. An emote with no name, for example `/wave`, also goes to
`"anytarget"`.

**Auto-target.** When your spell lands, and the first unit that it hits
is the soft enemy (a harmful spell) or the soft friend (a helpful spell),
that unit becomes your loose target. A hidden target becomes visible in
the same way. It never replaces a locked target.

| cvar | default | values |
|---|---|---|
| `TargetAutoEnemy` | `1` | `1`: your harmful spell on the soft enemy makes it your target. `0`: off. |
| `TargetAutoFriend` | `0` | `1`: your helpful spell on the soft friend makes it your target. `0`: off. |
| `TargetEnemyAttacker` | `1` | `1`: an enemy that attacks you, or starts a spell on you, becomes your target when you have none. `0`: off. |

```
/console SoftTargetEnemy 3
/console SoftTargetForce 0
/dump UnitExists("target"), UnitName("anyenemy")
```

### Tab targeting (`TargetNearestUseNew`)

When `TargetNearestUseNew` is `1`, Tab and the other `TargetNearest…`
functions pick from the soft-target candidates, in the same order. An
enemy that casts or channels a spell counts for more.

- With a soft enemy, an enemy search targets the soft enemy first. With a
  soft friend, a friend search targets the soft friend first.
- When your target is loose and the search accepts it, Tab locks it. The
  target does not change.
- Otherwise, each Tab goes to the best candidate that the cycle has not
  visited yet. Shift-Tab (`reverse`) goes back through the visited
  targets.
- A candidate must be on the screen, in line of sight, in range, and not
  far behind you. Critters are never picked.
- When your target is an enemy in combat with you, Tab picks only enemies
  in combat with you. When none of them is in front of the camera, or none
  is available, other enemies can be picked.
- The cycle starts again from the best candidate after 3 seconds, a 20°
  camera turn or 15 yards of movement. The visited targets are forgotten
  after 6 seconds, an 80° turn or 100 yards, and when your target is
  cleared.
- After you click a unit, Tab continues from that unit.
- When no candidate is available, your target does not change.

An attack with no target, for example `AttackTarget()`, uses the same
search.

| cvar | default | values |
|---|---|---|
| `TargetNearestUseNew` | `0` | `1`: Tab picks from the candidates. `0`: Tab cycles through the nearest units. |
| `TargetPriorityAllowAnyOnScreen` | `0` | `1`: when your target is not the best candidate, Tab can leave the combat lock. `2`: the same, and when nothing else is available, Tab can pick units out of range or behind you. `0`: off. |
| `TargetPriorityContinueFromManualTarget` | `1` | `1`: after a click, Tab continues from the clicked unit. `0`: Tab starts from the best candidate. |
| `TargetPriorityAutoTargetIgnoreWindow` | `500` | Milliseconds. A target that the game set less than this time ago is not where the cycle continues from. |
| `TargetPriorityPvpLock` | `0` | `1`: with `TargetPriorityPvp` `2`, in a duel, in free-for-all PvP or on a battleground, Tab from a PvP target picks only PvP units. `0`: off. |

```
/console TargetNearestUseNew 1
/dump UnitName("target"), IsTargetLoose()
```

### Hold-to-target

While a hold is active, the enemy in the center of the camera becomes your
target. Turn the camera to move the target from enemy to enemy. During
the hold, the candidates are scored for a narrow line from the camera, up
to 100 yards.

- **Tab.** When `TargetNearestUseNew` is `1`, hold the **Target Nearest
  Enemy** key (Tab) for 300 ms to start a hold. Release the key to end
  it.
- **Target Scan Enemy (Hold).** This key binding, in the Targeting
  section, starts a hold at once and ends it when you release the key.
- A hold also ends when you choose a target, for example with a click,
  or when your target is cleared.
- When a new hold starts less than 1 second after the last one, it
  continues from your target.

#### `TargetPriorityHighlightStart([useStartDelay])`

Starts a hold. With `useStartDelay` `true`, the hold starts
`TargetPriorityHoldHighlightDelay` milliseconds later. When that cvar is
`0` or less, no hold starts.

#### `TargetPriorityHighlightEnd()`

Ends the hold.

| cvar | default | values |
|---|---|---|
| `TargetPriorityHoldHighlightDelay` | `300` | Milliseconds from `TargetPriorityHighlightStart(true)` until the hold starts. |
| `TargetPriorityHighlightHistoryMs` | `1000` | Milliseconds after a hold during which the next hold continues from your target. |
| `TargetPriorityCombatLockHighlight` | `0` | `1`: during a hold, when your target is an enemy in combat with you, only those enemies are picked. `0`: off. |
| `TargetPriorityPvpLockHighlight` | `0` | `1`: during a hold, with `TargetPriorityPvp` `2`, a PvP target picks only PvP units. `0`: off. |

```
/run TargetPriorityHighlightStart(false)
/run TargetPriorityHighlightEnd()
```

### Soft-target visuals

The soft targets show in the world while the interface shows. Each side
follows its own `SoftTargetEnemy`, `SoftTargetFriend` or
`SoftTargetInteract` cvar.

- **Highlight.** The `"softinteract"` object glows, the same as the object
  under the cursor, while you can interact with it from where you stand.
  This applies to units, game objects and corpses.
- **Name.** A `"softenemy"`, `"softfriend"` or `"softinteract"` unit shows
  its name above its head, the same as your target, whatever the
  `UnitName*` cvars are. A unit that has a nameplate or a chat bubble
  shows its name there instead.
- **Circle.** A `"softenemy"`, `"softfriend"` or `"softinteract"` unit has a
  selection circle under it: an even ring over a filled disc, with no
  facing tip. It is smaller and paler than the circle of your target. When
  the unit is also your target, it has only the target's circle. The
  circle's texture is `Textures\UnitSelectTexture-Full`, which
  `texture:SetTexture` can also load.
- **Nameplate.** With friendly nameplates off, or with
  `nameplateShowFriendlyPlayers` or `nameplateShowFriendlyNpcs` off for
  its kind, the `"softfriend"` unit keeps its nameplate while
  `SoftTargetNameplateFriend` is `1`, and the `"softinteract"` unit while
  `SoftTargetNameplateInteract` is `1`. The other nameplate settings, for
  example for pets and totems, still apply (see
  [Which units have nameplates](#which-units-have-nameplates)).
- **Icon.** An icon shows the cursor that the mouse would show over the
  object, for example a mouth for a vendor or a hand for a chest. When the
  object is too far away, the icon is the gray form of that cursor. Each
  object has one icon only.
  - On a unit with a nameplate, the icon is on top of the nameplate.
  - On any other object, the icon is above its name. When the unit has a
    raid target icon, the soft-target icon does not show.
  - When the object is off the screen, the icon does not show.

| CVar | Default | Effect |
|---|---|---|
| `SoftTargetIconEnemy` | `0` | `1`: show an icon on `"softenemy"`. |
| `SoftTargetIconFriend` | `0` | `1`: show an icon on `"softfriend"`. |
| `SoftTargetIconInteract` | `1` | `1`: show an icon on `"softinteract"`. |
| `SoftTargetIconGameObject` | `0` | Has no effect. |
| `SoftTargetNameplateFriend` | `0` | `1`: the `"softfriend"` unit has a nameplate also when friendly nameplates are off. |
| `SoftTargetNameplateInteract` | `0` | `1`: the `"softinteract"` unit has a nameplate also when friendly nameplates are off. |
| `SoftTargetLowPriorityIcons` | `0` | `1`: also show the normal pointer on a unit that you cannot do anything with. A quest giver never gets an icon. |
| `SoftTargetNameplateSize` | `19` | The size of the icon on a nameplate. `0`: no icon on nameplates. |
| `SoftTargetWorldtextSize` | `32` | The size of the icon above a name. |
| `SoftTargetWorldtextNearScale` | `1` | When it is more than `1`: the icon above a name is this many times larger at `SoftTargetWorldtextNearDist` yards from the camera. It becomes smaller until `SoftTargetWorldtextFarDist` yards, where it has its usual size. |
| `SoftTargetWorldtextNearDist` | `4` | The distance in yards for the full `SoftTargetWorldtextNearScale`. |
| `SoftTargetWorldtextFarDist` | `40` | The distance in yards for the usual size. |

```
/console SoftTargetIconEnemy 1
```

### Soft-target tooltip

`GameTooltip` can show the tooltip of a soft target or your target, the
same tooltip that the mouse shows over it in the world. It shows only
while the mouse is not over an object in the world.

- The tooltip is for the first of these that exists and whose cvar is
  `1`: the `"softinteract"` object, your target, `"softenemy"`,
  `"softfriend"`.
- When that object changes, the tooltip shows again for the new object.
  When none exists, the tooltip hides.
- `SoftTargetTooltipDurationMs` after it shows, the tooltip fades.
- The name line has the reaction color of the unit, the same as for the
  mouseover.

`GameTooltip:GetUnit()` returns a token for a unit that only a soft
token names: `"softenemy"`, `"softfriend"` or `"softinteract"`.

| cvar | default | values |
|---|---|---|
| `SoftTargetTooltipInteract` | `0` | `1`: show the tooltip of `"softinteract"`. |
| `SoftTargetTooltipLocked` | `0` | `1`: show the tooltip of your target. |
| `SoftTargetTooltipEnemy` | `0` | `1`: show the tooltip of `"softenemy"`. |
| `SoftTargetTooltipFriend` | `0` | `1`: show the tooltip of `"softfriend"`. |
| `SoftTargetTooltipDurationMs` | `2000` | Milliseconds before the tooltip fades. `0`: it stays. |

```
/console SoftTargetTooltipEnemy 1
/dump GameTooltip:GetUnit()
```

### `C_PlayerInteractionManager.InteractUnit(unit [, exactMatch [, looseTargeting]])`

Interacts with a unit or object. The result is the same as a right-click
on it in the world. For example, it opens a vendor, loots a corpse, or
opens a mailbox.

- `unit` is a unit token, `"mouseover"` or a name. Use `"anyinteract"` for
  the object that the Interact Key uses. `"mouseover"` is the unit or
  object under the cursor, also a game object or a corpse. For other text
  that is not a unit token, the function finds the nearest unit or object
  with that name. A name that starts with the text is a match. If
  `exactMatch` is true, only the full name is a match.
- `looseTargeting` is `true` if you do not give it. When it is `true`, a
  target that you chose does not change. With no target or a
  [loose target](#loose-targets-and-softtargetforce), the object becomes a
  loose target. A `"soft…"` or `"any…"` token also fires
  [`PLAYER_SOFT_TARGET_INTERACTION`](#player_soft_target_interaction-event).
  When it is `false`, the object always becomes your target.
- `"anyleftinteract"` does nothing and returns `false`.

Returns `true` if the interaction ran, or `false` if nothing matched. The
interaction can still fail, for example if you are too far away.

This is a protected function. Only a key binding or Blizzard code can
call it. A call from addon code returns `false` and shows "Interface
action failed because of an AddOn". `/run` and `/dump` can count as addon
code.

```lua
-- In a Bindings.xml binding:
if not C_PlayerInteractionManager.InteractUnit("mouseover", false, false) then
    C_PlayerInteractionManager.InteractUnit("anyinteract")
end
```

### Bindings (`INTERACTTARGET` / `INTERACTMOUSEOVER`)

The Key Bindings window shows **Interact With Target** and **Interact
With Mouseover** in the Targeting group.

- **Interact With Target** interacts with `"anyinteract"`. This is the
  Interact Key. With soft interact off, it interacts with your target.
- **Interact With Mouseover** interacts with the unit or object under the
  cursor. If there is nothing under the cursor, it interacts with
  `"anyinteract"`.

### `PLAYER_SOFT_ENEMY_CHANGED` / `PLAYER_SOFT_FRIEND_CHANGED` events

Fires when the `"softenemy"` or the `"softfriend"` unit changes to a
different unit, or to nothing. The events have no arguments. Read the new
unit through its token.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SOFT_ENEMY_CHANGED")
f:SetScript("OnEvent", function()
    print("soft enemy:", UnitName("softenemy"))
end)
```

### `PLAYER_SOFT_INTERACT_CHANGED` event

Fires when the `"softinteract"` object changes to a different object, or
to nothing, and when you become able or unable to interact with it from
where you stand. In the second case, both arguments are the same GUID. It
fires before `PLAYER_SOFT_ENEMY_CHANGED` and `PLAYER_SOFT_FRIEND_CHANGED`.

- `arg1` is the GUID of the previous object, or `nil`.
- `arg2` is the GUID of the new object, or `nil`.

```lua
local f = CreateFrame("Frame")
f:RegisterEvent("PLAYER_SOFT_INTERACT_CHANGED")
f:SetScript("OnEvent", function(self, event, oldGUID, newGUID)
    if newGUID then
        print("soft interact:", newGUID)
    end
end)
```

### `PLAYER_SOFT_TARGET_INTERACTION` event

Fires when
[`C_PlayerInteractionManager.InteractUnit`](#c_playerinteractionmanagerinteractunitunit--exactmatch--loosetargeting)
uses a `"soft…"` or `"any…"` token, for example when you press the
Interact Key. It has no arguments.

---

## Sound

Every sound the game plays comes from one table of sound entries. Each
entry has an id, its **SoundKitID**, and one or more audio files. The
ids match the modern client's `SOUNDKIT` values, so `8959` is the raid
warning in both. [`MuteSoundFile`](#mutesoundfilefile--unmutesoundfilefile)
takes a sound's file path, and
[`C_Sound.GetRecentSoundFiles`](#c_soundgetrecentsoundfiles) shows the
path of a sound you just heard. The
[`SOUNDKIT_FINISHED`](#soundkit_finished-event) event can tell you when
a sound ends.

### `PlaySound(soundKitID [, channel, forceNoDuplicates, runFinishCallback])`

Plays a sound and returns `willPlay, soundHandle`.

```lua
local willPlay, handle = PlaySound(8959)
PlaySound("igMainMenuOpen")             -- a sound entry's name also works
PlaySound(8959, "Master", nil, true)    -- SOUNDKIT_FINISHED when it ends
```

An entry with several files plays one of them, picked the way the game
picks for its own sounds.

It returns nothing when the sound can't start:

- the id or name names no sound
- sound is turned off in the sound options, or the channel's sounds
  are (for example, sound effects for `"SFX"`)
- `forceNoDuplicates` is `true` and the same sound is already playing
- its file is muted with `MuteSoundFile`

| Argument | Meaning |
|---|---|
| `channel` | Which volume slider applies: `"SFX"` (the default), `"Music"`, `"Ambience"` or `"Master"` (the master volume only). `"Dialog"` and any other value play as `"SFX"`. |
| `forceNoDuplicates` | Pass `true` to not start the sound while it is already playing. Without it, a second copy plays over the first. |
| `runFinishCallback` | Pass `true` to get [`SOUNDKIT_FINISHED`](#soundkit_finished-event) when this sound ends. |

### `SOUNDKIT`

A table of the modern client's sound kit names and their SoundKitIDs.
`SOUNDKIT_ALLOW_DUPLICATES` is `false`.

```lua
PlaySound(SOUNDKIT.IG_MAINMENU_OPTION_CHECKBOX_ON)
```

Some ids name sounds that do not exist here. `PlaySound` returns nothing for
them.

### `C_Sound.PlaySound(soundKitID [, channel, forceNoDuplicates, runFinishCallback])`

The same as [`PlaySound`](#playsoundsoundkitid-channel-forcenoduplicates-runfinishcallback).

### `C_Sound.PlaySoundWithOptions(params)`

Plays a sound with its options in a table, and returns
`success, soundHandle`, or nothing when the sound can't start. The sound
plays on the `"SFX"` channel.

```lua
local ok, handle = C_Sound.PlaySoundWithOptions({
    soundKitID = 8959,
    volumeOverride = 0.4,
    runFinishCallback = true,
})
```

| Field | Meaning |
|---|---|
| `soundKitID` | The sound to play. |
| `volumeOverride` | Scales the sound's volume: `1` leaves it alone, `0` is silent. Leave it out for the sound's own volume. |
| `runFinishCallback` | Pass `true` to get [`SOUNDKIT_FINISHED`](#soundkit_finished-event) when this sound ends. |
| `forceNoDuplicates` | Pass `true` to not start the sound while it is already playing. |
| `uiSoundSubType` | Accepted and ignored. |
| `overridePriority` | Accepted and ignored. |

### `C_Sound.IsPlaying(soundHandle)`

Returns `true` while the sound for a handle is playing.

```lua
local _, handle = PlaySound(8959)
C_Sound.IsPlaying(handle)   -- true until the sound ends
```

A handle names one sound for the whole session, so an old handle never
reports a different sound.

### `C_Sound.GetSoundScaledVolume(soundHandle)`

Returns the volume a sound is playing at, from `0` to `1`: its own
volume after `volumeOverride` and your volume settings. Returns `0`
once the sound has ended.

```lua
local _, handle = C_Sound.PlaySoundWithOptions({ soundKitID = 8959, volumeOverride = 0.4 })
C_Sound.GetSoundScaledVolume(handle)
```

### `C_Sound.PlayItemSound(soundType, item)`

Plays the noise an item makes when you handle it, without doing the
action.

```lua
C_Sound.PlayItemSound(Enum.ItemSoundType.Pickup, { bagID = 0, slotIndex = 1 })
C_Sound.PlayItemSound(Enum.ItemSoundType.Drop, 19019)
```

`soundType` is an `Enum.ItemSoundType` value:

| Value | Field |
|---|---|
| 0 | `Pickup` |
| 1 | `Drop` |
| 2 | `Use` |
| 3 | `Close` |

`item` is an item location (`{ bagID = B, slotIndex = S }` or
`{ equipmentSlotIndex = N }`), or any item argument the `C_Item` `ByID`
functions take: an itemID, an item link, the name of a cached item, or
an item GUID.

The sound comes from the item's appearance, so items that look alike
sound alike. With the game's own data only `Pickup` and `Drop` have
sounds; `Use` and `Close` play nothing unless the realm's data adds
them. Nothing plays, and nothing is raised, for an item that can't be
found.

### `C_Sound.PlayVocalErrorSound(vocalErrorSoundID)`

Plays your character's spoken complaint for an error ("my bags are
full", "I have no ammo") in the voice of their race and sex.

```lua
C_Sound.PlayVocalErrorSound(Enum.Vocalerrorsounds.Inventoryfull)
C_Sound.PlayVocalErrorSound(Enum.Vocalerrorsounds.Outofammo)
```

`Enum.Vocalerrorsounds` holds all 68 values, from `Inventoryfull` (0)
to `ExhaustedObsolete` (67). Like the game's own error speech, it plays
nothing while the error speech sound option is off, or while your
character is already saying one. Some combinations have no recording
and play nothing.

### `MuteSoundFile(file)` / `UnmuteSoundFile(file)`

Stops a sound file from playing, and lets it play again.

```lua
MuteSoundFile("Sound\\Interface\\RaidWarning.wav")
PlaySound(8959)      -- false: silent
UnmuteSoundFile("Sound\\Interface\\RaidWarning.wav")
PlaySound(8959)      -- true: plays again
```

`file` is the path of the audio file. Upper and lower case don't
matter, and `/` works in place of `\\`. A mute applies to the file, so
it covers every sound that uses it, whoever plays it.

`MuteSoundFile` returns `true` when the path is now muted.
`UnmuteSoundFile` returns `true` when the path had been muted.

Mutes last until you log out or reload. To keep them, save your list
and apply it again on login.

### `C_Sound.GetRecentSoundFiles()`

Returns the files that played most recently, newest first. Use it to
find the path of a sound you just heard.

```lua
local recent = C_Sound.GetRecentSoundFiles()
-- recent[1] = { file = "Sound\\Interface\\RaidWarning.wav",
--               time = 96036833, muted = false }
```

| Field | Meaning |
|---|---|
| `file` | The path of the audio file. Pass it to `MuteSoundFile`. |
| `time` | When it played, in milliseconds on `GetTime()`'s clock: `GetTime() * 1000 - time` is how long ago. |
| `muted` | `true` when the file is muted. |

The list holds the last 64 different files. A file that plays again
moves to the front instead of taking a second place, so a repeating
footstep can't push the rest out. Muted files stay in the list, marked
`muted = true`, so you can still find one to unmute. The list covers
every sound the game plays, not only the ones you start.

---

## Spell

The `C_Spell` calls that take a `spellIdentifier` accept a spell ID, a
spell name, `"name(subtext)"`, or a spell link. Any other type of argument,
`nil` included, raises the call's usage error, for example
`bad argument #1 to 'GetSpellInfo' (Usage: local spellInfo = C_Spell.GetSpellInfo(spellIdentifier))`.
An identifier that names no spell is not an error: the call returns `nil`
(or `false`).

### `IsPlayerSpell(spellID)`

Returns `true` iff the player has learned `spellID` from any source:
trained class abilities, racials, talent passives, profession recipes
(including those learned from vendors or discovered via trade-skill
crit), or any other path that triggers `SMSG_LEARNED_SPELL` on the
server.

```lua
IsPlayerSpell(133)                  -- Fireball — true if mage
IsPlayerSpell(2657)                 -- Smelt Copper — true if miner
IsPlayerSpell(20580)                -- Forsaken racial — true if undead
IsPlayerSpell(99999)                -- unknown ID — false
```

Broader than `IsSpellKnown`, which checks only the spells the spellbook
shows and so misses profession recipes.

### `C_Spell.DoesSpellExist(spellIdentifier)`

Returns `true` if `spellIdentifier` names a spell the client has data
for, else `false`. `spellIdentifier` is a spell ID, name,
`"name(subtext)"`, or spell link.

```lua
C_Spell.DoesSpellExist(133)             -- true (Fireball)
C_Spell.DoesSpellExist(999999)          -- false
C_Spell.DoesSpellExist("Fireball")      -- true only if Fireball is in your spellbook
```

A name only resolves when the spell is in your (or your pet's)
spellbook, so `false` for a name can just mean you don't know it.

### `C_Spell.CancelSpellByID(spellID)`

Cancels your aura from `spellID`, the same as right-clicking its buff
icon. Returns nothing.

```lua
C_Spell.CancelSpellByID(1126)   -- Mark of the Wild
C_Spell.CancelSpellByID(2383)   -- Find Herbs
```

Does nothing when you don't have the aura or can't cancel it. You can
cancel a helpful aura or a channelled spell; harmful auras can't be
cancelled. Dismissing a mount or companion pet this way works like
clicking its buff.

### `C_Spell.GetSpellInfo(spellIdentifier)`

Returns a table describing a spell, or `nil` if the identifier resolves
to no spell. `spellIdentifier` is a spell ID, name, `name(subtext)`, or
spell link (same forms as `C_Spell.GetSpellTexture`, below) — a localized
name resolves only when the spell is in your (or your pet's) spellbook.

```lua
local info = C_Spell.GetSpellInfo(133)      -- Fireball
-- info.name           = "Fireball"
-- info.iconID         = "Interface\\Icons\\Spell_Fire_FlameBolt"
-- info.originalIconID = "Interface\\Icons\\Spell_Fire_FlameBolt"
-- info.castTime       = 3500   -- ms, your haste included (0 for instant spells)
-- info.minRange       = 0
-- info.maxRange       = 35
-- info.spellID        = 133
-- info.rank           = "Rank 1"
-- info.powerType      = 0      -- 0 = mana, 1 = rage, 3 = energy, -2 = health, …
-- info.isFunnel       = false
```

| Field | Type | Description |
|-------|------|-------------|
| `name` | string | Localized spell name |
| `iconID` | string | Icon texture path — feed to `texture:SetTexture`. Attack, Auto Shot and Shoot show your weapon, as in [`C_Spell.GetSpellTexture`](#c_spellgetspelltexturespellidentifier) |
| `originalIconID` | string | Same path as `iconID` |
| `castTime` | number | Your cast time in milliseconds, with talents and haste; `0` for instant and passive spells |
| `minRange` | number | Your minimum range in yards, `0` if not applicable |
| `maxRange` | number | Your maximum range in yards, with talents; `0` for melee-range spells |
| `spellID` | number | The resolved spell ID |
| `rank` | string | Rank text (`"Rank N"`), or `""` |
| `powerType` | number | Power type the spell is cast from (`0` = mana, `1` = rage, `3` = energy, `-2` = health, …) |
| `isFunnel` | boolean | True for health-funnel spells |

`castTime`, `minRange` and `maxRange` are the values the spellbook
tooltip shows. Before you are in the world, `minRange` and `maxRange`
are `0`.

`iconID` / `originalIconID` are texture **path strings**, and the two are
always the same. `rank`, `powerType` and `isFunnel` are WrathClassicAPI
additions. For the cost, use
[`C_Spell.GetSpellPowerCost`](#c_spellgetspellpowercostspellidentifier).
The data is always available at once; there is no server query.

### `C_Spell.GetSpellName(spellIdentifier)`

Returns the localized spell name, or `nil` if the identifier resolves to no
spell. `spellIdentifier` takes the same forms as `GetSpellInfo` (spell ID,
name, `name(subtext)`, or link).

```lua
C_Spell.GetSpellName(133)   -- "Fireball"
```

### `C_Spell.GetSpellSubtext(spellIdentifier)`

Returns the spell's subtext line — the rank text for ranked spells, an empty
string for spells with none — or `nil` if the identifier resolves to no spell.
Same `spellIdentifier` forms as `GetSpellInfo`. Always available immediately
(no deferred-load `nil`).

```lua
C_Spell.GetSpellSubtext(133)         -- "Rank 1"
C_Spell.GetSpellSubtext("Fireball")  -- subtext of the highest rank you know
C_Spell.GetSpellSubtext(12051)       -- "" (Evocation has no rank)
```

### `C_Spell.GetSpellDescription(spellIdentifier)`

Returns the spell's description — the same text the spell tooltip shows, with
all substitution tokens (damage values, durations, percentages, conditionals)
expanded to their final numbers. Empty string for spells with no description;
`nil` if the identifier resolves to no spell. Same `spellIdentifier` forms as
`GetSpellInfo`. Always available immediately (no deferred-load `nil`).

```lua
C_Spell.GetSpellDescription(133)
-- "Hurls a fiery ball that causes 16 to 25 Fire damage and an additional
--  2 Fire damage over 4 sec."
```

### `C_Spell.GetSpellLink(spellIdentifier[, glyphID])`

Returns the spell hyperlink `|cff71d5ff|Hspell:<id>|h[<name>]|h|r`, or `nil` if
the identifier resolves to no spell. Same `spellIdentifier` forms as
`GetSpellInfo`. The result is a clickable chat link. `glyphID` is accepted and
changes nothing.

```lua
C_Spell.GetSpellLink(133)   -- "|cff71d5ff|Hspell:133|h[Fireball]|h|r"
```

### `C_Spell.GetSpellTexture(spellIdentifier)`

Returns `iconID, originalIconID` — the icon texture path for a spell,
twice (the two are always the same) — or `nil` if the identifier
resolves to no spell (or the spell has no icon). `spellIdentifier` is a
spell ID, name, `name(subtext)`, or spell link:

```lua
C_Spell.GetSpellTexture(133)                 -- by ID → "Interface\\Icons\\Spell_Fire_FlameBolt"
C_Spell.GetSpellTexture("Fireball")          -- by name (highest rank you know)
C_Spell.GetSpellTexture("Fireball(Rank 4)")  -- by name + rank subtext
C_Spell.GetSpellTexture(GetSpellLink(133))   -- by link
```

The result is a texture path string, ready to hand straight to
`texture:SetTexture(...)`.

Some spells show your weapon, as in the spellbook:

- **Attack** shows the icon of your main-hand weapon, or of your
  shapeshift form's attack. With nothing in your main hand, or while you
  are disarmed, it shows `Interface\Buttons\Spell-Reset`.
- **Auto Shot** and **Shoot** show the icon of your bow, gun, crossbow or
  wand. With a thrown weapon, no ranged weapon, or while your ranged
  weapon is disarmed, they show their own icon.

`C_Spell.GetSpellInfo` uses the same icon for `iconID` and
`originalIconID`.

A **numeric** identifier resolves any spell in the client's `Spell.dbc`,
whether or not you know it. A **name** resolves only when the spell is in
your (or your pet's) spellbook — with no subtext it picks the highest
rank you know; a `(Rank N)` subtext pins that exact rank. The icon is
always available at once; it never returns a placeholder while loading.

### `C_Spell.GetSpellPowerCost(spellIdentifier)`

Returns an array of the spell's power costs (one entry per power type), or
`nil` if the identifier resolves to no spell or the spell costs nothing.
Before you are in the world it returns `nil`. Same `spellIdentifier` forms as
`GetSpellInfo`.

```lua
if C_Spell.GetSpellPowerCost(spellID) then
    -- the spell has a cost
end
```

```lua
local costs = C_Spell.GetSpellPowerCost(133)   -- Fireball
-- costs[1] = {
--   type            = 0,        -- Enum.PowerType (0 = mana, 1 = rage, 3 = energy, …)
--   name            = "MANA",
--   cost            = 662,      -- resolved for the local player
--   minCost         = 662,
--   costPercent     = 19,       -- % of base mana (0 for flat-cost spells)
--   costPerSec      = 0,        -- per-second cost (channels)
--   requiredAuraID  = 0,
--   hasRequiredAura = false,
-- }
```

The `cost` is your cost: base cost, the percentage of base mana, and talent
and aura modifiers — the number the spell tooltip shows. `costPerSec`
carries the per-second cost of mana-channel spells. A spell has a single
power type, so the array holds one entry; `minCost` equals `cost`,
`requiredAuraID` is always `0` and `hasRequiredAura` always `false`.

### `C_Spell.IsSpellHarmful(spellIdentifier)` / `IsSpellHelpful(spellIdentifier)`

`IsSpellHarmful` returns true when the spell is cast at enemies;
`IsSpellHelpful` returns true when it's cast at allies. Same
`spellIdentifier` forms as `GetSpellInfo`; false for an identifier that
resolves to no spell.

```lua
C_Spell.IsSpellHarmful(133)    -- Fireball → true
C_Spell.IsSpellHelpful(133)    -- → false
C_Spell.IsSpellHelpful(1459)   -- Arcane Intellect → true
```

Unlike the spellbook-slot `IsHarmfulSpell` / `IsHelpfulSpell` globals,
these classify **any** spellID, whether or not you know the spell. The
two aren't strict inverses: utility and geometry-targeted spells (totem
placement, teleports, script effects) can return false for both.

### `C_Spell.IsSelfBuff(spellID)`

Returns true if every aura the spell applies goes on the caster alone:
the spell applies at least one aura, and each of its auras targets the
caster and has no area. The spell's other effects don't count. `false`
for an ID that names no spell. Takes a spell ID only; any other argument
raises the usage error.

```lua
C_Spell.IsSelfBuff(168)     -- Frost Armor → true
C_Spell.IsSelfBuff(1459)    -- Arcane Intellect → false (castable on others)
C_Spell.IsSelfBuff(6673)    -- Battle Shout → false (affects the party)
```

### `CanDualWield()`

Returns true if the player can equip a weapon in the off hand. Tracks the
ability live: learning any dual-wield-granting spell (the trained passive, or
the shaman Enhancement talent) turns it on, and unlearning it — talent reset,
spec switch — turns it off.

```lua
CanDualWield()   -- true on a rogue; false on a mage
```

### `GetSpellBaseCooldown(spell)`

Returns `cooldownMS, gcdMS`: the spell's cooldown and global cooldown in
milliseconds, before talents, items and haste change them. Both are `0`
for a spell with no cooldown. Returns nothing for a spell that does not
exist.

`spell` is one of:

- a spell ID;
- a spellbook slot and book type, as `slot, "spell"` or `slot, "pet"`.
  An invalid slot raises an error;
- a spell name or spell link. A name finds only spells in your or your
  pet's spellbook.

```lua
GetSpellBaseCooldown(1953)   -- 15000, 1500   (Blink)
GetSpellBaseCooldown(871)    -- 300000, 0     (Shield Wall)
GetSpellBaseCooldown(133)    -- 0, 1500       (Fireball)
```

### `C_Spell.GetSpellCooldown(spellIdentifier)` / `GetSpellCooldownDuration(spellIdentifier [, ignoreGCD])`

`C_Spell.GetSpellCooldown` returns a `SpellCooldownInfo` table for the
spell's current cooldown. `C_Spell.GetSpellCooldownDuration` returns the
same cooldown as a [duration object](#duration). Both return nothing for
a spell that does not exist. A spell in your pet's spellbook or on its bar
gives the pet's cooldown.

`SpellCooldownInfo`:

| Field | Value |
|---|---|
| `startTime` | when the cooldown started, in `GetTime()` seconds; `0` when no cooldown runs |
| `duration` | the cooldown's length in seconds; `0` when no cooldown runs |
| `isEnabled` | `false` while the cooldown waits to start, for example while Stealth is on |
| `isActive` | `true` when `isEnabled` is `true` and the cooldown has a start and a duration |
| `modRate` | always `1` |
| `activeCategory` | the cooldown category that set this cooldown: the spell's shared category, or `133` for the global cooldown. `nil` when the spell's own cooldown set it, and for an item |
| `timeUntilEndOfStartRecovery` | the seconds left on the cooldown; `nil` when no cooldown runs, and for an item |
| `isOnGCD` | `true` when the cooldown is the global cooldown: `activeCategory` is `133` and at most 1.5 seconds are left. `nil` when `activeCategory` is `nil` |

The duration object has zero length when the cooldown is not active.
When `ignoreGCD` is `true`, it also has zero length while `isOnGCD` is
`true`, so a button shows only real cooldowns.

```lua
local info = C_Spell.GetSpellCooldown(1953) -- Blink
if info.isActive and not info.isOnGCD then
    print(("Blink is ready in %.1f s"):format(info.startTime + info.duration - GetTime()))
end
cooldownFrame:SetCooldownDuration(C_Spell.GetSpellCooldownDuration(1953, true))
```

### Ground spells at a unit or the cursor

`CastSpellByName`, `CastSpellByID`, `UseItemByName` and `UseInventoryItem`
can put a spell or item that needs a place on the ground there at once, so
you do not click to place the circle. The target argument says where.

**At a unit.** When the target is a unit (`"player"`, `"target"`,
`"focus"`, `"party1"` and so on), the place is the ground under that unit.

- The place is the floor under the unit, also when the unit is in the air
  (up to 20 yards below it).
- When the unit is not near enough for your client to see it, the circle
  stays up for you to click.
- A spell that needs a unit, not a place, is cast at the unit as before.

**At the cursor.** `"cursor"` (any case) as the target puts the spell or item
on the ground under the mouse cursor. Any other spell or item is cast or used
with no target, as when you give no target.

- The place is the ground under the cursor, also when the cursor is
  hidden while you turn the camera with the mouse. Units and interface
  frames under the cursor do not change it.
- When there is no ground under the cursor, the cast stops with
  "You can't do that here".
- A spell that needs a unit or an item, not a place, is cancelled.
- When `spellClampingEnable` is `1` (the default), a place beyond the
  spell's maximum range moves back onto the ground within range. A place
  nearer than the spell's minimum range moves out to it, but only when the
  place is at least `spellClampingMinRange` yards away (1.75 yards when the
  CVar is `0`, the default).

When a circle is already up, a call with a unit or the cursor as the target
cancels it first, so the new spell or item goes to its place, even when it is
the spell that was waiting.

Macros and secure buttons get the same result with the `@unit` and
`@cursor` targets, because they call these functions. `UseAction` does not
place a ground spell, so action buttons still show the circle.

```lua
/cast [@player] Death and Decay
/cast [@focus] Blizzard
/cast [@cursor] Blizzard
/use [@cursor] Saronite Bomb
```

---

## Status Bar

### `StatusBar` fill methods

| Method | Description |
|---|---|
| `SetReverseFill(isReverseFill)` / `GetReverseFill()` | Fills the bar from the right, or from the top when it is vertical. The same setting as the fill style: `SetReverseFill(true)` sets `Reverse` and `SetReverseFill(false)` sets `Standard`; `GetReverseFill()` is `true` while the style is `Reverse`. Default `false`. |
| `SetFillStyle(fillStyle)` / `GetFillStyle()` | How the bar fills as its value grows: an `Enum.StatusBarFillStyle` value, or its name (`"Standard"`, `"StandardNoRangeFill"`, `"Center"`, `"Reverse"`; any case). Default `Standard`. |
| `SetColorFill(r, g, b [, a])` | Fills the bar texture with a solid colour. A bar with no texture gets one. |
| `SetStatusBarDesaturation(desaturation)` / `GetStatusBarDesaturation()` | How much colour the bar texture loses, from `0` (full colour) to `1` (grey): [`SetDesaturation`](#texturesetdesaturationamount--texturegetdesaturation) on the bar texture. A new bar image starts with full colour. |
| `SetStatusBarDesaturated(desaturated)` / `IsStatusBarDesaturated()` | Sets the desaturation to `1` or `0`. `IsStatusBarDesaturated` returns `true` while it is more than `0`. |
| `SetRotatesTexture(rotates)` | Draws the bar texture turned a quarter. A bar with no texture keeps the setting. |

A bar with no texture ignores the desaturation setters, and its getters
return `0` and `false`.

`Enum.StatusBarFillStyle`:

| Name | Value | Fill |
|---|---|---|
| `Standard` | `0` | From the left, or from the bottom when vertical. |
| `StandardNoRangeFill` | `1` | As `Standard`, but a bar whose minimum equals its maximum shows full, unless both are `0`. |
| `Center` | `2` | From the middle out to both ends. |
| `Reverse` | `3` | As `SetReverseFill(true)`. |

The bar texture is stretched over the filled part, and hidden while the
bar is empty.

```lua
local bar = CreateFrame("StatusBar", nil, UIParent)
bar:SetSize(200, 16)
bar:SetPoint("CENTER")
bar:SetColorFill(0.8, 0.1, 0.1)
bar:SetFillStyle(Enum.StatusBarFillStyle.Center)
bar:SetMinMaxValues(0, 100)
bar:SetValue(40)
```

XML attributes: `reverseFill` and `fillStyle` (one of the names above).
When an element has both, `fillStyle` wins.

```xml
<StatusBar name="MyBar" reverseFill="true" minValue="0" maxValue="100">
    <BarTexture file="Interface\TargetingFrame\UI-StatusBar"/>
</StatusBar>
```

### `StatusBar` easing

`SetValue` and `SetMinMaxValues` take an optional `interpolation`, an
`Enum.StatusBarInterpolation`. With `ExponentialEaseOut` the fill slides
to its new place over a few tenths of a second instead of jumping there.

| Method | Description |
|---|---|
| `SetValue(value [, interpolation])` | Sets the value. With `ExponentialEaseOut`, the fill eases from where it is shown now. `GetValue` returns the new value at once, and `OnValueChanged` runs once, with it. |
| `SetMinMaxValues(min, max [, interpolation])` | Sets the range. With `ExponentialEaseOut`, the fill keeps the part of the bar it shows, then eases to its place in the new range. |
| `GetInterpolatedValue()` | Returns the value the fill shows now: while easing, a value between the old one and the new one. |
| `IsInterpolating()` | Returns `true` while the fill eases. |
| `SetToTargetValue()` | Ends the ease and shows the value at once. |

`Enum.StatusBarInterpolation`: `Immediate` (`0`, the default) and
`ExponentialEaseOut` (`1`). Any other value, except `nil`, raises the
usage error. A `SetValue` or `SetMinMaxValues` without `ExponentialEaseOut`
ends an ease. A hidden bar holds its ease until it is shown again.

```lua
bar:SetValue(UnitHealth("target"), Enum.StatusBarInterpolation.ExponentialEaseOut)
```

### `StatusBar` timer

| Method | Description |
|---|---|
| `SetTimerDuration(duration [, interpolation [, direction]])` | Makes the bar fill by itself from a duration object, on each frame. |
| `GetTimerDuration()` | Returns a new duration object for the bar's timer, or `nil` when the bar has no timer. |

`direction` is an `Enum.StatusBarTimerDirection`: `ElapsedTime` (`0`, the
default) fills the bar as the time goes, and `RemainingTime` (`1`) empties
it. After the end, the bar stays full or empty and keeps its timer. With
the `interpolation` `Enum.StatusBarInterpolation.ExponentialEaseOut`, the
fill eases from where it is shown now to the timer's place, then follows
the timer.

The bar keeps the duration object you give it, not a copy. A change you
make to the object later shows on the next frame. The object that
`GetTimerDuration` returns is the same span: a change to it also changes
the bar.

While the timer runs, `GetValue` and `GetMinMaxValues` return `0`, and
`OnValueChanged` does not run. `SetValue` does not stop the timer.
`SetMinMaxValues` stops it. A hidden bar does not move; it shows the
correct fill on the first frame it is shown again.

```lua
local d = UnitCastingDuration("player")
if d then
    castBar:SetTimerDuration(d)
end
```

---

## String Util

### `C_StringUtil.CreateNumericRuleFormatter()`

Returns a `NumericRuleFormatter`, which turns numbers into text by rules
for ranges of values. Each rule is a breakpoint, and
`formatter:FormatNumber(value)` uses the breakpoint with the largest
`threshold` that is equal to or less than `value`.

```lua
local f = C_StringUtil.CreateNumericRuleFormatter()
local Up, Down = Enum.NumericRuleFormatRounding.Up, Enum.NumericRuleFormatRounding.Down
f:SetBreakpoints({
    { threshold = 0, format = "%d", step = 1, rounding = Up },
    { threshold = 60, format = "%d:%02d", components = {
        { div = 60, step = 1, rounding = Down },  -- minutes
        { mod = 60, step = 1, rounding = Down },  -- seconds
    } },
})
f:FormatNumber(4.2)  -- "5"
f:FormatNumber(125)  -- "2:05"
f:FormatNumber(-3)   -- "-3": below every threshold
```

A breakpoint is a table:

| Field | Description |
|---|---|
| `threshold` | Required. The smallest value that the breakpoint applies to. |
| `format` | Required. A format, with one specifier, or one for each component. See the notes on the format below. |
| `step` | Rounds the value to a multiple of this first. `0` or less rounds nothing. |
| `rounding` | How `step` rounds: an `Enum.NumericRuleFormatRounding`. Default `Nearest`. |
| `min` / `max` | Then raise a smaller value to `min`, and lower a larger one to `max`. |
| `components` | A list of components. Each one makes one format argument from the value. Without components, the value is the one argument. |

A component is a table of `div` (divide by this), then `mod` (take the
remainder of a division by this, with the sign of the value: `-65` with
`mod = 60` gives `-5`), then `step` and `rounding`, as above. Each field is
optional. A `div` or `mod` of `0` or less does nothing. Each component starts
from the value after the `step`, `min` and `max` of its breakpoint.

Each number field must be a finite number. `rounding` cuts a fraction to a
whole number, so `1.7` is `Up`.

`Enum.NumericRuleFormatRounding`:

| Name | Value | Description |
|---|---|---|
| `Nearest` | `0` | To the nearest multiple. A positive value halfway between two multiples goes up: `2.5` gives `3`. A negative value goes to the multiple nearer to zero: `-2.5` and `-2.6` give `-2`. |
| `Up` | `1` | To the next larger multiple. |
| `Down` | `2` | To the next multiple nearer to zero: `2.5` gives `2`, and `-2.5` gives `-2`. |

The formatter selects the breakpoint before it rounds: with breakpoints at
`0` (`step = 1`, `Up`) and at `60`, `59.5` uses the first one and gives
`"60"`.

Notes on the format:

- It takes `%d`, `%i`, `%o`, `%u`, `%x`, `%X`, `%c`, `%e`, `%E`, `%f`, `%g`,
  `%G`, `%s` and `%%`. `%t`, `%F` and `%T` are the same as `%f`. Any other
  option is an error.
- `%1$` to `%9$` select a value by its position, for example `"%2$d %1$d"`.
- `%d` cuts a fraction: `4.7` gives `"4"`. `%s` writes a number as
  `tostring` does. Color codes such as `"|cffff3333%d|r"` pass through.
- The text stops at 1023 characters, and at a zero byte from `%c`.

| Method | Description |
|---|---|
| `AddBreakpoint(breakpoint)` | Adds a breakpoint, after every breakpoint with the same or a larger threshold. |
| `SetBreakpoints(breakpoints)` | Replaces every breakpoint with the list, sorted from the largest threshold to the smallest. If any entry is wrong, none change. With more than 32 breakpoints, the order of equal thresholds is not known. |
| `GetBreakpoints()` | Returns new tables for the breakpoints, largest threshold first. `step` and `rounding` are `0` when not set, and `components` is an empty table. `min` and `max` are there only when set. |
| `ClearBreakpoints()` | Removes every breakpoint. |
| `Copy()` | Returns a new formatter with the same breakpoints. |
| `FormatNumber(value)` | Returns the text for `value`, which must be a finite number. Below every threshold, `value` is written as `tostring` writes it. |

A wrong breakpoint field raises an error that names the field, such as
`Current Field: [components,div]`. A format that asks for more values than
the breakpoint gives, or has an option that is not in the list, raises an
error that starts `NumericFormatter:FormatNumber(): `.
`tostring(formatter)` gives `"NumericRuleFormatter: <address>"`, and
`getmetatable(formatter)` is `false`. You can store your own values on a
formatter, except under its method names, which are read-only. `Copy` does
not copy them. Two values of the same formatter are equal (`==`).
`Cooldown:SetCountdownFormatter` takes a formatter; see
[Countdown numbers](#countdown-numbers).

### `C_StringUtil.CreateAbbreviatedNumberFormatter()`

Returns an `AbbreviatedNumberFormatter`, which shortens numbers with an
abbreviation as [`AbbreviateNumbers`](#abbreviatenumbersnumber-options)
does. Its breakpoints are tables of the same five fields. A new formatter
has the default breakpoints for the client's language.

```lua
local formatter = C_StringUtil.CreateAbbreviatedNumberFormatter()
formatter:FormatNumber(1234)    -- "1.2K"
formatter:FormatNumber(12345)   -- "12K"
formatter:FormatNumber(999)     -- "999"
formatter:SetBreakpoints({
    { breakpoint = 100, abbreviation = "h", significandDivisor = 10, fractionDivisor = 10,
      abbreviationIsGlobal = false },
})
formatter:FormatNumber(1234)    -- "12.3h"
```

| Method | Description |
|---|---|
| `AddBreakpoint(breakpoint)` | Adds a breakpoint, after every breakpoint with the same or a larger `breakpoint`. |
| `SetBreakpoints(breakpoints)` | Replaces every breakpoint with the list, sorted from the largest `breakpoint` to the smallest. If any entry is wrong, none change. |
| `GetBreakpoints()` | Returns new tables for the breakpoints, largest first, with all five fields. |
| `ClearBreakpoints()` | Removes every breakpoint. |
| `ResetBreakpoints()` | Puts back the default breakpoints for the client's language. |
| `Copy()` | Returns a new formatter with the same breakpoints. |
| `FormatNumber(value)` | Returns the text for `value`, which must be a finite number, as `AbbreviateNumbers` writes it. |

`breakpoint`, `significandDivisor` and `fractionDivisor` must be more than
`0`. If one is not, `AddBreakpoint` and `SetBreakpoints` raise an error
that starts `AbbreviatedNumberFormatter:`. You can store your own values on
the formatter, as on a `NumericRuleFormatter`. Two values of the same
formatter are equal (`==`). `Cooldown:SetCountdownFormatter` takes this
formatter too.

### `C_StringUtil.CreateSecondsFormatter()`

Returns a `SecondsFormatter`, which writes a number of seconds as a
duration. In a font string, `93` shows as `"1 Minute 33 Seconds"`.

```lua
local A = Enum.SecondsFormatterAbbreviation
local formatter = C_StringUtil.CreateSecondsFormatter()
formatter:Format(93)                 -- "1 |4Minute:Minutes; 33 |4Second:Seconds;"
formatter:Format(93, A.Truncate)     -- "1 |4Min:Min; 33 |4Sec:Sec;"
formatter:Format(93, A.OneLetter)    -- "1 m 33 s"
formatter:Format(3661)               -- 1 hour 1 minute: two units by default
formatter:SetApproximationSeconds(60)
formatter:Format(30)                 -- "< 1 |4Minute:Minutes;"
```

The text comes from the global strings `D_SECONDS`, `D_MINUTES`, `D_HOURS`
and `D_DAYS`, and for the abbreviations from `SECONDS_ABBR` and
`SECOND_ONELETTER_ABBR` and the related strings. Their `|4` codes select
the singular or the plural when the text shows.

How `Format` works:

1. If `seconds` is less than the milliseconds threshold, the text is the
   number with one decimal, for example `"3.1"`. The default threshold is
   `0`, so a negative number gives text such as `"-5.0"`.
2. Otherwise the formatter rounds `seconds` up to a whole number.
3. If the result is `0`, the text is the zero text: `0` of the minimum
   interval.
4. If the result is less than the approximation seconds, the text is
   `"< "` and the count of one unit, rounded up. The unit is minutes or
   larger.
5. Otherwise the formatter writes units from the maximum interval down to
   the minimum interval, and stops after the desired unit count. It rounds
   each count down. With `CanRoundUpLastUnit`, it rounds the last count up.

With `CanRoundUpIntervals`, a count equal to the number of seconds in its
own unit changes to one more of the next unit. As a result, 60 minutes
change to 1 hour, but 1 second also changes to 1 more minute: `61` gives
`"2 Minutes"`.

| Method | Description |
|---|---|
| `Format(seconds [, abbreviation])` | Returns the text. Without `abbreviation`, the formatter uses its default abbreviation. |
| `FormatZero([abbreviation])` | Returns the zero text. |
| `FormatNumber(seconds)` | The same as `Format` with the default abbreviation. |
| `SetDefaultAbbreviation(abbreviation)` / `GetDefaultAbbreviation()` | An `Enum.SecondsFormatterAbbreviation`. The default is `None`. |
| `SetMinInterval(interval)` / `GetMinInterval()` | The smallest unit, an `Enum.SecondsFormatterInterval`. The default is `Seconds`. |
| `SetMaxInterval(interval)` / `GetMaxInterval()` | The largest unit. The default is `Days`. When the minimum interval is larger, the formatter uses the minimum interval. |
| `SetDesiredUnitCount(count)` / `GetDesiredUnitCount()` | The number of units, from `0` to `255`. The default is `2`. |
| `SetMinIntervalCurve(curve)` / `GetMinIntervalCurve()` | Gets the minimum interval from a curve. See below. |
| `SetMaxIntervalCurve(curve)` / `GetMaxIntervalCurve()` | Gets the maximum interval from a curve. |
| `SetDesiredUnitCountCurve(curve)` / `GetDesiredUnitCountCurve()` | Gets the unit count from a curve. |
| `EvaluateMinInterval(seconds)` / `EvaluateMaxInterval(seconds)` / `EvaluateDesiredUnitCount(seconds)` | Return the value that the formatter uses for `seconds`. |
| `SetApproximationSeconds(seconds)` / `GetApproximationSeconds()` | Below this number, the text is `"< "` and one unit. The default is `0`. |
| `CanApproximate(seconds)` | Returns `true` when `seconds` is more than `0` and less than the approximation seconds. |
| `SetMillisecondsThreshold(threshold)` / `GetMillisecondsThreshold()` | Below this number, the text is the number with one decimal. The default is `0`. |
| `SetCanRoundUpLastUnit(canRound)` / `CanRoundUpLastUnit()` | Rounds the last count up. The default is `false`. |
| `SetCanRoundUpIntervals(canRound)` / `CanRoundUpIntervals()` | Changes a full unit to the next unit. The default is `false`. |
| `SetConvertToLower(convert)` / `GetConvertToLower()` | Writes the unit text in lowercase. The default is `false`. |
| `SetStripIntervalWhitespace(strip)` / `GetStripIntervalWhitespace()` | An `Enum.SecondsFormatterIntervalWhitespace`. The default is `Preserve`. |
| `Reset()` | Sets all values to their defaults. |

A setter that ends in `Curve` takes a
[`LuaCurveObject`](#c_curveutilcreatecurve). The formatter keeps the curve
itself, not a copy, so a change to the curve changes the formatter. For each
duration, the formatter gets the value of the curve at the number of seconds
and cuts the fraction. An interval past `Days` changes to `Seconds`. While a
curve is set, the getter without `Curve` returns `nil`. A setter without
`Curve` removes the curve. The getter with `Curve` returns a new object of
the same curve, which is equal (`==`) to the curve that you set.

`Strip` removes the spaces in the unit text, but not on German and Russian
clients. `StripIgnoreLocale` always removes them. The spaces between units
stay.

`Enum.SecondsFormatterAbbreviation`: `None` (`0`), `Truncate` (`1`),
`OneLetter` (`2`).
`Enum.SecondsFormatterInterval`: `Seconds` (`0`), `Minutes` (`1`), `Hours`
(`2`), `Days` (`3`).
`Enum.SecondsFormatterIntervalWhitespace`: `Preserve` (`0`), `Strip`
(`1`), `StripIgnoreLocale` (`2`).

You can store your own values on the formatter, as on a
`NumericRuleFormatter`. Two values of the same formatter are equal (`==`).
`Cooldown:SetCountdownFormatter` takes this formatter too.

The functions that follow change text and write numbers as text. Each
function raises an error when an argument has the wrong type. A `text`
argument can also be a number.

### `C_StringUtil.EscapeDecimalNonPrintables(text)`

Returns `text` with each control character written as a decimal escape: a
`\` and three digits. Bytes that are not valid UTF-8 and zero bytes also
change to escapes. Tab, line feed and carriage return do not change.

```lua
C_StringUtil.EscapeDecimalNonPrintables("a\1b\200")  -- the text a\001b\200
C_StringUtil.EscapeDecimalNonPrintables("a\tb")      -- the text does not change
```

### `C_StringUtil.EscapeLuaFormatString(text)`

Returns `text` with each `%` written two times. As a result,
`string.format` writes the text without a change. The text stops at its
first zero byte.

```lua
C_StringUtil.EscapeLuaFormatString("50%")  -- "50%%"
```

### `C_StringUtil.EscapeLuaPatterns(text)`

Returns `text` with a `%` before each character that has a special meaning
in a Lua pattern: `%`, `(`, `)`, `*`, `+`, `-`, `.`, `?`, `[` and `]`. A `^`
gets a `%` only as the first character. A `$` gets a `%` only as the last
character.

```lua
C_StringUtil.EscapeLuaPatterns("1.5 (max)")  -- "1%.5 %(max%)"
```

### `C_StringUtil.EscapeQuotedCodes(text)`

Returns `text` with each `|` written two times. As a result, color codes
and links show as plain text. The text stops at its first zero byte.

```lua
C_StringUtil.EscapeQuotedCodes("|cffff0000Red|r")  -- "||cffff0000Red||r"
```

### `C_StringUtil.FloorToNearestString(number)`

Returns `number` as a whole number in text. The function cuts the fraction,
so a negative number moves toward zero.

```lua
C_StringUtil.FloorToNearestString(2.7)   -- "2"
C_StringUtil.FloorToNearestString(-1.5)  -- "-1"
```

### `C_StringUtil.RoundToNearestString(number)`

Returns `number` rounded to a whole number, in text. A number halfway
between two whole numbers moves away from zero.

```lua
C_StringUtil.RoundToNearestString(2.5)   -- "3"
C_StringUtil.RoundToNearestString(-2.5)  -- "-3"
C_StringUtil.RoundToNearestString(2.4)   -- "2"
```

### `C_StringUtil.TruncateWhenZero(number)`

Returns `number` as a whole number in text, as
[`FloorToNearestString`](#c_stringutilfloortoneareststringnumber) does.
When `number` is between `-0.000001` and `0.000001`, the result is an empty
string.

```lua
C_StringUtil.TruncateWhenZero(12.9)  -- "12"
C_StringUtil.TruncateWhenZero(0)     -- ""
C_StringUtil.TruncateWhenZero(0.5)   -- "0"
```

### `C_StringUtil.RemoveContiguousSpaces(text, maxAllowedSpaces)`

Returns `text` with each series of spaces cut to `maxAllowedSpaces` spaces.
Only the space character counts, not tabs or line feeds.
`maxAllowedSpaces` is a whole number from `0` to `4294967295`. With `0`,
the function removes all spaces.

```lua
C_StringUtil.RemoveContiguousSpaces("a    b  c", 1)  -- "a b c"
```

### `C_StringUtil.WrapString(infix[, prefix, suffix])`

Returns `prefix`, `infix` and `suffix` as one string. When `infix` is
empty, the result is an empty string, without `prefix` and `suffix`.

```lua
C_StringUtil.WrapString("12", "(", ")")  -- "(12)"
C_StringUtil.WrapString("", "(", ")")    -- ""
```

### `C_StringUtil.StripHyperlinks(text[, maintainColor, maintainBrackets, stripNewlines, maintainAtlases, maintainTextures])`

Returns `text` without links and other display codes. All options are
`false` by default.

```lua
local link = "|cff1eff00|Hitem:2589:0:0:0|h[Linen Cloth]|h|r"
C_StringUtil.StripHyperlinks(link)              -- "Linen Cloth"
C_StringUtil.StripHyperlinks(link, true, true)  -- "|cff1eff00[Linen Cloth]|r"
```

| Code | What the function does |
|---|---|
| `\|H...\|h` and the closing `\|h` of a link | Removes them. The function also removes the brackets around the text of the link, unless `maintainBrackets` is `true`. Brackets outside a link do not change. |
| `\|cAARRGGBB` and `\|r` | Removes them, unless `maintainColor` is `true`. |
| `\|A...\|a` | Removes the atlas, unless `maintainAtlases` is `true`. |
| `\|T...\|t` | Removes the texture, unless `maintainTextures` is `true`. |
| `\|W...\|w` | Removes the code and the text between. |
| `\|n` | Removes it only when `stripNewlines` is `true`. |
| `\|\|` | Does not change. |

When a code has no closing code, the function removes the rest of the
text. The text stops at its first zero byte.

### `C_StringUtil.StripTextureMarkupForLooseFiles(text)`

Returns `text` without the `|T...|t` textures that come from loose files.
A loose file is a file on the disk, for example in the folder of an addon,
and not a file in the archives of the game. Other textures and other text
do not change.

```lua
C_StringUtil.StripTextureMarkupForLooseFiles(
    "|TInterface\\Icons\\INV_Misc_QuestionMark:16|t |TInterface\\AddOns\\MyAddon\\icon:16|t")
-- "|TInterface\\Icons\\INV_Misc_QuestionMark:16|t ", when the icon of MyAddon is on the disk
```

For each texture, the function looks for the same files as
`texture:SetTexture`: `X.blp`, then `X.tga`. A texture that the game
cannot find stays in the text. When a `|T` has no closing `|t`, the text
before the `|T` appears two times in the result. The text stops at its
first zero byte.

---

## Swing Timer

Your auto-attack timers: when the next main-hand, off-hand and ranged
attack will come, and whether your current target is in range for
each. [`Enum.PlayerSwingType`](#enumplayerswingtype) names the swing
types. The matching events,
[`PLAYER_SWING`](#player_swing-event) and
[`PLAYER_SWING_RANGE_UPDATE`](#player_swing_range_update-event), are
under [Events](#events).

### `C_SwingTimer.EnableRangeCheck(swingType, enable)`

Turns [`PLAYER_SWING_RANGE_UPDATE`](#player_swing_range_update-event)
on or off for one swing type. Range checking is off for every swing
type after a `/reload`.

```lua
C_SwingTimer.EnableRangeCheck(Enum.PlayerSwingType.MainHand, true)
local inRange = C_SwingTimer.IsTargetWithinSwingRange(Enum.PlayerSwingType.MainHand)
```

After you enable a swing type, call
[`C_SwingTimer.IsTargetWithinSwingRange`](#c_swingtimeristargetwithinswingrangeswingtype)
once to read the current range. The event fires only on a later change.

### `C_SwingTimer.IsTargetWithinSwingRange(swingType)`

Returns whether your current target is in range for a swing type: an
[`Enum.PlayerSwingType`](#enumplayerswingtype) value.

Melee range is the game's own melee reach, which grows with the size
of you and your target, and is longer while you and your target are
both running. Ranged range is the range of your ranged
attack: Auto Shot for a hunter's bow, gun or crossbow, Shoot for other
classes' bows, guns and crossbows and for wands, and Throw for thrown
weapons.

Returns `nil` when no range answer is possible: no current target, a
target that can't be attacked, or no weapon equipped for that swing
type. Do not read `nil` as out of range. Auto-attacks only apply to
your current target, so no other unit can be asked about.

### `Enum.PlayerSwingType`

| Value | Field      | Meaning |
|------:|------------|---------|
| `0`   | `MainHand` | The main-hand weapon, or your fists. |
| `1`   | `OffHand`  | The off-hand weapon, while you dual wield. |
| `2`   | `Ranged`   | The ranged weapon: a bow, gun, crossbow, thrown weapon or wand. |

---

## Table Inspector

### `/tinspect [expression]`

`/tinspect` (or `/tableinspect`) opens a new table inspector window. With an
expression, the window shows the table that the expression gives:

```
/tinspect ChatTypeInfo
/tinspect PlayerFrame.healthbar
```

With no expression, or one that does not give a table, the window shows the
frame under the cursor, or `UIParent` when there is none. The rest of the
command runs as insecure code.

The window lists the fields of the table, grouped by type: child frames,
booleans, numbers, strings, tables, regions, functions and then other types.
A frame, texture or font string that the table holds is in the child frames
group. For a frame, the list also has its anchors at the top, and its child
frames and regions.

- To change a number, string or boolean, click its value, type the new value
  and press Enter. For a boolean, `1` or `true` (in any case) sets `true`,
  and any other text sets `false`.
- To inspect a table, frame or region in the list, click its value. Shift-click
  opens it in a new window.
- The arrow buttons go back and forward through the tables that the window
  showed. The button at the top left shows the frame's parent. The plus button
  opens a copy of the window.
- **Show** shows or hides the frame. **Highlight** puts a green box on the
  frame. **Dynamic Updates** reads the fields again on every frame. Editing a
  value turns it off.
- The box to the right of the check boxes shows only the lines whose key or
  value contains its text.
- Drag the title to move the window. A title that does not fit shows in full
  in a tooltip.

The `/fstack` tooltip opens the window `TableAttributeDisplay` with Ctrl. To
open it from code:

```lua
TableAttributeDisplay:InspectTable(MyAddonDB)
TableAttributeDisplay:Show()
```

### `DisplayTableInspectorWindow(table [, title [, callback]])`

Opens a new inspector window on `table` and returns the window. The title is
`title`, or `"Table Attributes"` for a table and `"Frame Attributes - "` and the
debug name for a frame. `callback` is called with no arguments each time the
window shows a table.

```lua
local window = DisplayTableInspectorWindow(MyAddonDB, "MyAddon settings")
window:SetDynamicUpdates(true)
```

The window's methods include `InspectTable(table [, title])`,
`SetDynamicUpdates(enabled)`, `NavigateBackward()`, `NavigateForward()` and
`OpenParentDisplay()`.

---

## Talent

`GetTalentInfo(tab, idx)` returns `(name, icon, tier, column,
currentRank, maxRank, ...)` but neither the talent's ID nor its spellID,
which addons need for stable identifiers in saved builds, or to chain
into the spell APIs. These two calls give them.

### `GetTalentSpellID(tabIndex, talentIndex[, isInspect, isPet, groupIndex, rank])`

Returns the spellID for the given talent at the requested rank, or
`nil` if an argument is out of range. With no `rank`, an unallocated
talent gives its rank 1 spellID.

The first 5 args mirror the engine's `GetTalentInfo` positional order
exactly. `rank` (position 6) is the WrathClassicAPI extension.

```lua
GetTalentSpellID(1, 5)                          -- player, current rank
GetTalentSpellID(1, 5, false, false, nil, 3)    -- rank 3 specifically
GetTalentSpellID(1, 5, true)                    -- inspect target (after NotifyInspect)
GetTalentSpellID(1, 5, false, true)             -- pet
GetTalentSpellID(1, 5, false, false, 2)         -- player, secondary spec group
GetTalentSpellID(1, 5, false, false, nil, 99)   -- nil (rank > 9)
```

| Arg | Default | Effect |
|---|---|---|
| `isInspect` | `false` | Query the current inspect target's tabs instead of the player's. |
| `isPet`     | `false` | Query the player pet's tabs (mutually exclusive with `isInspect`). |
| `groupIndex`| (active group) | Which dual-spec group to read `currentRank` from. Ignored when `rank` is given explicitly. |
| `rank`      | `currentRank` | Explicit rank slot. If `currentRank` is 0 (talent unallocated), the implicit path falls back to rank 1 so a tooltip preview still has a real spellID. |

Returns `nil` when the explicit `rank` exceeds the talent's maxRank
(the SpellRank slot is zero past that point).

### `GetTalentIDByIndex(tabIndex, talentIndex[, isInspect, isPet, groupIndex])`

Returns the Talent.dbc primary key for the talent at (tab, idx) in
the source selected by `isInspect` / `isPet`, or `nil` for
out-of-range input.

```lua
GetTalentIDByIndex(1, 5)         -- e.g. 1612 (the Talent.dbc row ID, player)
GetTalentIDByIndex(1, 5, true)   -- inspect target's row ID at (1, 5)
GetTalentIDByIndex(1, 5, false, true)  -- pet
```

`groupIndex` is accepted for API symmetry with `GetTalentInfo`'s
shape but doesn't affect the result — talent IDs are class-determined
and identical across dual-spec groups.

Useful as a stable identifier for talent builds in `SavedVariables`
or for build-sharing protocols — survives talent-tree reshuffles
across patches, unlike `(class, tab, tier, column)` encoding.

---

## Textures

Masks clip a texture to the shape of another image's alpha channel:
where the mask is opaque the texture shows, and where it is transparent
the texture is hidden. Outside the mask's rectangle the texture is
hidden. These are real methods (`:call`) on every Frame and Texture.

A texture takes up to 7 masks at once, and every mask is applied
together. Masks follow the mask's position and size every frame, so
moving, resizing or animating a mask moves the clip with it. Masks do
not follow `SetRotation`. A masked texture ignores `SetDesaturated` and
`SetDesaturation` while it has masks.

### `Frame:CreateMaskTexture([name[, layer[, inherits]]])`

Creates a mask and returns it. Takes the same arguments as
`Frame:CreateTexture`. The mask is a hidden Texture: give it an image
with `:SetTexture(path)`, and position it with `:SetPoint` /
`:SetAllPoints` / `:SetSize`. It is never drawn itself.

```lua
local icon = frame:CreateTexture(nil, "ARTWORK")
icon:SetAllPoints()
icon:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark")

local mask = frame:CreateMaskTexture()
mask:SetAllPoints(icon)
mask:SetTexture("Interface\\Minimap\\UI-Minimap-Background")
icon:AddMaskTexture(mask)   -- round icon
```

### `Texture:AddMaskTexture(mask)`

Clips the texture to `mask`. Call it again with other masks to add
more. Adding a mask the texture already has does nothing. `mask` can
be any Texture; one from `CreateMaskTexture` is hidden so only its
shape is used. One mask can clip many textures, including textures on
other frames.

### `Texture:RemoveMaskTexture(mask)`

Removes `mask` from the texture. A missing `mask`, or one that is not a
texture, raises the usage error, as it does for `AddMaskTexture`.

### `Texture:GetNumMaskTextures()`

Returns the number of masks added with `AddMaskTexture`.

### `Texture:GetMaskTexture(index)`

Returns the `index`-th mask (in the order they were added), or `nil`.

### `Texture:SetMask(file)`

Clips the texture to the image at `file`, stretched over the
texture's own rectangle. `SetMask("")` removes it. A missing or
non-string `file` raises the usage error.
An image that can't be loaded leaves the current mask unchanged. This
mask counts toward the 7-mask limit and applies together with any
`AddMaskTexture` masks.

```lua
icon:SetMask("Interface\\Minimap\\UI-Minimap-Background")
```

### `Texture:SetDesaturation(amount)` / `Texture:GetDesaturation()`

Removes some or all of the colour from a texture. `amount` is a number
from `0` (full colour) to `1` (grey). Values outside this range are
clamped. `GetDesaturation` returns the amount.

```lua
icon:SetDesaturation(0.5)   -- half of the colour is gone
icon:GetDesaturation()      -- 0.5
```

`SetDesaturated(true)` is the same as `SetDesaturation(1)`, and
`SetDesaturated(false)` is the same as `SetDesaturation(0)`. All of these
change the same setting, so `SetDesaturated(false)` also clears a partial
amount. `SetDesaturated()` with no argument is `SetDesaturated(false)`.
`SetDesaturated` returns `1` when the client can draw the result, else
`nil`. `IsDesaturated()` returns `true` while the amount is more than `0`.

- A new image file (`SetTexture(path)`) sets the amount back to `0`, as it
  does for `SetDesaturated`. A solid colour (`SetTexture(r, g, b)`) keeps it.
- The grey part does not take the `SetVertexColor` tint, as with
  `SetDesaturated(true)`. At `0.5`, a tinted texture is half tinted colour
  and half plain grey.
- With the `ADD` or `MOD` blend modes, the texture is grey from `0.5` and
  up, and in full colour below `0.5`.

### `Texture:SetColorTexture(colorR, colorG, colorB [, a])`

Fills the texture with one solid colour. Each value is a number from `0` to
`1`. Values outside this range are clamped. Without `a`, the colour is
opaque. Returns nothing.

```lua
local bg = frame:CreateTexture(nil, "BACKGROUND")
bg:SetAllPoints()
bg:SetColorTexture(0, 0, 0, 0.5)   -- half-transparent black
```

Each colour value can be a number or a string that holds a number. `a` must
be a number. Any other value raises
`Usage: self:SetColorTexture(color [, a])`.

### `Texture:GetTextureFilePath()`

Returns the path of the file the texture shows, the same path `GetTexture`
returns. Returns `nil` when the texture shows no file: it was never set, or
it is filled with a colour.

```lua
icon:SetTexture("Interface\\Icons\\INV_Misc_QuestionMark")
icon:GetTextureFilePath()   -- "Interface\\Icons\\INV_Misc_QuestionMark"
bg:SetColorTexture(0, 0, 0)
bg:GetTextureFilePath()     -- nil
```

### `GetTextureInfo(texture)`

Returns `assetName, assetType` and the eight texture coordinates that
`GetTexCoord` returns. `assetName` is the texture's file path and
`assetType` is `"File"`. For a texture with no file they are
`"UnknownAsset"` and `"Unknown"`. Returns nothing for an object that is not
a texture.

```lua
local name, kind, ulX, ulY = GetTextureInfo(icon)   -- path, "File", 0, 0
```

### `TextureInfoGeneratorMixin`

Makes the texture lines of the [frame stack](#fstack-showhidden-showregions-showanchors).
`FrameStackTooltip` has this mixin.

- `generator:CheckFormatTextureInfo(object)` returns `text, assets` for the
  textures under the cursor: a frame's textures, or the texture itself.
  `text` has one line per texture, `"<debug name> : File: <path>"`, followed
  by the texture coordinates when they are not the whole image. `assets`
  holds `{ assetName, assetType }` for each line. It returns nothing when no
  texture is under the cursor.
- `generator:HandleTextureCommand(assets)` copies each file path in `assets`
  to the clipboard in turn, so the last one stays there.
- `generator:SetCheckIsMouseOverRegion(false)` makes `CheckFormatTextureInfo`
  include textures that are not under the cursor.

```lua
local generator = CreateFromMixins(TextureInfoGeneratorMixin)
generator:SetCheckIsMouseOverRegion(false)
local text, assets = generator:CheckFormatTextureInfo(PlayerFrame)
generator:HandleTextureCommand(assets)
```

---

## Time

3.3.5's stock `GetTime()` returns frame-relative seconds-since-login
— useless for anything that needs wall-clock alignment (cooldown
sync, log timestamps, daily-reset countdowns). The Time suite
backports the modern Unix-epoch shape plus the modern
`C_DateAndTime.*` date-math API.

### `GetServerTime()`

Returns the current server clock as a Unix epoch (seconds since
1970-01-01 UTC). Returns `nil` before login.

```lua
GetServerTime()                       -- e.g. 1716123456
date("%H:%M:%S", GetServerTime())     -- "14:37:36"
```

Reads year/month/day/hour/minute from the engine's game-time struct
(populated by `SMSG_LOGIN_VERIFY_WORLD` / `SMSG_LOGIN_SETTIMESPEED`)
and converts via `_mkgmtime`. The wire protocol carries minute
granularity only — we interpolate seconds via `GetTickCount` deltas
between minute boundaries. **Cold-start caveat**: the first reported
minute lands at :00 (off by up to 59s); subsequent calls are accurate
within a few hundred ms once we've observed a minute rollover.

### `GetTickTime()`

Returns the elapsed time of the current frame in seconds: the same value
this frame's `OnUpdate` handlers receive as `elapsed`. `FrameDeltaLerp`
uses it to make a per-frame lerp independent of the frame rate.

```lua
local value = FrameDeltaLerp(current, target, 0.25)  -- eases toward target
```

### `C_DateAndTime.GetCurrentCalendarTime()`

Returns a `CalendarTime` table for the current server time:

```lua
C_DateAndTime.GetCurrentCalendarTime()
-- { year = 2026, month = 5, monthDay = 23, weekday = 6, day = 0, hour = 14, minute = 37 }
```

A `CalendarTime` table has these fields:

| Field      | Range  | Notes                    |
|------------|--------|--------------------------|
| `year`     | full   | For example `2026`       |
| `month`    | 1..12  | January is `1`           |
| `monthDay` | 1..31  |                          |
| `weekday`  | 1..7   | Sunday is `1`            |
| `day`      | 0      | Always `0`               |
| `hour`     | 0..23  |                          |
| `minute`   | 0..59  |                          |

Returns `nil` before login.

Every call below that takes a `CalendarTime` needs all its fields except
`day` as numbers. An argument that isn't a table raises the call's usage
error. A missing field, or one out of range, raises it with the field's
name, for example
`bad argument #3 to '?' (Current Field: [month], Usage: local newDate = C_DateAndTime.AdjustTimeByDays(date, days))`.

A `month`, `monthDay` or `weekday` of `0`, a `year` before 2000, or a
negative `hour` or `minute` means "not set". The calls below skip a field
that isn't set.

### `C_DateAndTime.GetCalendarTimeFromEpoch(epoch)`

Returns the `CalendarTime` for `epoch`, a time in **microseconds** since
1970-01-01 UTC, in your computer's time zone.

```lua
C_DateAndTime.GetCalendarTimeFromEpoch(GetServerTime() * 1000000)
```

### `C_DateAndTime.AdjustTimeByDays(t, days)` / `AdjustTimeByMinutes(t, minutes)`

Returns a new `CalendarTime` that is `days` (or `minutes`) after `t`. A
negative number goes back. Month and year changes are handled, and the
new `weekday` is correct for the new date. `AdjustTimeByDays` keeps the
`hour` and `minute`, even across a daylight-saving change. When the
`year`, `month` or `monthDay` isn't set, the date doesn't move.

```lua
local now = C_DateAndTime.GetCurrentCalendarTime()
local tomorrow = C_DateAndTime.AdjustTimeByDays(now, 1)
local fiveMinAgo = C_DateAndTime.AdjustTimeByMinutes(now, -5)
```

### `C_DateAndTime.CompareCalendarTime(lhs, rhs)`

Returns `1` when `lhs` is earlier than `rhs`, `-1` when it is later, and
`0` when they are the same.

```lua
local now = C_DateAndTime.GetCurrentCalendarTime()
C_DateAndTime.CompareCalendarTime(now, C_DateAndTime.AdjustTimeByDays(now, 1))   -- 1
```

The fields are compared in this order: `year`, `month`, `monthDay`,
`weekday`, `hour`, `minute`. A field that isn't set on either side is
skipped. Values are not corrected: `{month = 13}` is not January of the
next year.

### `C_DateAndTime.GetSecondsUntilDailyReset()`

Returns the seconds until the next daily reset, on the reset schedule
the server uses. This is the same value `GetQuestResetTime` returns.

```lua
local s = C_DateAndTime.GetSecondsUntilDailyReset()
print(string.format("Daily reset in %dh %dm", s / 3600, (s % 3600) / 60))
```

Returns `0` before the server has sent its reset time.
`C_DateAndTime.GetSecondsUntilWeeklyReset` is not available, because the
server sends no weekly reset time.

### `C_DateAndTime.GetServerTimeLocal()`

Returns the server's wall clock packed as a Unix epoch in the
client's local-timezone interpretation. Useful for
`date(format, GetServerTimeLocal())` to print server-clock strings
without timezone offsets sneaking in.

```lua
date("%H:%M:%S", GetServerTimeLocal())
-- prints server-side hour/minute regardless of client TZ
```

The trick: take the server's UTC-style components from
`GetServerTime()`, re-interpret them via `mktime` (which treats
input as local time). The resulting epoch, when fed to `date()` (a
local-time formatter), reproduces the server's wall clock.

---

## Timer

### `C_Timer.After(seconds, callback)`

Calls `callback` one time after `seconds`. Returns nothing. `callback`
gets no arguments.

```lua
C_Timer.After(0.5, function() print("half a second later") end)
C_Timer.After(0, function() print("next frame") end)
```

### `C_Timer.NewTimer(seconds, callback)`

Calls `callback` one time after `seconds`, and returns its container
(`cbObject`). `callback` gets the container as its one argument.

```lua
local timer = C_Timer.NewTimer(10, function() print("never if I cancel") end)
timer:Cancel()              -- the callback does not run
print(timer:IsCancelled())  -- true
```

### `C_Timer.NewTicker(seconds, callback[, iterations])`

Calls `callback` every `seconds`, and returns its container
(`cbObject`). `callback` gets the container as its one argument, so a
ticker can stop itself:

```lua
C_Timer.NewTicker(1, function(ticker)
  if done() then ticker:Cancel() end
end)

C_Timer.NewTicker(0.25, function() print("tick") end, 8)  -- 8 calls, 250ms apart
```

`iterations` is the number of calls. Without it, the ticker runs until
you cancel it. A value of 0 also runs until you cancel it.

The next call comes `seconds` after the last call. A long frame does
not cause extra calls to make up the lost time. A `seconds` of 0 calls
`callback` one time in each frame.

#### Rules for the three functions

- `seconds` must be a finite number.
- `callback` is a Lua function, or a container from
  [`C_FunctionContainers.CreateCallback`](#c_functioncontainerscreatecallbackfunc).
  Another value causes the usage error at argument 2.
- `iterations` must be a number from 0 to 4294967295.
- A negative `seconds` does not make a timer. It causes the error
  `After(): C_Timer.After requires a non-negative duration`. NewTimer
  and NewTicker give the same error with their names, and both use the
  text `C_Timer.NewTicker`.
- A `seconds` of more than 4294967.295 does not make a timer. It causes
  the error `After(): C_Timer.After duration is too large`. NewTimer and
  NewTicker give this error with the same names as above.
- Timers count in whole milliseconds. A timer for 0.0005 seconds is the
  same as a timer for 0. A timer for 0 runs on a later frame, never in
  the frame that made it.
- An error in `callback` goes to the error handler. The other timers
  still run.
- After a reload, no timer from before the reload runs.

#### The returned container

The container is the one that holds `callback`. If `callback` is a
container, NewTimer and NewTicker return that same container. Thus
`C_Timer.NewTimer(1, cb) == cb` is `true`. If `callback` is a function,
the container is new. The container that `callback` gets is the
returned container.

- `Cancel()` stops the timer. It also stops each other timer that holds
  the same container.
- `IsCancelled()` is `true` only after `Cancel()` or a reload. It stays
  `false` after the timer makes its last call.
- `Invoke(...)` calls the function at once, with the arguments.

### `C_FunctionContainers.CreateCallback(func)`

Returns a container for the Lua function `func`. You can give it to the
`C_Timer` functions as the callback, and cancel it later. `func` must be
a Lua function. Another value causes the error
`Usage: C_FunctionContainers.CreateCallback(func)`.

A container has these methods:

- `callback:Invoke(...)` calls `func` with the arguments. It returns no
  value. An error in `func` goes to the error handler. After `Cancel`, it
  does nothing.
- `callback:Cancel()` releases `func`. Every timer that holds the
  container stops.
- `callback:IsCancelled()` returns `true` after `Cancel`, and after a
  reload.

You can set your own fields on a container. You cannot replace a method:
`callback.Cancel = nil` causes the error
`Attempted to assign to read-only key Cancel`. Two values are equal only
when they are the same container. You cannot call a container directly.

```lua
local cb = C_FunctionContainers.CreateCallback(function() print("tick") end)
C_Timer.NewTicker(1, cb)
C_Timer.NewTicker(5, cb)
cb:Cancel()   -- stops both tickers
```

---

## Tooltip

These are methods on every `GameTooltip` (call them with `:`), like
`:SetSpellByID` and `:GetSpell`.

### `GameTooltip:HasSpell()`

Returns `true` iff the tooltip is currently displaying a spell.
Equivalent to `(self:GetSpell()) ~= nil` but cheaper.

```lua
GameTooltip:SetSpellByID(133)
GameTooltip:HasSpell()  -- true
GameTooltip:Hide()
GameTooltip:HasSpell()  -- false
```

### `GameTooltip:HasItem()`

Returns `true` iff the tooltip is currently displaying an item.
Same shape as `:HasSpell()`; reads the item-state slot.

### `GameTooltip:HasUnit()`

Returns `true` iff the tooltip is currently displaying a unit.
Reads the engine's unit-GUID slot on the tooltip frame and returns
true if either GUID half is non-zero.

### `GameTooltip:HasGameObject()`

Returns `true` if the tooltip is showing a gameobject (a chest, herb,
mining node, mailbox, and so on — from the mouseover in the world).

### `GameTooltip:GetGameObject()`

Returns `name, id, guid` for the gameobject that the tooltip shows:

- `name` — the gameobject's name, or `""` if the client has not yet
  received its data.
- `id` — the gameobject's entry (template) ID.
- `guid` — the GUID string, in the same `"0x…"` form as `UnitGUID`.

Returns nothing if the tooltip does not show a gameobject, or if the
gameobject is no longer in range.

```lua
local name, id, guid = GameTooltip:GetGameObject()
```

### `OnTooltipSetGameObject` script

A tooltip script that fires each time a tooltip is filled with a
gameobject. Use it the same way as `OnTooltipSetUnit` / `OnTooltipSetItem`:
`SetScript`, `GetScript`, `HookScript` and XML `<Scripts>` all accept it.
The handler gets `self` (the tooltip).

```lua
GameTooltip:HookScript("OnTooltipSetGameObject", function(self)
    local _, id = self:GetGameObject()
    self:AddLine("Entry ID: " .. id)
    self:Show()
end)
```

### `GameTooltip:SetUnitAuraByAuraInstanceID(unit, auraInstanceID[, filter])`

Fills the tooltip with an aura on `unit`, named by its
[instance ID](#aura-instance-ids). The tooltip is the same one
`SetUnitAura` shows. `SetUnitBuffByAuraInstanceID` and
`SetUnitDebuffByAuraInstanceID` take the same arguments.

`filter` is an aura [filter](#filters). The tooltip is set only when the aura
passes it:

- `SetUnitAuraByAuraInstanceID` takes buffs and debuffs, unless `filter`
  names `HELPFUL` or `HARMFUL`.
- `SetUnitBuffByAuraInstanceID` takes buffs only.
- `SetUnitDebuffByAuraInstanceID` takes debuffs only.

Nothing is set when the unit has no aura with that ID, when the aura does not
pass the filter, or when the aura is one the buff frame never shows. A
missing `unit` or `auraInstanceID` raises a usage error.

```lua
button:SetScript("OnEnter", function(self)
    GameTooltip:SetOwner(self, "ANCHOR_BOTTOMRIGHT")
    GameTooltip:SetUnitAuraByAuraInstanceID(self.unit, self.auraInstanceID)
end)
```

### `GameTooltip:SetItemByID(itemID)`

Fills the tooltip with the item that has `itemID`. The item has no enchant,
gems or random suffix. If the client has not received the item's data yet,
the tooltip shows "Retrieving item information" and fills itself when the
data arrives.

Returns `true` when the tooltip shows something that changes over time,
such as a lock, else `false`. A non-number `itemID` raises a usage error.

```lua
GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
GameTooltip:SetItemByID(6948) -- Hearthstone
```

### `GameTooltip:SetInventoryItemByID(itemID)`

Fills the tooltip with the first item that has `itemID` in your
inventory, including its cooldown and charges. It searches your backpack,
then each bag, then your keyring, then the items you wear. Items in the
bank and broken items are not searched.

Returns `true` when the tooltip shows something that changes over time,
such as a running cooldown, else `false`. If you do not carry the item, it
returns `nil` and does not change the tooltip. A non-number `itemID` raises
a usage error.

```lua
GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
if GameTooltip:SetInventoryItemByID(6948) == nil then
    GameTooltip:SetItemByID(6948)
end
```

### `GameTooltip:SetItemByGUID(itemGUID)`

Fills the tooltip with the item that has `itemGUID` (the `"0x…"` string
that [`C_Item.GetItemGUID`](#c_itemgetitemguiditemlocation) returns),
including its enchants, gems, random suffix, cooldown and charges. The
item must be one the client knows: an item in your inventory or bank
(when the bank is open), or an item in a trade window.

Returns `true` when the tooltip shows the item. When no known item has
the GUID, it hides the tooltip and returns `false`. A non-string
`itemGUID` raises a usage error.

```lua
local guid = C_Item.GetItemGUID({equipmentSlotIndex = 16})
GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
GameTooltip:SetItemByGUID(guid)
```

### `GameTooltip:SetFrameStack([showHidden [, showRegions [, highlightIndexChanged]]])`

Fills the tooltip with every frame under the cursor, shows it, and returns the
highlighted frame or region. `/fstack` calls it to fill its tooltip.

- The first line is `DEBUG_FRAMESTACK` and the cursor position in UI units.
- The frames are grouped by strata from the top (one line per strata, such as
  `DIALOG`), then sorted by level from the top. Each line is the level in angle
  brackets and the frame's [debug name](#regiongetdebugnamepreferparentkey):
  `"    <5> MyFrame"`.
- Shown frames are blue (`FRAMESTACK_FRAME_COLOR`). Frames that are not shown
  are grey (`FRAMESTACK_HIDDEN_COLOR`) and are listed only with `showHidden`.
  A frame that has never been shown has no position yet, so it is not listed.
- With `showRegions`, each frame's textures and font strings under the cursor
  follow the frame, indented four more spaces, in cyan
  (`FRAMESTACK_REGION_COLOR`). A frame that is not under the cursor but has a
  region that is gets a grey line of its own.
- Frames whose names start with `FrameStack` are left out, so the frame stack
  tooltip does not list itself.

One entry is highlighted: its line starts with `-->`. After the list come the
highlighted entry's anchors and source:

```
ANCHORS
   <1> TOPLEFT MyFrame TOPLEFT 0.00 0.00
   <2> BOTTOMRIGHT MyFrame BOTTOMRIGHT 0.00 0.00
SOURCE
   Interface\AddOns\MyAddon\Core.lua:42
```

Each anchor line has the point, the relative object's debug name (empty for
the screen), the relative point and the offsets in UI units. A point with no
relative object is written as `"   <%d> %s %.2f %f.2"`, so its y offset
ends in `.2` after six decimals. The source is
[`GetSourceLocation`](#regiongetsourcelocation)'s text.

Only frames and regions smaller than the screen can be highlighted, and
`UIParent` and `WorldFrame` cannot. The highlight stays on the same position
in the list between calls. `highlightIndexChanged` moves it that many entries
down the list (negative: up). Past the last entry it wraps to the first, and
above the first it wraps to the last.

The return value is the highlighted frame or region, or nothing when no entry
can be highlighted. The tooltip's `OnTooltipSetFrameStack` script runs before
the tooltip shows, with the highlighted object (or `nil`) as its second
argument:

```lua
FrameStackTooltip:HookScript("OnTooltipSetFrameStack", function(self, highlightFrame)
    -- highlightFrame is the object marked "-->"
end)
local highlight = FrameStackTooltip:SetFrameStack(false, true, 1)
```

### `/fstack [showHidden [showRegions [showAnchors]]]`

`/fstack` (or `/framestack`) opens the frame stack tooltip, and closes it when
it is open. The tooltip lists what is under the cursor, as
[`GameTooltip:SetFrameStack`](#gametooltipsetframestackshowhidden--showregions--highlightindexchanged)
fills it, 10 times a second. It goes to the corner of the screen away from the
cursor.

- The highlighted frame or region gets a green box. Each of its anchors gets
  a yellow box on the object it is anchored to, with a small red square at
  the anchor point.
- Left Alt moves the highlight one entry down the list, Right Alt one entry
  up. The new highlight goes into the global `fsobj`, and the tooltip ends
  with a `fsobj = <debug name>` line.
- Shift turns the texture lines on and off. They come after the list: each
  texture of the highlighted object that is under the cursor, with its file
  path (`UnknownAsset` for a colour fill) and its texture coordinates when
  they are not the whole image. See
  [`TextureInfoGeneratorMixin`](#textureinfogeneratormixin).
- Ctrl-C copies the file path from the texture lines to the clipboard. With
  several textures, the last one is copied.
- Ctrl, pressed and released alone, opens the
  [table inspector](#tinspect-expression) window `TableAttributeDisplay` on
  the highlighted object.

Each argument is read with
[`StringToBoolean`](#stringtobooleantext--default--valuetobooleanvalue--unused-default):
list hidden frames (default off), list textures and font strings (default
on), and show the anchor boxes (default on). Opening the tooltip turns
`fstack_enabled` on. That change fires `FRAMESTACK_VISIBILITY_UPDATED`, and
on the next frame the tooltip opens again with the settings in the cvars
below. So the cvars, not the arguments, decide what the tooltip shows.

| Cvar | Default | What it does |
|---|---|---|
| `fstack_enabled` | `0` | `1` while the frame stack is open. Setting it opens or closes the frame stack. |
| `fstack_showhidden` | `0` | Lists hidden frames. |
| `fstack_showregions` | `1` | Lists textures and font strings. |
| `fstack_showanchors` | `1` | Shows the anchor boxes. |
| `fstack_showhighlight` | `1` | Shows the highlight box and the anchor boxes. |

`FRAMESTACK_VISIBILITY_UPDATED` (no payload) fires at the start of the next
frame after one or more of these cvars change.

The tooltip is `FrameStackTooltip`, from the Blizzard_DebugTools addon, which
`/fstack` loads. `FrameStackTooltip_Toggle(showHidden, showRegions,
showAnchors)` opens or closes it as `/fstack` does, and
`FrameStackTooltip_ToggleDefaults()` does the same with the cvar settings.
`FrameStackTooltip` is a callback registry with the events
`FrameStackOnHighlightFrameChanged` (with the new `fsobj`),
`FrameStackOnShow`, `FrameStackOnHide` and `FrameStackOnTooltipCleared`:

```lua
UIParentLoadAddOn("Blizzard_DebugTools")
FrameStackTooltip:RegisterCallback("FrameStackOnHighlightFrameChanged", function(owner, object)
    print("fsobj:", object and object:GetDebugName())
end, MyAddon)
```

---

## UI Color

### `C_UIColor.GetColors()`

Returns a Lua array of color rows from a Blizzard `GlobalColor.dbc`
snapshot:

```lua
{
  [1] = { baseTag = "NORMAL_FONT_COLOR", color = ColorMixin{r=1.0, g=0.82, b=0.0, a=1.0} },
  [2] = { baseTag = "WHITE_FONT_COLOR",  color = ColorMixin{r=1.0, g=1.0, b=1.0, a=1.0} },
  ...
}
```

About 190 named colors. Each `color` is a new table with `r`, `g`, `b`, `a`
and the `ColorMixin` methods. Every call returns new tables.

Each `baseTag` is also a global `ColorMixin` with that name, for example
`NORMAL_FONT_COLOR`, and `<baseTag>_CODE` holds its `|c` markup.
`BAG_ITEM_QUALITY_COLORS` and `PLAYER_FACTION_COLORS` use these colors.

---

## Unit

### `UnitClassID(unit)`

Returns the integer class ID (1=Warrior, 2=Paladin, 3=Hunter,
4=Rogue, 5=Priest, 6=Death Knight, 7=Shaman, 8=Mage, 9=Warlock,
11=Druid) for the unit, or `nil` if unresolvable.

```lua
UnitClassID("player")    -- e.g. 2 for paladin
UnitClassID("target")    -- depends on selected target
UnitClassID("partyN")    -- N=1..4
```

`UnitClass(unit)` and `UnitClassBase(unit)` both return
`(localizedName, englishToken)` with no class ID; this call gives the
integer ID so addons can dispatch on it without a token→ID lookup table.

Accepts any standard unit token (`"player"`, `"target"`, `"partyN"`,
`"raidN"`, `"mouseover"`, etc.). For `"player"` specifically, reads
a login-session global rather than the unit descriptor, so it works
even at the first-login window before the player descriptor is
populated.

### `UnitRaceID(unit)`

Returns the integer race ID (1=Human, 2=Orc, 3=Dwarf, 4=Night Elf,
5=Undead, 6=Tauren, 7=Gnome, 8=Troll, 10=Blood Elf, 11=Draenei) for
the unit, or `nil` if unresolvable.

```lua
UnitRaceID("player")    -- e.g. 4 for a night elf
UnitRaceID("target")    -- depends on selected target
UnitRaceID("partyN")    -- N=1..4
```

The race companion to `UnitClassID`, and the additive integer form of
`UnitRace(unit)` (which returns `(localizedName, englishToken)`), so
addons can dispatch on the numeric ID without a token→ID lookup table.

Reads the same `UNIT_FIELD_BYTES_0` field as `UnitClassID`, one byte
over (race instead of class), and takes the same `"player"` login-session
fast path — so it too resolves at the first-login window before the unit
descriptor is populated. Accepts any standard unit token.

### `UnitRaceBase(unit)`

Returns `(raceFile, raceID)` — the locale-independent race token and the
numeric race ID — or `(nil, nil)` if the unit can't be resolved.

```lua
UnitRaceBase("player")   -- e.g. "Orc", 2
UnitRaceBase("target")   -- "Scourge", 5  (undead's file token, not "Undead")
```

`raceFile` is the `ChrRaces.dbc` client-filename token — `"Human"`,
`"Orc"`, `"Dwarf"`, `"NightElf"`, `"Scourge"`, `"Tauren"`, `"Gnome"`,
`"Troll"`, `"BloodElf"`, `"Draenei"` — the same string `UnitRace` returns
as its second value, but locale-independent so it's safe as a table key.
`raceID` matches `UnitRaceID`.

`UnitRace(unit)` returns `(localizedName, raceFile)` with no ID; this call
drops the localized name and pairs the file token with the numeric ID.
Resolves the race the same way `UnitRaceID` does, so it too works at the
first-login window. Accepts any standard unit token.

### `UnitPosition(unit)`

Returns `(positionX, positionY, positionZ, mapID)` — the unit's world
position and map — or `nil, nil, nil, nil` if the unit has no known
position.

```lua
local x, y, z, mapID = UnitPosition("player")
```

Coordinate system:

- `positionX` — north/south axis; larger is further **north**.
- `positionY` — east/west axis; larger is further **west**.
- `positionZ` — altitude (height above the world floor).
- `mapID` — the unit's map ID (e.g. `0` Eastern Kingdoms, `1` Kalimdor,
  `530` Outland, `571` Northrend).

Works for any unit the client can currently see. A party, raid or arena
member who is too far away for that still reads back, from the position
the group roster keeps: whole yards, `positionZ` is `0`, and `mapID` is
the map of the zone they are in — which may not be yours. Returns four
`nil`s for an unresolvable token, an offline group member, or any other
unit the client has no position for. Accepts any standard unit token.

### `UnitDistanceSquared(unit)`

Returns `(distanceSquared, checkedDistance)` — the **squared** distance
in yards from the player to `unit` across the ground (height is ignored),
center-to-center, rounded to a whole number.

```lua
local d, ok = UnitDistanceSquared("target")
if ok then
    print(math.sqrt(d) .. " yards")   -- take the sqrt only when you need the raw distance
end
```

Squared because most callers compare against a threshold
(`d <= range * range`) or rank by nearest — neither needs the square
root. `UnitDistanceSquared("player")` is a legitimate `(0, true)`.

Party, raid and arena members who are far away are measured from the
position the group roster keeps, as in [`UnitPosition`](#unitpositionunit).

`checkedDistance` is `false` — with `distanceSquared` returned as `0` —
when there is no distance to give: an unresolvable token, a unit whose
position the client doesn't know, or a unit on another map. Branch on
`checkedDistance`, not on the number: a real `0` (querying yourself, or
co-located units) is indistinguishable by value from the miss placeholder.
A bad token returns `(0, false)` rather than raising an error.

Accepts any standard unit token (`"player"`, `"target"`, `"partyN"`,
`"mouseover"`, etc.).

### `UnitHealthMissing(unit)`

Returns the unit's missing health — `UnitHealthMax(unit) - UnitHealth(unit)` —
as a number, never negative. `0` at full health, and also `0` for a unit
that can't be read (no such unit, empty-target token).

```lua
UnitHealthMissing("player")   -- 0 at full; e.g. 35 after taking 35 damage
UnitHealthMissing("target")
```

A convenience for healing addons (overheal checks, "missing health" bars) so
you don't call both functions and subtract every frame.

Stays correct for party and raid members even when they aren't near you (out
of visible range) — it reports the same health your group frames show, so the
deficit is right whether or not the unit is on screen. Accepts any standard
unit token.

### `UnitPowerMissing(unit[, powerType[, unmodified]])`

Returns the unit's missing power — `UnitPowerMax(unit, powerType) -
UnitPower(unit, powerType)` — as a number, never negative. The power analog
of `UnitHealthMissing`.

```lua
UnitPowerMissing("player")       -- deficit of your active power bar
UnitPowerMissing("player", 0)    -- mana deficit specifically (e.g. a druid in form)
UnitPowerMissing("target")
```

`powerType` is optional — `0` mana, `1` rage, `2` focus, `3` energy, `4`
happiness, `5` runes, `6` runic power. Omitted, the unit's active power type
is used, same as `UnitPower`/`UnitPowerMax`. `0` at full power, and `0` for a
unit that can't be read. For rage and runic power the result is in displayed
units (0–100), matching `UnitPower`/`UnitPowerMax`; pass `unmodified` as `true`
for the stored value, ten times that.

Works for party and raid members out of visible range (from the roster cache),
like `UnitHealthMissing` — but the roster caches only the member's active power
type, so requesting a different explicit type for an out-of-range member reads
`0`. Accepts any standard unit token.

### `UnitHealthPercent(unit [, usePredicted, curve])`

Returns the unit's health as a part of its maximum health, from `0` to `1`.
The result is a float, so `1/3` comes back as `0.3333333432674408`. A unit
with no maximum health, or one that can't be read, gives `0`.

```lua
UnitHealthPercent("player")    -- e.g. 0.75 at three quarters health

-- color a health bar: red when low, green when high
local curve = C_CurveUtil.CreateColorCurve()
curve:AddPoint(0, CreateColor(1, 0, 0, 1))
curve:AddPoint(1, CreateColor(0, 1, 0, 1))
local color = UnitHealthPercent("target", true, curve)
bar:SetStatusBarColor(color:GetRGB())
```

- `usePredicted` (default `true`) reads the health as `UnitHealth` does,
  which follows the `predictedHealth` CVar. `false` reads the health the
  server last sent.
- With a `curve` (from [`C_CurveUtil`](#curve)), returns the curve's value
  at the percent instead: a number, or a new `ColorMixin` for a curve of
  colors.

Like `UnitHealthMissing`, it reads party and raid members who are not near
you from the group roster. A wrong argument raises an error that shows the
usage.

### `UnitPowerPercent(unitToken [, powerType, unmodified, curve])`

Returns the unit's power as a part of its maximum power, from `0` to `1`, as
a float. It gives `0` when the maximum is `0`, and for a unit that can't be
read.

```lua
UnitPowerPercent("player")             -- the active power bar
UnitPowerPercent("player", 0)          -- mana, also in a druid form
UnitPowerPercent("player", nil, false, curve)
```

- `powerType` is the same as for `UnitPowerMissing`. `nil` is the unit's
  active power type. Numbers above `6` give `0`, and a number outside `0` to
  `29` raises an error.
- `unmodified` is the same as for `UnitPowerMissing`. For rage and runic
  power, both sides are in displayed units unless `unmodified` is `true`, so
  the percent can differ a little between the two.
- `curve` works as for `UnitHealthPercent`.

It reads power as `UnitPower` does, and reads party and raid members who are
not near you from the group roster (their active power type only).

### `UnitTokenFromGUID(guid)`

Returns the unit token that currently refers to `guid` — `"player"`,
`"target"`, `"partyN"`, `"raidN"`, `"arenaN"`, `"pet"`, `"focus"`,
`"mouseover"`, etc. — or `nil` if no live unit token maps to it.

```lua
UnitTokenFromGUID(UnitGUID("player"))   -- "player"
UnitTokenFromGUID(UnitGUID("target"))   -- "target" (or "party3"/"raid7"/… if grouped)
```

`guid` is a GUID string as returned by `UnitGUID` (`"0x…"`). A well-formed
GUID that isn't any current unit returns `nil`; a nil or non-string argument
raises a usage error. It returns whatever token the client currently uses to
name that unit, so any unit token the client recognizes resolves here.

### `UnitNameFromGUID(guid)`

Returns `(name, realm)` for the unit or player with that GUID, or `nil` if the
client doesn't know a name for it.

```lua
UnitNameFromGUID(UnitGUID("player"))   -- "Notfunny"
UnitNameFromGUID(UnitGUID("target"))   -- the target's name
```

`guid` is a GUID string (as returned by `UnitGUID`). It resolves any player the
client has cached a name for — group members, plus anyone seen in chat, the
combat log, or `/who` — whether or not they're on screen, and any unit or
creature currently in view. `realm` is `nil` for a same-realm player (so,
everyone on a single-realm server) and for creatures. A GUID the client has no
name for returns `nil`. For a player GUID, that call also asks the server for
the player, so calling again a moment later returns the name.

### `UnitCreatedBySpell(unit)`

Returns the spellID of the spell that summoned this unit — the totem-drop
spell for a totem, the summon spell for a pet, guardian, or wild summon — or
`nil` for anything not summoned by a spell (players, world creatures) and for
an unresolved unit token.

```lua
UnitCreatedBySpell("target")                          -- 8071 (Stoneskin Totem)
C_Spell.GetSpellName(UnitCreatedBySpell("target"))    -- "Stoneskin Totem"
```

Works for any unit in range — anyone's summons, not just your own. Note this
is the *summoning* spell; the spells a totem casts are server-side and never
reach the client.

### `UnitSubName(unit)`

Returns the subtitle the unit's tooltip shows under its name, or `nil`
when it has none.

```lua
UnitSubName("target")  -- "Innkeeper"
UnitSubName("player")  -- nil
```

Returns `nil` for players, for player pets, and for a creature whose
information hasn't arrived from the server yet.

### `UnitOwnerGUID(unit)`

Returns the GUID of the unit's owner: whoever is charming it, or else
whoever summoned it (a pet's, guardian's or totem's caster). Returns
`nil` when the unit has no owner.

```lua
if UnitOwnerGUID("target") == UnitGUID("player") then
    -- the target is your pet, guardian or totem
end
```

Players and ordinary creatures have no owner. A player who is mind
controlled returns the GUID of whoever controls them.

### `UnitCreatureID(unit)`

Returns the unit's creature ID — the NPC ID databases such as Wowhead
list — or `nil`.

```lua
UnitCreatureID("target")  -- 448 for Hogger, nil for a player
UnitCreatureID("pet")     -- your pet's creature ID
```

Returns `nil` for players and for a token that names no unit.

### `UnitCreatureTypeID(unit)`

Returns the ID of the unit's creature type, or `nil`. This is the type
`UnitCreatureType` names, as a number that's the same in every locale.

| ID | Type | ID | Type |
|---|---|---|---|
| `1` | Beast | `7` | Humanoid |
| `2` | Dragonkin | `8` | Critter |
| `3` | Demon | `9` | Mechanical |
| `4` | Elemental | `10` | Not specified |
| `5` | Giant | `11` | Totem |
| `6` | Undead | `12` | Non-combat Pet |
| | | `13` | Gas Cloud |

```lua
if UnitCreatureTypeID("target") == 6 then
    -- the target is Undead
end
```

A shapeshifted unit reports its form's type — a druid in Cat Form is a
Beast. Players report their race's type.

### `UnitHasIncomingResurrection(unit)`

```
hasIncomingResurrection = UnitHasIncomingResurrection(unit)
```

Returns true while somebody casts a resurrection spell at `unit`. Otherwise
it returns false. If `unit` is a released player, the function also includes
casts at the corpse of that player.

```lua
if UnitHasIncomingResurrection("party1") then
    print(UnitName("party1"), "has an incoming resurrection")
end
```

The value changes to true when the cast starts. It changes to false when the
cast stops, for any reason. This includes a completed cast that the target
did not accept yet.

You see a cast only when its caster is near you. If the caster goes out of
range during the cast, the value changes to false.

[`INCOMING_RESURRECT_CHANGED`](#incoming_resurrect_changed-event) fires at
each change.

### `UnitSpellTargetName(unit)` / `UnitSpellTargetClass(unit)`

```
targetName = UnitSpellTargetName(unit)
classFilename = UnitSpellTargetClass(unit)
```

Return the name and the class filename (for example `"MAGE"`) of the unit
that `unit` casts or channels a spell at. A cast bar can show this target
under the spell name.

Both return nil when:

- `unit` does not cast or channel a spell, as `UnitCastingInfo` and
  `UnitChannelInfo` report it.
- The spell has no unit target: a cast at yourself, at the ground or at an
  object.
- Neither the caster nor the target is controlled by a player. A creature
  that casts at another creature shows no target.

`UnitSpellTargetName` also returns nil when the client does not know the
name of the target. `UnitSpellTargetClass` also returns nil when it does not
know the class.

[`UnitShouldDisplaySpellTargetName`](#unitshoulddisplayspelltargetnameunit--playerisspelltargetunit)
tells you if there is a target to show.

```lua
local name = UnitSpellTargetName("target")
if name then
    local color = RAID_CLASS_COLORS[UnitSpellTargetClass("target") or ""]
    if color then
        castBar.targetText:SetTextColor(color.r, color.g, color.b)
    end
    castBar.targetText:SetText(name)
end
```

### `UnitShouldDisplaySpellTargetName(unit)` / `PlayerIsSpellTarget(unit)`

```
result = UnitShouldDisplaySpellTargetName(unit)
result = PlayerIsSpellTarget(unit)
```

`UnitShouldDisplaySpellTargetName` returns true when `unit` casts or
channels a spell at a unit, and the caster or that target is controlled by a
player. These are the casts for which
[`UnitSpellTargetName`](#unitspelltargetnameunit--unitspelltargetclassunit)
gives a target. Otherwise it returns false.

`PlayerIsSpellTarget` returns true when you are that target. It returns
false when `UnitShouldDisplaySpellTargetName` returns false.

```lua
if PlayerIsSpellTarget("target") then
    print(UnitName("target"), "is casting at you")
end
```

### `UnitGUID("player")`

Returns your GUID from the moment addons start loading, so main-chunk
code and `ADDON_LOADED` handlers can use it.

```lua
local playerGUID = UnitGUID("player")  -- "0x0000000000000042"
```

### `GetPlayerInfoByGUID(guid)`

Returns `localizedClass, englishClass, localizedRace, englishRace, sex, name,
realm` for a player GUID. For a player the client has no data for yet, it
returns nothing and asks the server for them, so calling again a moment later
returns the full set.

```lua
local _, class, _, _, _, name = GetPlayerInfoByGUID(guid)
if not name then
    C_Timer.After(0.5, function() print(GetPlayerInfoByGUID(guid)) end)
end
```

### `UnitThreatPercentageOfLead(unit, mobGUID)`

Returns `unit`'s threat on a mob as a percentage of the highest threat that
any other unit has on that mob. Above `100` means `unit` is ahead of everyone
else, by that margin. Below `100` shows how close `unit` is to catching the
leader.

```lua
local pct = UnitThreatPercentageOfLead("player", "target")
if pct and pct > 90 then
    print("Close to pulling aggro: " .. math.floor(pct) .. "%")
end
```

`mobGUID` is a unit token for the mob, such as `"target"` or a `nameplateN`
token. The result is `0` when `unit` has no threat on the mob, when no other
unit has any, and when the mob is not fighting. Returns `nil` when `mobGUID`
names no unit. Both arguments must be strings, or it raises
`Usage: local result = UnitThreatPercentageOfLead(unit, mobGUID)`.

### `UnitThreatLeadSituation(unit, mobGUID)`

Returns how secure `unit`'s lead on a mob is, on the same `0`–`3` scale as
`UnitThreatSituation`. When `unit` has the most threat on the mob, the
result is the situation of the closest other unit:

| Value | Meaning |
|---|---|
| `0` | Nobody else is near `unit`'s threat |
| `1` | Another unit has more threat than `unit` and is about to pull the mob |
| `3` | `unit` does not have the most threat on the mob |

```lua
local lead = UnitThreatLeadSituation("player", "target")
if lead == 1 then
    print("Someone is about to pull your target")
end
```

`mobGUID` is a unit token for the mob, such as `"target"`. Returns `nil`
when `mobGUID` names no unit, or when the mob has no threat list (it is not
fighting). Both arguments must be strings, or it raises
`Usage: local result = UnitThreatLeadSituation(unit, mobGUID)`.

---

## Unit Auras

The `C_UnitAuras.*` calls return auras as [`AuraData`](#auradata-table-shape)
tables. `duration`, `expirationTime`, `sourceUnit` and the caster fields
are real data for every unit: player, target, party, raid, mouseover and
the rest.

A missing argument, or one of the wrong type, raises the call's usage
error, for example
`bad argument #1 to 'GetAuraDataByIndex' (Usage: local aura = C_UnitAuras.GetAuraDataByIndex(unit, index [, filter]))`.
A unit token that names no unit is not an error: the call returns `nil`
(or an empty result).

### Filters

A `filter` is a list of tokens separated by spaces or `|`, in any case
(`"HARMFUL|PLAYER"`, `"harmful player"`):

| Token | Keeps |
|---|---|
| `HELPFUL` | Buffs. This is the default when the filter names neither `HELPFUL` nor `HARMFUL`. |
| `HARMFUL` | Debuffs. If both `HELPFUL` and `HARMFUL` are present, the last one wins. |
| `PLAYER` | Auras cast by you, your pet, or a unit you control. |
| `RAID` | Buffs you can cast on others, and debuffs you can dispel. |
| `CANCELABLE` | Auras that can be cancelled. |
| `NOT_CANCELABLE` | Auras that can't be cancelled. |
| `INCLUDE_NAME_PLATE_ONLY` | Accepted; no aura is nameplate-only, so it changes nothing. |
| `HIDDEN` | Also the hidden auras (see below). |

Other tokens are ignored.

```lua
-- Your own debuffs on the target, as a DoT tracker wants them.
local i = 1
local aura = C_UnitAuras.GetAuraDataByIndex("target", i, "HARMFUL|PLAYER")
while aura do
    print(aura.name, aura.expirationTime - GetTime())
    i = i + 1
    aura = C_UnitAuras.GetAuraDataByIndex("target", i, "HARMFUL|PLAYER")
end
```

**Hidden auras.** Secondary-skill tracking (Find Herbs, Track Humanoids,
...) and stance/shapeshift-form auras (Defensive Stance, Battle Stance,
...) are real auras on the unit, but the buff frame never shows an icon
for them, and `UnitBuff`/`UnitDebuff` skip them. Every call that takes a
`filter` skips them too, unless the filter contains `HIDDEN`:

```lua
local d = C_UnitAuras.GetAuraDataByIndex("player", 1, "HELPFUL|HIDDEN")
```

A by-spellID lookup ([`GetUnitAuraBySpellID`](#c_unitaurasgetunitaurabyspellidunit-spellid-filter),
[`GetPlayerAuraBySpellID`](#c_unitaurasgetplayeraurabyspellidspellid))
always finds a hidden aura: naming the exact spell already says you want
it.

### `C_UnitAuras.GetAuraDataByIndex(unit, index[, filter])`

Returns the `index`-th aura on `unit` matching `filter` as an
[`AuraData`](#auradata-table-shape) table, or `nil` if there is no such
aura.

```lua
-- 1st helpful aura on the player
local d = C_UnitAuras.GetAuraDataByIndex("player", 1)
print(d.name, d.spellId, d.duration, d.expirationTime - GetTime())

-- 1st harmful aura on the target
local d = C_UnitAuras.GetAuraDataByIndex("target", 1, "HARMFUL")
```

Auras come in the order the unit holds them (not sorted by name or
priority). Returns `nil` for a token that names no unit, an index below
`1`, or an index past the last matching aura.

### `C_UnitAuras.GetBuffDataByIndex(unit, index[, filter])` / `GetDebuffDataByIndex(unit, index[, filter])`

`GetAuraDataByIndex` with `HELPFUL` or `HARMFUL` forced. The filter's
other tokens still apply, so `GetDebuffDataByIndex("target", 1, "PLAYER")`
is your first debuff on the target.

### `C_UnitAuras.GetAuraSlots(unit[, filter[, maxSlots[, continuationToken]]])`

Returns a continuation token followed by the slot ids of the auras on
`unit` matching `filter`. A slot id is a number naming one aura — pass
it to [`GetAuraDataBySlot` or
`UnitAuraBySlot`](#c_unitaurasgetauradatabyslotunit-slot--unitaurabyslotunit-slot)
to read that aura.

```lua
local token, slot1, slot2 = C_UnitAuras.GetAuraSlots("target", "HARMFUL", 2)
```

Ids come in the same order the by-index getters visit the auras.
`maxSlots` caps how many ids one call returns; leave it `nil` for all of
them. When auras remain past the batch, the first return is a token —
pass it back as `continuationToken` to get the next batch. On the batch
that reaches the last aura, the first return is `nil`.

```lua
-- Every helpful aura on the player, 8 per batch.
local function handle(unit, token, ...)
    for i = 1, select("#", ...) do
        print(C_UnitAuras.UnitAuraBySlot(unit, (select(i, ...))))
    end
    return token
end

local token
repeat
    token = handle("player", C_UnitAuras.GetAuraSlots("player", "HELPFUL", 8, token))
until not token
```

Prefer this over a loop of `GetAuraDataByIndex`: the by-index getters
walk the unit's auras from the start on every call, so such a loop
re-walks them once per index. One `GetAuraSlots` call plus a by-slot
fetch per aura walks them once.

A slot id stays valid until the unit's auras change; re-enumerate on
`UNIT_AURA` rather than storing ids. A token that names no unit returns a
lone `nil` (no ids).

### `C_UnitAuras.GetAuraDataBySlot(unit, slot)` / `UnitAuraBySlot(unit, slot)`

`GetAuraDataBySlot` returns the [`AuraData`](#auradata-table-shape)
table for the aura that `slot` names on `unit`, or `nil` when that slot
no longer holds an aura. Get slot ids from
[`GetAuraSlots`](#c_unitaurasgetauraslotsunit-filter-maxslots-continuationtoken).

```lua
local token, slot = C_UnitAuras.GetAuraSlots("player", "HELPFUL", 1)
if slot then
    local d = C_UnitAuras.GetAuraDataBySlot("player", slot)
    print(d.name, d.applications, d.expirationTime - GetTime())
end
```

`UnitAuraBySlot` returns the same aura as 15 positional values instead
of a table, so a per-frame scan allocates nothing:

```lua
local name, icon, count, dispelType, duration, expirationTime, sourceUnit,
      isStealable, nameplateShowPersonal, spellId, canApplyAura, isBossDebuff,
      castByPlayer, nameplateShowAll, timeMod =
    C_UnitAuras.UnitAuraBySlot("player", slot)
```

The values are the `AuraData` fields under their positional names:
`count` is `applications`, `dispelType` is `dispelName`, and
`castByPlayer` is `isFromPlayerOrPlayerPet`. `nameplateShowPersonal`,
`canApplyAura`, `isBossDebuff`, and `nameplateShowAll` are always
`false`, and `timeMod` is always `1` (see the
[`AuraData` defaults](#auradata-table-shape)). A slot holding no aura
returns a single `nil`.

### `C_UnitAuras.GetUnitAuraBySpellID(unit, spellID[, filter])`

Returns the first aura on `unit` with the given `spellID` as an
[`AuraData`](#auradata-table-shape) table, or `nil` if absent.

```lua
-- Is Renew up on the player?
local d = C_UnitAuras.GetUnitAuraBySpellID("player", 139)
if d then
    print("Renew remaining:", d.expirationTime - GetTime())
end
```

Without `filter` it matches a helpful or a harmful aura. The optional
`filter` is a WrathClassicAPI addition: it applies the
[filter tokens](#filters), so `"HARMFUL|PLAYER"` finds only your own
debuff with that ID.

Spell-ID lookup is exact, not by rank: `139` matches Renew rank 1
only, not the other ranks. Use the spell's max-rank ID (or a rank
table) for "any rank of Renew".

### `C_UnitAuras.GetPlayerAuraBySpellID(spellID)`

Equivalent to `GetUnitAuraBySpellID("player", spellID)`. Saves the
unit-token arg in the very common "is this buff up on me" case.

### `C_UnitAuras.GetUnitAuras(unit, filter[, maxCount[, sortRule[, sortDirection]]])`

Returns an array (1-indexed) of the [`AuraData`](#auradata-table-shape)
tables for the auras on `unit` matching `filter`, in the order the
by-index getters visit them. `filter` is required. `maxCount` caps the
number of auras; leave it `nil` for all of them. `sortRule` and
`sortDirection` are accepted and change nothing.

```lua
for _, aura in ipairs(C_UnitAuras.GetUnitAuras("player", "HARMFUL")) do
    print(aura.name, aura.dispelName)
end
```

Always returns a table — never `nil`. The table is empty when the
unit doesn't exist or has no matching auras.

### `C_UnitAuras.GetAuraDispelTypeColor(type)`

Returns the dispel-type color for an aura's `dispelName`
(`"Magic"`, `"Curse"`, `"Disease"`, `"Poison"`, `"Bleed"`,
`"Enrage"`), or the `NONE` color for unknown / nil types.

```lua
local d = C_UnitAuras.GetUnitAuraBySpellID("target", 27218)
if d and d.dispelName then
    local c = C_UnitAuras.GetAuraDispelTypeColor(d.dispelName)
    print(string.format("%.2f %.2f %.2f", c.r, c.g, c.b))
end
```

Returns `_G["DEBUFF_TYPE_<TYPE>_COLOR"]` when that global is a table (for
example a ColorMixin an addon set up); otherwise a plain
`{r, g, b, a}` table with the game's color for that type.

### `AuraData` table shape

Fields populated with real data:

| Field | Type | Notes |
|-------|------|-------|
| `name` | string | Locale-resolved spell name. |
| `icon` | string | Full texture path (e.g. `Interface\Icons\Spell_Holy_Renew`). |
| `applications` | number | Stack count; `0` for an aura that doesn't stack. |
| `spellId` | number | Spell ID. |
| `dispelName` | string\|nil | `"Magic"`, `"Curse"`, `"Disease"`, `"Poison"`, `"Bleed"`, `"Enrage"`, or `nil` for none. |
| `isHelpful` | boolean | True for buffs. |
| `isHarmful` | boolean | True for debuffs (`= not isHelpful`). |
| `duration` | number | Total duration in seconds, `0` for infinite. |
| `expirationTime` | number | The `GetTime()` value when the aura ends, `0` for infinite. |
| `sourceUnit` | string\|nil | Unit token of the caster (`"player"`, `"target"`, `"partyN"`, `"pet"`, etc.), or `nil` if no token names the caster. |
| `isFromPlayerOrPlayerPet` | boolean | True when a player cast the aura, or a unit a player controls or summoned (a pet, guardian, totem or vehicle) — any player, not only you. |
| `isStealable` | boolean | True when you can Spellsteal this aura off `unit` right now. Always `false` if you have no Spellsteal, and for debuffs, your own auras, and auras on units you can't attack. |
| `isRaid` | boolean | True when the aura passes the `RAID` [filter](#filters): a buff you can cast on others, or a debuff you can dispel. |
| `canActivePlayerDispel` | boolean | True for a debuff you can dispel. |
| `auraInstanceID` | number | The aura's [instance ID](#aura-instance-ids). |

Fields with fixed values:

| Field | Value |
|-------|-------|
| `timeMod` | `1` |
| `points` | `{}` |
| `isBossAura` | `false` |
| `isNameplateOnly` | `false` |
| `nameplateShowAll` | `false` |
| `nameplateShowPersonal` | `false` |
| `hideOnPartyFrames` | `false` |
| `canApplyAura` | `false` |
| `isTankRoleAura`, `isHealerRoleAura`, `isDPSRoleAura` | `false` |

### Aura instance IDs

Every aura on a unit has an instance ID: a number that names that one
application of the aura. The ID stays the same while the aura is on the unit,
also when its stacks or duration change. An aura that is removed and applied
again gets a new ID. IDs are never used twice.

| Function | Description |
|---|---|
| `C_UnitAuras.GetAuraDataByAuraInstanceID(unit, auraInstanceID)` | Returns the [`AuraData`](#auradata-table-shape) of the aura, or `nil` when the unit has no aura with that ID. |
| `C_UnitAuras.GetUnitAuraInstanceIDs(unit, filter[, maxCount[, sortRule[, sortDirection]]])` | Returns a table of the instance IDs of the auras that `GetUnitAuras` returns, in the same order. |
| `C_UnitAuras.IsAuraFilteredOutByInstanceID(unit, auraInstanceID, filter)` | Returns `true` when the aura does not pass the [filter](#filters), or when the unit has no aura with that ID. |

A missing or wrong argument raises a usage error.

### `UNIT_AURA_DELTA`

`UNIT_AURA_DELTA(unitTarget, updateInfo)` tells you which auras changed on a
unit, so you can update only those. It fires at most once per frame for each
unit whose auras changed, after the frame's `OnUpdate` scripts. It fires for
every unit token that names the unit, the same tokens `UNIT_AURA` uses. The
stock `UNIT_AURA` event does not change.

`updateInfo` is a table:

| Field | Type | Description |
|---|---|---|
| `isFullUpdate` | boolean | `true` when you must read all the unit's auras again. Then the other fields are `nil`. |
| `addedAuras` | table\|nil | The [`AuraData`](#auradata-table-shape) of each aura added to the unit. |
| `updatedAuraInstanceIDs` | table\|nil | The instance IDs of the auras whose stacks, duration or other values changed. |
| `removedAuraInstanceIDs` | table\|nil | The instance IDs of the auras removed from the unit. |

A list is `nil` when it would be empty. A unit that comes into view gets an
update with `isFullUpdate` set. All the tokens of one unit get the same
`updateInfo` table in one frame.

```lua
local buffs = {}

local f = CreateFrame("Frame")
f:RegisterUnitEvent("UNIT_AURA_DELTA", "player")
f:SetScript("OnEvent", function(_, _, unit, info)
    if info.isFullUpdate then
        wipe(buffs)
        for _, aura in ipairs(C_UnitAuras.GetUnitAuras(unit, "HELPFUL")) do
            buffs[aura.auraInstanceID] = aura
        end
        return
    end
    for _, aura in ipairs(info.addedAuras or {}) do
        if not C_UnitAuras.IsAuraFilteredOutByInstanceID(unit, aura.auraInstanceID, "HELPFUL") then
            buffs[aura.auraInstanceID] = aura
        end
    end
    for _, id in ipairs(info.updatedAuraInstanceIDs or {}) do
        if buffs[id] then
            buffs[id] = C_UnitAuras.GetAuraDataByAuraInstanceID(unit, id)
        end
    end
    for _, id in ipairs(info.removedAuraInstanceIDs or {}) do
        buffs[id] = nil
    end
end)
```

---

## Voice Chat

Text to speech, spoken with the voices installed on the computer.

### `C_VoiceChat.GetTtsVoices()` / `GetRemoteTtsVoices()`

Returns an array of the installed text-to-speech voices. Each entry is
`{ voiceID = number, name = string }`. The first voice has `voiceID` `0`.
The array is empty when the computer has no speech engine. Both functions
return the same voices, because all speech plays on this computer.

When the installed voices change, a call fires
`VOICE_CHAT_TTS_VOICES_UPDATE`.

### `C_VoiceChat.SpeakText(voiceID, text, rate, volume [, overlap])`

Speaks `text` with the voice `voiceID`.

- `rate` is from `-10` (slowest) to `10` (fastest); `0` is normal.
  `volume` is from `0` to `100`. Values outside these ranges are clamped.
  `Constants.TTSConstants` holds the limits and the defaults.
- Without `overlap`, the text replaces the speech that is playing. With
  `overlap` `true`, the text plays at the same time as other speech.
- `text` can contain SAPI XML tags, for example
  `<bookmark mark="name"/>`, `<silence msec="500"/>` or
  `<rate absspeed="5">`.
- Empty text speaks nothing and fires no event.

Each call gets a new utterance ID. The events give the ID of the speech
they are about:

| Event | Payload | When |
|---|---|---|
| `VOICE_CHAT_TTS_SPEAK_TEXT_UPDATE` | `status, utteranceID` | at once, with `status` `Enum.VoiceTtsStatusCode.InputTextEnqueued` |
| `VOICE_CHAT_TTS_PLAYBACK_STARTED` | `utteranceID` | the speech starts to play |
| `VOICE_CHAT_TTS_PLAYBACK_BOOKMARK` | `utteranceID, bookmarkName` | the speech reaches a `<bookmark>` tag |
| `VOICE_CHAT_TTS_PLAYBACK_FINISHED` | `utteranceID` | the speech has played to its end |
| `VOICE_CHAT_TTS_PLAYBACK_FAILED` | `utteranceID, status` | the speech cannot play: `status` is `EngineAllocationFailed` (no speech engine), `InvalidArgument` (no voice with that ID) or `InternalError` |

Speech that is replaced or stopped fires no more events.

### `C_VoiceChat.StopSpeakingText()`

Stops all speech that is playing.

```lua
local voices = C_VoiceChat.GetTtsVoices()
if voices[1] then
    C_VoiceChat.SpeakText(voices[1].voiceID, "Pull in five seconds", 0, 100)
end
```

### `C_TTSSettings`

The saved text-to-speech settings. `C_VoiceChat.SpeakText` does not read
them: an addon that narrates reads them and passes them to `SpeakText`.

There are two sets of settings, one for the account and one for each
character. The CVar `TTSUseCharacterSettings` (default `0`, saved per
character) selects the set: `0` the account's, `1` the character's. Every
function below reads and changes the selected set, and every change is
saved at once.

| Function | Returns / does |
|---|---|
| `GetSpeechRate()` / `SetSpeechRate(newVal)` | The rate, from `-10` to `10` (default `0`). A value outside the range changes nothing. |
| `GetSpeechVolume()` / `SetSpeechVolume(newVal)` | The volume, from `0` to `100` (default `100`). A value outside the range changes nothing. |
| `GetVoiceOptionID(voiceType)` / `SetVoiceOption(voiceType, voiceID)` | The voice for `Enum.TtsVoiceType.Standard` or `Alternate`. Set changes nothing for a `voiceID` that no installed voice has. |
| `GetVoiceOptionName(voiceType)` / `SetVoiceOptionName(voiceType, voiceName)` | The same voice by its name, as `C_VoiceChat.GetTtsVoices` gives it. |
| `GetSetting(setting)` / `SetSetting(setting [, newVal])` | A switch of `Enum.TtsBoolSetting`. |
| `GetChatTypeEnabled(chatName)` / `SetChatTypeEnabled(chatName [, newVal])` | Whether messages of a chat type are narrated, by its name without `CHAT_MSG_` (for example `"SAY"`). |
| `GetChannelEnabled(channelInfo)` / `SetChannelEnabled(channelInfo [, newVal])` | Whether a chat channel is narrated. `channelInfo` is a table with `channelType`, and `zoneChannelID` for a zone channel (`channelType` `1`) or `name` for another. |
| `SetChannelKeyEnabled(channelKey [, newVal])` | The same, by the channel's key: `"1:<zoneChannelID>"` for a zone channel, `"<channelType>:<name>"` for another. |
| `SetDefaultSettings()` | Sets the selected set back to the defaults. |
| `GetCharacterSettingsSaved()` / `MarkCharacterSettingsSaved()` | A flag for the character that an addon sets once it has saved the character's settings. |
| `ShouldOverrideMessage(language, messageText)` | `true` when the player cannot read `language` (a language ID from a chat event), so the message shows in a form different from the sent text. `false` for language `0`. |

A missing `newVal` is `false`.

The defaults:

- Voices: the first installed voice is the standard voice and the second
  is the alternate voice.
- Switches: `PlaySoundSeparatingChatLineBreaks`, `AddCharacterNameToSpeech`,
  `PlayActivitySoundWhenNotFocused` and `AlternateSystemVoice` on;
  `NarrateMyMessages` off.
- Chat types on: `SYSTEM`, `SAY`, `PARTY`, `PARTY_LEADER`, `RAID`,
  `RAID_LEADER`, `RAID_WARNING`, `GUILD`, `OFFICER`, `YELL`, `WHISPER`,
  `EMOTE`, `LOOT`, `MONEY`, `CURRENCY`, `ACHIEVEMENT`, `GUILD_ACHIEVEMENT`,
  `BN_WHISPER`, `INSTANCE_CHAT`, `INSTANCE_CHAT_LEADER` and
  `ENCOUNTER_EVENT`. The other chat types are `MONSTER_SAY`,
  `MONSTER_YELL`, `MONSTER_EMOTE`, `MONSTER_WHISPER`, `RAID_BOSS_EMOTE`,
  `RAID_BOSS_WHISPER`, `CHANNEL`, `AFK`, `DND`, `BN`,
  `BN_WHISPER_INFORM` and `VOICE_TEXT`. Other names are always off.
- No channels.

```lua
local voiceID = C_TTSSettings.GetVoiceOptionID(Enum.TtsVoiceType.Standard)
C_VoiceChat.SpeakText(voiceID, "Hello", C_TTSSettings.GetSpeechRate(), C_TTSSettings.GetSpeechVolume())
```

---

## XML Templates

Frames and actors take three more things in XML: a `mixin` attribute,
`<KeyValues>` and `method` script handlers. Frames include every frame
type, whether it comes from an XML file or from `CreateFrame` with a
template. All three work through `inherits`, and a template's settings
apply to every frame made from it. Frames, textures and font strings also
take a `parentArray` attribute and anchors with `relativeKey`, and a frame's
script handlers take `inherit`.

### `mixin="Name, ..."`

Each name is a global table. Its fields are copied onto the frame's table,
as `Mixin(frame, Name, ...)` does. The copy happens before any part of the
frame loads, so `<KeyValues>`, script handlers and `OnLoad` can use the
mixin's methods. The templates' mixins go first, in `inherits` order, and
the frame's own go last. A name that is not a global table is skipped, and
a warning goes to the XML log.

### `<KeyValues>`

Sets fields on the frame's table when the frame loads, before `OnLoad`.
The template's values apply first, so the frame's own values win.

```xml
<Frame name="MyFrame" mixin="MyFrameMixin">
    <KeyValues>
        <KeyValue key="layoutIndex" value="3" type="number"/>
        <KeyValue key="showTooltip" value="true" type="boolean"/>
        <KeyValue key="tooltipFrame" value="GameTooltip" type="global"/>
    </KeyValues>
</Frame>
```

| Attribute | Notes |
|-----------|-------|
| `key` | The field name. Required. |
| `value` | The value as text. Required unless `type="nil"`. |
| `type` | `string` (the default), `number`, `boolean`, `nil` or `global`. `global` looks the text up as a global; a dotted path such as `"MyMixin.Modes.Large"` walks one field at a time, and gives `nil` where a step is not a table. |
| `keyType` | The key's type, from the same list. The default is `string`. |

### `<Scripts>` `method="Name"`

The handler is the frame's own field `self.Name`. This is usually a
function from its mixin. The field must hold a function when the frame
loads, or the handler stays empty and a warning goes to the XML log.

```xml
<Frame name="MyFrame" mixin="MyFrameMixin">
    <Scripts>
        <OnLoad method="OnLoad"/>
        <OnShow method="OnShow"/>
    </Scripts>
</Frame>
```

### `parentArray="Name"`

On a frame, texture or font string. The object is added to the end of its
parent's `Name` table, in the order the objects load. The children an XML
frame defines are in the table when its `OnLoad` runs. The first object makes
the table, and a `Name` field that holds something other than a table is
replaced. On a template, every object made from it is added, also by
`CreateFrame` and `CreateTexture` with the template. An object with no parent
is not added.

```xml
<Frame name="MyList">
    <Frames>
        <Button parentArray="Buttons"/>
        <Button parentArray="Buttons"/>
    </Frames>
</Frame>
```

`MyList.Buttons[1]` and `MyList.Buttons[2]` are the two buttons.

### `<Anchor relativeKey="$parent.Key">`

On an `<Anchor>` of a frame, texture or font string, in place of
`relativeTo`. The anchor is relative to the object at the key path, so the
objects need no global names:

```xml
<Frame name="MyFrame">
    <Layers>
        <Layer level="ARTWORK">
            <Texture parentKey="Icon">
                <Size x="16" y="16"/>
                <Anchors>
                    <Anchor point="LEFT"/>
                </Anchors>
            </Texture>
            <FontString parentKey="Label" inherits="GameFontNormal">
                <Anchors>
                    <Anchor point="LEFT" relativeKey="$parent.Icon" relativePoint="RIGHT" x="4"/>
                </Anchors>
            </FontString>
        </Layer>
    </Layers>
</Frame>
```

The path starts at the object that has the anchor, and its parts are
separated by dots. `$parent` (in any case) goes to the parent. Any other
part goes to the object at that key of the current object's table, so
`"$parent.Child.Icon"` is the parent's `Child`, then that object's `Icon`.

The path is read while the object loads. A key that is set later is not
found: an object that loads after this one in the XML, or a frame in
`<Frames>` when the anchor is on a texture or font string (the layers load
first). Where a part finds no object, the path stops at the object before
it. These go to the XML log, and the anchor stays on the parent:

- the path stops at the object itself (`... anchored to itself`);
- `$parent` has no parent (`Couldn't find relative key`);
- the object is not a frame, texture or font string (`Attempt to anchor to
  non-region`);
- the anchor also has `relativeTo` (`has relativeTo AND relativeKey`). The
  `relativeTo` anchor is kept.

### `<Scripts>` `inherit="prepend"` / `inherit="append"`

On a frame's script handler. The handler adds to the one that the frame's
templates set, and does not replace it. With `prepend`, the template's
handler runs first. With `append`, this handler runs first. Both get the
same arguments.

```xml
<Button name="MyButton" inherits="MyButtonTemplate">
    <Scripts>
        <OnEnter inherit="prepend">self.Highlight:Show();</OnEnter>
        <OnClick inherit="append" method="OnClick"/>
    </Scripts>
</Button>
```

The handler can be a body, `function` or `method`. An element with
`inherit` and no handler keeps the template's handler. When a frame has
more than one template, the handler that its last template sets is the one
added to. A template's own `inherit` handlers join first, so a chain of
templates adds up in order.

The functions below look up the virtual frame templates
(`<Frame virtual="true">` and others) that `inherits=` and the template
argument of `CreateFrame` use.

### `DoesTemplateExist(templateName)` / `C_XMLUtil.DoesTemplateExist(templateName)`

Returns `true` if a virtual frame template of that name is registered,
`false` otherwise. Case-insensitive. A `templateName` that is not a
string raises `Usage: DoesTemplateExist("template")` (the
`C_XMLUtil` form: `Usage: C_XMLUtil.DoesTemplateExist("name")`).

```lua
DoesTemplateExist("UIPanelButtonTemplate")            -- true
C_XMLUtil.DoesTemplateExist("NopeNotReal")            -- false
```

### `C_XMLUtil.GetTemplateInfo(templateName)`

Returns a table describing the template, or `nil` if no template of
that name exists. Case-insensitive.

| Field | Type | Notes |
|-------|------|-------|
| `type` | string | The template's frame type — `"Frame"`, `"Button"`, `"CheckButton"`, `"StatusBar"`, etc. |
| `width` | number | Declared `<Size>` width, or `0` if the template declares no size. |
| `height` | number | Declared `<Size>` height, or `0` if the template declares no size. |
| `keyValues` | table | The template's own `<KeyValues>` entries, an array of `{ key, keyType, type, value }`, each as written in the XML. The array is empty when the template has none. |
| `inherits` | string\|nil | The comma-delimited `inherits=` list, or `nil` if the template inherits nothing. |

Most templates declare no `<Size>` (they're sized by whatever consumes
them), so `width`/`height` come back `0` for those.

```lua
C_XMLUtil.GetTemplateInfo("UICheckButtonTemplate")
-- { type = "CheckButton", width = 32, height = 32, keyValues = {} }
C_XMLUtil.GetTemplateInfo("UIPanelButtonTemplate")
-- { type = "Button", width = 0, height = 0, keyValues = {} }
```

### `C_XMLUtil.GetTemplates()`

Returns an array of `{ name = templateName, type = frameType }` over
every registered virtual frame template. Fonts are not included. The
list reflects the XML currently loaded and is rebuilt on `/reload`.

```lua
local templates = C_XMLUtil.GetTemplates()
print(#templates)                                  -- e.g. 317
print(templates[1].name, templates[1].type)        -- FriendsFrameTabTemplate  Button
```

---

## Globals

### `LE_EXPANSION_*`

Numeric expansion constants, matching `Enum.ExpansionLevel`:

| Constant | Value |
|----------|-------|
| `LE_EXPANSION_LEVEL_CURRENT` | 2 (Wrath of the Lich King) |
| `LE_EXPANSION_LEVEL_PREVIOUS` | 1 (The Burning Crusade) |
| `LE_EXPANSION_CLASSIC` | 0 |
| `LE_EXPANSION_BURNING_CRUSADE` | 1 |
| `LE_EXPANSION_WRATH_OF_THE_LICH_KING` | 2 |
| `LE_EXPANSION_CATACLYSM` | 3 |
| `LE_EXPANSION_MISTS_OF_PANDARIA` | 4 |
| `LE_EXPANSION_WARLORDS_OF_DRAENOR` | 5 |
| `LE_EXPANSION_LEGION` | 6 |
| `LE_EXPANSION_BATTLE_FOR_AZEROTH` | 7 |
| `LE_EXPANSION_SHADOWLANDS` | 8 |
| `LE_EXPANSION_DRAGONFLIGHT` | 9 |
| `LE_EXPANSION_WAR_WITHIN` | 10 |
| `LE_EXPANSION_MIDNIGHT` | 11 |

Pair with `GetClassicExpansionLevel` / `ClassicExpansionAt*` for
expansion-gated code paths.

### `LE_PARTY_CATEGORY_*`

The `groupType` values for [`IsInGroup`](#isingroupgrouptype) and
[`IsInRaid`](#isinraidgrouptype):

| Constant | Value |
|----------|-------|
| `LE_PARTY_CATEGORY_HOME` | 1 |
| `LE_PARTY_CATEGORY_INSTANCE` | 2 |

---

## Behavioral extensions

WrathClassicAPI changes how some existing parts of the game behave,
without changing any function's signature. Existing callers see the new
behavior automatically.

### `GetItemInfo` — auto cache warmup

3.3.5's stock `GetItemInfo` returns nil on cache misses and does NOT
trigger a network query — addons that want fresh item data had to
roll their own warmup. We hook `Script_GetItemInfo` so a cache miss
now kicks off `SMSG_ITEM_QUERY_SINGLE` transparently; the original
still returns nil this call, but subsequent calls return data and
`GET_ITEM_INFO_RECEIVED` fires when the response arrives. Same shape
as modern WoW (5.4+).

### `GameTooltip:SetSpellByID` — works for unknown spells

`SetSpellByID` shows a tooltip for any spell ID, including spells you
don't know and spells the spellbook doesn't list (profession recipes,
item-granted spells). For a spell you don't know, the tooltip has no
player-specific lines such as the cooldown remaining.

```lua
-- Works for any valid spellID, even if the player hasn't learned it:
GameTooltip:SetOwner(UIParent, "ANCHOR_PRELOAD")
GameTooltip:SetSpellByID(2657)  -- Smelt Copper — populates even on a non-miner
GameTooltip:Show()
```

### `GetCursorInfo` — spellID for a spell

When the cursor holds a spell, `GetCursorInfo` returns two more values
after `"spell", spellIndex, bookType`: the `spellID`, then `baseSpellID`,
which is always `nil` because no spell overrides another. A companion
(`"companion", index, "CRITTER"` or `"MOUNT"`) and every other cursor
type return the same values as before.

```lua
local kind, index, bookType, spellID = GetCursorInfo()
if kind == "spell" then
    print("dragging " .. GetSpellInfo(spellID))
end
```

### Copy and paste keep every character

Ctrl+C, Ctrl+X and Ctrl+V in edit boxes, and `CopyToClipboard`, keep
every character, whatever the language of Windows: Cyrillic, Chinese,
Korean, accented letters and symbols copy and paste as they are, not as
`?`.

---

## Argument shapes

### `itemLocation`

Accepted forms for any `C_Item.*` call without the `ByID` suffix — an
`ItemLocation` object or a plain table with the same fields, or an item
GUID string:

```lua
{ equipmentSlotIndex = N }        -- character-pane slot, 1..19
{ bagID = 0, slotIndex = N }      -- backpack slot, 1..16
{ bagID = 1..4, slotIndex = N }   -- equipped bag, slot 1..bag size
{ bagID = -2, slotIndex = N }     -- keyring, 1..32
{ bagID = -1, slotIndex = N }     -- bank, 1..28 (bank open)
{ bagID = 5..11, slotIndex = N }  -- bank bag, slot 1..bag size (bank open)
"0xHHHHHHHHLLLLLLLL"              -- item GUID string (with or without "0x" prefix)
```

Bank slots resolve only while the bank window is open. A GUID of something
other than an item resolves to no item.

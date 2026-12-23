-- Backport of Blizzard_FrameXMLUtil/ItemUtil.lua to 3.3.5a / Lua 5.1: the
-- ItemUtil table and ItemTransmogInfoMixin.
--
-- Differences from the modern source:
--   - ItemButtonUtil and ItemUtil.DoesAnyItemSlotMatchItemContext, which
--     reads it, are left out.
--   - ItemUtil.GetItemDetails has no currency path: this client's currencies
--     are items, with item links.

ItemUtil = {};
function ItemUtil.GetItemDetails(itemLink, quantity)
	local itemName, itemRarity, itemTexture, _;
	itemName, itemLink, itemRarity, _, _, _, _, _, _, itemTexture = C_Item.GetItemInfo(itemLink);
	return itemName, itemTexture, quantity, itemRarity, itemLink;
end

function ItemUtil.GetItemHyperlink(itemID)
	return select(2, C_Item.GetItemInfo(itemID));
end

function ItemUtil.PickupBagItem(itemLocation)
	local bag, slot = itemLocation:GetBagAndSlot();
	if bag and slot then
		C_Container.PickupContainerItem(bag, slot);
	end
end

function ItemUtil.GetCraftingReagentCount(itemID, characterInventoryOnly)
	local includeBank = true;
	local includeUses = false;
	local includeReagentBank = true;
	local includeAccountBank = not characterInventoryOnly;
	return C_Item.GetItemCount(itemID, includeBank, includeUses, includeReagentBank, includeAccountBank);
end

function ItemUtil.IterateBagSlots(bag, callback)
	-- Only includes the backpack and held bag slots.
	for slot = 1, ContainerFrame_GetContainerNumSlots(bag) do
		local itemLocation = ItemLocation:CreateFromBagAndSlot(bag, slot);
		if C_Item.DoesItemExist(itemLocation) then
			if callback(itemLocation) then
				return true;
			end
		end
	end
	return false;
end

function ItemUtil.IterateInventorySlots(firstSlot, lastSlot, callback)
	for slot = firstSlot, lastSlot do
		local itemLocation = ItemLocation:CreateFromEquipmentSlot(slot);
		if C_Item.DoesItemExist(itemLocation) then
			if callback(itemLocation) then
				return;
			end
		end
	end
end

function ItemUtil.IteratePlayerInventory(callback)
	-- Only includes the backpack and held bag slots.
	for bag = Enum.BagIndex.Backpack, NUM_TOTAL_BAG_FRAMES do
		if ItemUtil.IterateBagSlots(bag, callback) then
			return true;
		end
	end

	return false;
end

function ItemUtil.IteratePlayerInventoryAndEquipment(callback)
	local found = ItemUtil.IteratePlayerInventory(callback);
	if not found then
		ItemUtil.IterateInventorySlots(INVSLOT_FIRST_EQUIPPED, INVSLOT_LAST_EQUIPPED, callback);
	end
end

function ItemUtil.FilterOwnedItems(itemIDs)
	local found = {};
	ItemUtil.IteratePlayerInventory(function(itemLocation)
		local itemID = C_Item.GetItemID(itemLocation);
		TableUtil.TrySet(found, itemID);
	end);

	local filtered = {};
	for index, itemID in ipairs(itemIDs) do
		if found[itemID] then
			table.insert(filtered, itemID);
		end
	end
	return filtered;
end

function ItemUtil.CreateItemTransmogInfo(appearanceID, secondaryAppearanceID, illusionID)
	return CreateAndInitFromMixin(ItemTransmogInfoMixin, appearanceID, secondaryAppearanceID, illusionID);
end

function ItemUtil.TransformItemIDsToItems(itemIDs)
	local items = {};
	for index, itemID in ipairs(itemIDs) do
		table.insert(items, Item:CreateFromItemID(itemID));
	end
	return items;
end

function ItemUtil.TransformItemLocationsToItems(itemLocations)
	local items = {};
	for index, itemLocation in ipairs(itemLocations) do
		table.insert(items, Item:CreateFromItemLocation(itemLocation));
	end
	return items;
end

function ItemUtil.TransformItemGUIDsToItems(itemGUIDs)
	local items = {};
	for index, itemGUID in ipairs(itemGUIDs) do
		local item = Item:CreateFromItemGUID(itemGUID);
		table.insert(items, item);
	end
	return items;
end

function ItemUtil.TransformItemLocationItemsToGUIDItems(itemLocations)
	local items = {};
	for index, itemLocation in ipairs(itemLocations) do
		table.insert(items, Item:CreateFromItemLocation(itemLocation));
	end
	return items;
end

ItemTransmogInfoMixin = {};

function ItemTransmogInfoMixin:Init(appearanceID, secondaryAppearanceID, illusionID)
	self.appearanceID = appearanceID;
	self.secondaryAppearanceID = secondaryAppearanceID or Constants.Transmog.NoTransmogID;
	self.illusionID = illusionID or Constants.Transmog.NoTransmogID;
end

function ItemTransmogInfoMixin:IsEqual(itemTransmogInfo)
	if not itemTransmogInfo then
		return false;
	end
	return self.appearanceID == itemTransmogInfo.appearanceID and self.secondaryAppearanceID == itemTransmogInfo.secondaryAppearanceID and self.illusionID == itemTransmogInfo.illusionID;
end

function ItemTransmogInfoMixin:Clear()
	self.appearanceID = Constants.Transmog.NoTransmogID;
	self.secondaryAppearanceID = Constants.Transmog.NoTransmogID;
	self.illusionID = Constants.Transmog.NoTransmogID;
end

-- There is no slot info in ItemTransmogInfo so the following 3 MainHand functions must be used with correct itemTransmogInfo at call site
function ItemTransmogInfoMixin:ConfigureSecondaryForMainHand(isLegionArtifact)
	if isLegionArtifact then
		self.secondaryAppearanceID = Constants.Transmog.MainHandTransmogIsPairedWeapon;
	else
		self.secondaryAppearanceID = Constants.Transmog.MainHandTransmogIsIndividualWeapon;
	end
end

function ItemTransmogInfoMixin:IsMainHandIndividualWeapon()
	return self.secondaryAppearanceID == Constants.Transmog.MainHandTransmogIsIndividualWeapon;
end

function ItemTransmogInfoMixin:IsMainHandPairedWeapon()
	-- paired weapon can be value Constants.Transmog.MainHandTransmogIsPairedWeapon or greater
	return not self:IsMainHandIndividualWeapon();
end

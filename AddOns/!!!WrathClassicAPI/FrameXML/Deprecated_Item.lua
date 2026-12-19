-- The item globals 3.80 keeps as aliases of C_Item
-- (Blizzard_DeprecatedItemScript's Deprecated_ItemScript.lua) that 3.3.5 does
-- not have. The globals 3.3.5 has (GetItemCount, IsUsableItem,
-- GetItemQualityColor, ...) keep their own shape.

GetItemClassInfo = C_Item.GetItemClassInfo;
GetItemSubClassInfo = C_Item.GetItemSubClassInfo;
GetItemInventorySlotInfo = C_Item.GetItemInventorySlotInfo;
GetItemSetInfo = C_Item.GetItemSetInfo;

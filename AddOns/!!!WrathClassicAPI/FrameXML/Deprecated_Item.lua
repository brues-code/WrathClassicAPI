-- The item globals 3.80 keeps as aliases of C_Item
-- (Blizzard_DeprecatedItemScript's Deprecated_ItemScript.lua) that 3.3.5 does
-- not have. The globals 3.3.5 has (GetItemCount, IsUsableItem,
-- GetItemQualityColor, ...) keep their own shape.

GetItemInfoInstant = C_Item.GetItemInfoInstant;
GetDetailedItemLevelInfo = C_Item.GetDetailedItemLevelInfo;
GetItemClassInfo = C_Item.GetItemClassInfo;
GetItemSubClassInfo = C_Item.GetItemSubClassInfo;
GetItemInventorySlotInfo = C_Item.GetItemInventorySlotInfo;
GetItemSetInfo = C_Item.GetItemSetInfo;
ActionBindsItem = C_Item.ActionBindsItem;
ConfirmOnUse = C_Item.ConfirmOnUse;
ConfirmNoRefundOnUse = C_Item.ConfirmNoRefundOnUse;

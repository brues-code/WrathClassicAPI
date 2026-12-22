-- The action bar globals 3.80 keeps as wrappers of C_ActionBar
-- (Blizzard_DeprecatedActionBar's Deprecated_ActionBar.lua) that 3.3.5 does
-- not have. The globals 3.3.5 has (HasAction, GetActionCooldown,
-- IsUsableAction, ...) keep their own shape.

function IsItemAction(actionID)
	return C_ActionBar.IsItemAction(actionID);
end

function GetActionCharges(actionID)
	local chargeInfo = C_ActionBar.GetActionCharges(actionID);
	return chargeInfo.currentCharges, chargeInfo.maxCharges, chargeInfo.cooldownStartTime, chargeInfo.cooldownDuration, chargeInfo.chargeModRate;
end

function GetBonusBarIndex()
	return C_ActionBar.GetBonusBarIndex();
end

function GetExtraBarIndex()
	return C_ActionBar.GetExtraBarIndex();
end

function GetMultiCastBarIndex()
	return C_ActionBar.GetMultiCastBarIndex();
end

function GetOverrideBarIndex()
	return C_ActionBar.GetOverrideBarIndex();
end

function GetOverrideBarSkin()
	return C_ActionBar.GetOverrideBarSkin();
end

function GetTempShapeshiftBarIndex()
	return C_ActionBar.GetTempShapeshiftBarIndex();
end

function GetVehicleBarIndex()
	return C_ActionBar.GetVehicleBarIndex();
end

function HasBonusActionBar()
	return C_ActionBar.HasBonusActionBar();
end

function HasExtraActionBar()
	return C_ActionBar.HasExtraActionBar();
end

function HasOverrideActionBar()
	return C_ActionBar.HasOverrideActionBar();
end

function HasTempShapeshiftActionBar()
	return C_ActionBar.HasTempShapeshiftActionBar();
end

function HasVehicleActionBar()
	return C_ActionBar.HasVehicleActionBar();
end

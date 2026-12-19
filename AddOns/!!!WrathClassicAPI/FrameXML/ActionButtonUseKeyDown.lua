-- ActionButtonUseKeyDown: the action-bar key bindings use their action when
-- the key is pressed while the cvar is set, and when it is released otherwise,
-- as 3.80's ActionButton.lua, PetActionBar.lua and MultiCastActionBarFrame.lua
-- have it. Each handler keeps 3.3.5's own body and adds only the cvar test:
-- the press shows the button pushed and uses it when the cvar is set; the
-- release shows it normal and uses it when the cvar is not set. Mouse clicks
-- are not changed. BonusActionButtonDown/Up call the pet handlers.

local GetCVarBool = GetCVarBool;

local function UseKeyDown()
	return GetCVarBool("ActionButtonUseKeyDown");
end

local function UseActionButton(button)
	SecureActionButton_OnClick(button, "LeftButton");
	ActionButton_UpdateState(button);
end

local function MainBarButton(id)
	if ( VehicleMenuBar:IsShown() and id <= VEHICLE_MAX_ACTIONBUTTONS ) then
		return _G["VehicleMenuBarActionButton"..id];
	elseif ( BonusActionBarFrame:IsShown() ) then
		return _G["BonusActionButton"..id];
	end
	return _G["ActionButton"..id];
end

local function ButtonDown(button)
	if ( button:GetButtonState() == "NORMAL" ) then
		button:SetButtonState("PUSHED");
	end
	if ( UseKeyDown() ) then
		UseActionButton(button);
	end
end

local function ButtonUp(button)
	if ( button:GetButtonState() == "PUSHED" ) then
		button:SetButtonState("NORMAL");
		if ( UseKeyDown() ) then
			ActionButton_UpdateState(button);
		else
			UseActionButton(button);
		end
	end
end

function ActionButtonDown(id)
	ButtonDown(MainBarButton(id));
end

function ActionButtonUp(id)
	ButtonUp(MainBarButton(id));
end

function MultiActionButtonDown(bar, id)
	ButtonDown(_G[bar.."Button"..id]);
end

function MultiActionButtonUp(bar, id)
	ButtonUp(_G[bar.."Button"..id]);
end

function MultiCastActionButtonDown(id)
	ButtonDown(_G["MultiCastActionButton"..id]);
end

function MultiCastActionButtonUp(id)
	ButtonUp(_G["MultiCastActionButton"..id]);
	MultiCastFlyoutFrame_Hide(MultiCastFlyoutFrame, true);
end

function PetActionButtonDown(id)
	local button = _G["PetActionButton"..id];
	if ( button:GetButtonState() == "NORMAL" ) then
		button:SetButtonState("PUSHED");
	end
	if ( UseKeyDown() ) then
		CastPetAction(id);
	end
end

function PetActionButtonUp(id)
	local button = _G["PetActionButton"..id];
	if ( button:GetButtonState() == "PUSHED" ) then
		button:SetButtonState("NORMAL");
		if ( not UseKeyDown() ) then
			CastPetAction(id);
		end
	end
end

-- Countdown numbers on the stock action bars, as the later clients set them
-- up: they follow the countdownForCooldowns CVar. Every other Cooldown hides
-- its numbers unless it asks for them.

local countdownForCooldownsCVarName = "countdownForCooldowns";

-- The action buttons whose cooldown has updated, so a CVar change reaches
-- the ones that can be showing numbers.
local actionButtons = setmetatable({}, { __mode = "k" });

function ActionButton_UpdateCooldownNumberHidden(actionButton)
	local cooldown = actionButton.cooldown or _G[actionButton:GetName().."Cooldown"];
	if cooldown then
		cooldown:SetHideCountdownNumbers(not GetCVarBool(countdownForCooldownsCVarName));
	end
end

hooksecurefunc("ActionButton_UpdateCooldown", function(self)
	actionButtons[self] = true;
	ActionButton_UpdateCooldownNumberHidden(self);
end);

local function OnCVarSet(name)
	if type(name) == "string" and name:lower() == countdownForCooldownsCVarName:lower() then
		for actionButton in pairs(actionButtons) do
			ActionButton_UpdateCooldownNumberHidden(actionButton);
		end
	end
end

hooksecurefunc("SetCVar", OnCVarSet);
hooksecurefunc(C_CVar, "SetCVar", OnCVarSet);

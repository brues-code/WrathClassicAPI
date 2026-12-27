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
		local shouldBeHidden = CVarCallbackRegistry:GetCVarValueBool(countdownForCooldownsCVarName) ~= true;
		cooldown:SetHideCountdownNumbers(shouldBeHidden);
	end
end

hooksecurefunc("ActionButton_UpdateCooldown", function(self)
	actionButtons[self] = true;
	ActionButton_UpdateCooldownNumberHidden(self);
end);

CVarCallbackRegistry:SetCVarCachable(countdownForCooldownsCVarName);
CVarCallbackRegistry:RegisterCallback(countdownForCooldownsCVarName, function()
	for actionButton in pairs(actionButtons) do
		ActionButton_UpdateCooldownNumberHidden(actionButton);
	end
end);

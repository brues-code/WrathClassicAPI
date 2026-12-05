-- Countdown numbers on the stock frames, as the later clients set them up:
-- the action bars follow the countdownForCooldowns CVar, and the target,
-- focus and target-of-target aura icons and the death knight runes never
-- show them. Every other Cooldown shows them unless it hides them.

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

local function HideCountdownNumbers(name)
	local cooldown = _G[name];
	if cooldown then
		cooldown:SetHideCountdownNumbers(true);
		return true;
	end
end

-- The target and focus frames create their aura icons as they need them.
local auraIconsDone = {};

hooksecurefunc("TargetFrame_UpdateAuras", function(self)
	local frameName = self:GetName();
	for _, auraType in ipairs({ "Buff", "Debuff" }) do
		local prefix = frameName..auraType;
		local i = (auraIconsDone[prefix] or 0) + 1;
		while HideCountdownNumbers(prefix..i.."Cooldown") do
			auraIconsDone[prefix] = i;
			i = i + 1;
		end
	end
end);

for _, frameName in ipairs({ "TargetFrameToT", "FocusFrameToT" }) do
	for i = 1, 4 do
		HideCountdownNumbers(frameName.."Debuff"..i.."Cooldown");
	end
end

for i = 1, 6 do
	HideCountdownNumbers("RuneButtonIndividual"..i.."Cooldown");
end

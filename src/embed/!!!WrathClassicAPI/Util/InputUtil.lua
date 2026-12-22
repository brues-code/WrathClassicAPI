-- Backport of the cursor functions of retail's Blizzard_SharedXML/InputUtil.lua,
-- verbatim. The rest of retail's InputUtil needs API this client does not have.

InputUtil = {};

function InputUtil.GetCursorPosition(parent)
	local x, y = GetCursorPosition();
	local scale = parent:GetEffectiveScale();
	return x / scale, y / scale;
end

function InputUtil.GetCursorDelta(parent)
	local x, y = GetCursorDelta();
	local scale = parent:GetEffectiveScale();
	return x / scale, y / scale;
end

-- 3.80's Blizzard_UIParent/Shared/UIParent.lua: the cursor's move in
-- UIParent's units, which its OrbitCameraMixin reads.
function GetScaledCursorDelta()
	local uiScale = UIParent:GetEffectiveScale();
	local x, y = GetCursorDelta();
	return x / uiScale, y / uiScale;
end

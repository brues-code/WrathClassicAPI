-- The soft-targeting pages in Interface Options: Interact Key and Action
-- Targeting, one control for each soft-targeting cvar.
--
-- The pages are plain 3.3.5 option panels (InterfaceOptions_AddCategory),
-- each a scroll frame of checkboxes, dropdowns and number boxes. A control
-- writes its cvar when the player uses it, as retail's settings do: Okay and
-- Cancel change nothing, and Defaults puts back each cvar's default.
--
-- The soft-target enable cvars (0 off, 1 gamepad, 2 keyboard and mouse, 3
-- always) show as one checkbox each: on is 2 or 3, and the box writes 3 or
-- 0. "Show Target Tooltip" sets the enemy and interact tooltips together,
-- as retail's box does.

local L = {
	INTERACT_KEY = "Interact Key",
	ACTION_TARGETING = "Action Targeting",

	ENABLE_INTERACT = "Enable Interact Key",
	ENABLE_INTERACT_TOOLTIP = "Allows you to interact with NPCs and objects using a keypress.",
	INTERACT_DIRECTION = "Interact Direction",
	INTERACT_DIRECTION_TOOLTIP = "Where an NPC or object must be for the Interact Key to pick it. The direction is the camera's, not your character's.",
	INTERACT_RANGE = "Interact Range",
	RANGE_TOOLTIP = "The maximum distance in yards.",
	STRICT_INTERACT_RANGE = "Strict Interact Range",
	STRICT_INTERACT_RANGE_TOOLTIP = "Never picks an NPC or object past the interact range. When this is off, one that you can use now is picked also when it is farther away.",
	INTERACT_ICON = "Show Interact Icon",
	INTERACT_ICON_TOOLTIP = "Shows an icon over the NPC or object that the Interact Key uses.",
	ALWAYS_SHOW_NAMEPLATE = "Always Show Nameplate",
	INTERACT_NAMEPLATE_TOOLTIP = "Keeps the nameplate of the unit that the Interact Key uses when friendly nameplates are turned off.",
	TARGET_TOOLTIP = "Show Target Tooltip",
	TARGET_TOOLTIP_TOOLTIP = "Shows the tooltip of the soft enemy and of the object that the Interact Key uses, without needing to mouse over it.",
	ALL_SOFT_TARGET_ICONS = "Icons for All Soft Targets",
	LOW_PRIORITY_ICONS = "Show Low Priority Icons",
	LOW_PRIORITY_ICONS_TOOLTIP = "Also shows an icon over a unit that you can do nothing with, such as a party member. The icon is the normal pointer.",
	ICON_SIZE = "Icon Size",
	ICON_SIZE_TOOLTIP = "The size of the interact, enemy and friend icons on nameplates. 0 shows no icons on nameplates.",

	ENEMIES = "Enemies",
	ENABLE_ACTION_TARGETING = "Enable Action Targeting",
	ENABLE_ACTION_TARGETING_TOOLTIP = "A targeting system that dynamically targets enemies based on where you're looking. Works alongside the standard targeting system.",
	ENEMY_DIRECTION = "Enemy Direction",
	UNIT_DIRECTION_TOOLTIP = "Where a unit must be for action targeting to pick it. The direction is the camera's, not your character's.",
	ENEMY_RANGE = "Enemy Range",
	ENEMY_ICON = "Show Enemy Icon",
	ENEMY_ICON_TOOLTIP = "Shows an icon over the enemy that action targeting picks.",

	FRIENDS = "Friends",
	FRIEND_TARGETING = "Enable Friendly Action Targeting",
	FRIEND_TARGETING_TOOLTIP = "Picks the nearest friendly unit where you are looking. When you have no target, your helpful spells go to it.",
	FRIEND_DIRECTION = "Friend Direction",
	FRIEND_RANGE = "Friend Range",
	FRIEND_ICON = "Show Friend Icon",
	FRIEND_ICON_TOOLTIP = "Shows an icon over the friendly unit that friendly action targeting picks.",
	FRIEND_NAMEPLATE_TOOLTIP = "Keeps the nameplate of the friendly unit that friendly action targeting picks when friendly nameplates are turned off.",

	WHEN_YOU_HAVE_A_TARGET = "When You Have a Target",
	KEEP_ACTION_TARGETING = "Keep Action Targeting",
	KEEP_ACTION_TARGETING_TOOLTIP = "Action targeting still picks enemies and friends while you have a target that you chose. With the last choice, the target that you attack can also be the soft enemy.",
	KEEP_ACTION_TARGETING_ALWAYS = "On, also for the target you attack",
	PREFER_YOUR_TARGET = "Prefer Your Target",
	PREFER_YOUR_TARGET_TOOLTIP = "When the target that you chose can be picked, action targeting picks it. The last choice also counts a target that your spell set. When this is off, it always picks the best unit.",
	PREFER_YOUR_TARGET_CHOSEN = "The target you chose",
	PREFER_YOUR_TARGET_SPELLS = "Also targets your spells set",
	LOOSE_TARGET_FOLLOWS = "Loose Target Follows",
	LOOSE_TARGET_FOLLOWS_TOOLTIP = "A target that action targeting set changes with the soft enemy or the soft friend. A target that you chose stays.",
	LOOSE_TARGET_FOLLOWS_NONE = "Nothing",
	LOOSE_TARGET_FOLLOWS_ENEMY = "Soft enemy",
	LOOSE_TARGET_FOLLOWS_FRIEND = "Soft friend",

	TARGETS_THE_GAME_SETS = "Targets the Game Sets",
	TARGET_AUTO_ENEMY = "Target From Harmful Spells",
	TARGET_AUTO_ENEMY_TOOLTIP = "When your harmful spell lands on the soft enemy, that unit becomes your target.",
	TARGET_AUTO_FRIEND = "Target From Helpful Spells",
	TARGET_AUTO_FRIEND_TOOLTIP = "When your helpful spell lands on the soft friend, that unit becomes your target.",
	TARGET_ENEMY_ATTACKER = "Target Enemies That Attack You",
	TARGET_ENEMY_ATTACKER_TOOLTIP = "A unit whose attack or harmful spell hits you becomes your target. A target that you chose stays.",
	TARGET_AUTO_LOCK = "Lock Targets the Game Sets",
	TARGET_AUTO_LOCK_TOOLTIP = "A target from Target Enemies That Attack You or from the Interact Key is locked, like a target that you chose.",

	TARGET_PRIORITY = "Target Priority",
	COMBAT_LOCK = "Enemies in Combat",
	COMBAT_LOCK_TOOLTIP = "While you attack, these enemies count for more. When your target is one of them, Tab picks only these enemies.",
	COMBAT_LOCK_IN_COMBAT = "In combat or attacking",
	COMBAT_LOCK_ATTACKING = "In combat and attacking",
	COMBAT_LOCK_RELAXATION = "Only When One Is in Front",
	COMBAT_LOCK_RELAXATION_TOOLTIP = "Enemies in combat count for more only when one of them is in front of the camera.",
	PVP_PRIORITY = "PvP Priority",
	PVP_PRIORITY_TOOLTIP = "In a duel, in free-for-all PvP, or on a battleground, these units count for much more.",
	PVP_PRIORITY_PLAYERS_BOSSES = "Players and bosses",
	PVP_PRIORITY_ALL = "All PvP units",
	PVP_PRIORITY_PLAYERS = "Players only",

	TAB_TARGETING = "Tab Targeting",
	SCORED_TAB = "Use Action Targeting Priority",
	SCORED_TAB_TOOLTIP = "Tab picks from the action targeting list: the soft enemy first, then the best unit that Tab has not picked yet. Reverse Tab goes back.",
	TAB_ANY_ON_SCREEN = "When No Unit Qualifies",
	TAB_ANY_ON_SCREEN_TOOLTIP = "What Tab can still pick when no unit qualifies. When this is off, the target stays.",
	TAB_ANY_IGNORE_COMBAT = "Any enemy in range",
	TAB_ANY_OUT_OF_RANGE = "Also out of range or behind you",
	TAB_CONTINUE_FROM_CLICK = "Continue From a Click",
	TAB_CONTINUE_FROM_CLICK_TOOLTIP = "After you click a unit, Tab continues from it. When this is off, Tab starts again from the best unit.",
	TAB_IGNORE_WINDOW = "Ignore Game Targets For",
	TAB_IGNORE_WINDOW_TOOLTIP = "Milliseconds. For this time after the game sets your target, Tab does not continue from that target.",
	TAB_PVP_LOCK = "PvP Lock",
	TAB_PVP_LOCK_TOOLTIP = "When PvP Priority is All PvP Units and your target is a PvP unit, Tab picks only PvP units.",

	TARGET_TOOLTIPS = "Target Tooltips",
	TOOLTIP_INTERACT = "Soft Interact Tooltip",
	TOOLTIP_INTERACT_TOOLTIP = "Shows the tooltip of the object that the Interact Key uses, while the mouse is over nothing.",
	TOOLTIP_TARGET = "Target Tooltip",
	TOOLTIP_TARGET_TOOLTIP = "Shows the tooltip of your target, while the mouse is over nothing.",
	TOOLTIP_ENEMY = "Soft Enemy Tooltip",
	TOOLTIP_ENEMY_TOOLTIP = "Shows the tooltip of the soft enemy, while the mouse is over nothing.",
	TOOLTIP_FRIEND = "Soft Friend Tooltip",
	TOOLTIP_FRIEND_TOOLTIP = "Shows the tooltip of the soft friend, while the mouse is over nothing.",
	TOOLTIP_DURATION = "Tooltip Duration",
	TOOLTIP_DURATION_TOOLTIP = "Milliseconds until a target tooltip fades. 0 keeps it.",

	DIRECTION_FRONT = "Directly in front",
	DIRECTION_CONE = "Within 18 degrees",
	DIRECTION_ANY = "Any direction",
	CHOICE_OFF = "Off",
	CHOICE_ON = "On",
};

local ARC_CHOICES = {
	{ 0, L.DIRECTION_FRONT },
	{ 1, L.DIRECTION_CONE },
	{ 2, L.DIRECTION_ANY },
};

local FORCE_CHOICES = {
	{ 0, L.LOOSE_TARGET_FOLLOWS_NONE },
	{ 1, L.LOOSE_TARGET_FOLLOWS_ENEMY },
	{ 2, L.LOOSE_TARGET_FOLLOWS_FRIEND },
};

local WITH_LOCKED_CHOICES = {
	{ 0, L.CHOICE_OFF },
	{ 1, L.CHOICE_ON },
	{ 2, L.KEEP_ACTION_TARGETING_ALWAYS },
};

local MATCH_LOCKED_CHOICES = {
	{ 0, L.CHOICE_OFF },
	{ 1, L.PREFER_YOUR_TARGET_CHOSEN },
	{ 2, L.PREFER_YOUR_TARGET_SPELLS },
};

local COMBAT_LOCK_CHOICES = {
	{ 0, L.CHOICE_OFF },
	{ 1, L.COMBAT_LOCK_IN_COMBAT },
	{ 2, L.COMBAT_LOCK_ATTACKING },
};

local PVP_PRIORITY_CHOICES = {
	{ 0, L.CHOICE_OFF },
	{ 1, L.PVP_PRIORITY_PLAYERS_BOSSES },
	{ 2, L.PVP_PRIORITY_ALL },
	{ 3, L.PVP_PRIORITY_PLAYERS },
};

local ANY_ON_SCREEN_CHOICES = {
	{ 0, L.CHOICE_OFF },
	{ 1, L.TAB_ANY_IGNORE_COMBAT },
	{ 2, L.TAB_ANY_OUT_OF_RANGE },
};

local ROW_INDENT = 16;
local CHILD_INDENT = 20;
local VALUE_X = 260;

local controlCount = 0;
local function NextName()
	controlCount = controlCount + 1;
	return "WrathClassicAPIOptionsControl"..controlCount;
end

local function CVarNumber(cvar)
	return tonumber(GetCVar(cvar)) or 0;
end

local function CVarBool(cvar)
	return CVarNumber(cvar) ~= 0;
end

local function ShowTooltip(self)
	if ( self.tooltipText ) then
		GameTooltip:SetOwner(self, "ANCHOR_RIGHT");
		GameTooltip:SetText(self.tooltipText, nil, nil, nil, nil, 1);
	end
end

local function HideTooltip()
	GameTooltip:Hide();
end

local function SetLabelEnabled(label, enabled)
	local color = enabled and HIGHLIGHT_FONT_COLOR or GRAY_FONT_COLOR;
	label:SetTextColor(color.r, color.g, color.b);
end

-- ---------------------------------------------------------------------------
-- Pages
-- ---------------------------------------------------------------------------

local Page = {};
Page.__index = Page;

local function CreatePage(name)
	local panel = CreateFrame("Frame", nil, UIParent);
	panel:Hide();
	panel.name = name;

	local scroll = CreateFrame("ScrollFrame", NextName(), panel, "UIPanelScrollFrameTemplate");
	scroll:SetPoint("TOPLEFT", 0, -4);
	scroll:SetPoint("BOTTOMRIGHT", -28, 4);
	local content = CreateFrame("Frame", nil, scroll);
	content:SetWidth(1);
	content:SetHeight(1);
	scroll:SetScrollChild(content);
	scroll:SetScript("OnSizeChanged", function(_, width)
		content:SetWidth(width);
	end);

	local title = content:CreateFontString(nil, "ARTWORK", "GameFontNormalLarge");
	title:SetPoint("TOPLEFT", ROW_INDENT, -12);
	title:SetText(name);

	local page = setmetatable({ panel = panel, content = content, controls = {}, cvars = {}, y = -44 }, Page);
	panel.okay = function() end;
	panel.cancel = function() end;
	panel.refresh = function() page:Refresh(); end;
	panel.default = function()
		for _, cvar in ipairs(page.cvars) do
			SetCVar(cvar, GetCVarDefault(cvar));
		end
	end;
	return page;
end

function Page:Finish()
	self.content:SetHeight(-self.y + 16);
	InterfaceOptions_AddCategory(self.panel);
end

function Page:Refresh()
	for _, control in ipairs(self.controls) do
		control.Refresh();
		if ( control.enabledIf ) then
			control.SetEnabled(control.enabledIf());
		end
	end
end

function Page:Track(control, cvars, enabledIf)
	control.enabledIf = enabledIf;
	tinsert(self.controls, control);
	for _, cvar in ipairs(cvars) do
		tinsert(self.cvars, cvar);
	end
	return control;
end

function Page:AddHeader(text)
	self.y = self.y - 10;
	local header = self.content:CreateFontString(nil, "ARTWORK", "GameFontNormal");
	header:SetPoint("TOPLEFT", ROW_INDENT, self.y);
	header:SetText(text);
	self.y = self.y - 22;
end

-- A checkbox for `get` / `set`, which read and write the cvars it lists.
function Page:AddCheckbox(label, tooltip, cvars, get, set, enabledIf)
	local page = self;
	local check = CreateFrame("CheckButton", NextName(), self.content, "InterfaceOptionsCheckButtonTemplate");
	check:SetPoint("TOPLEFT", ROW_INDENT + (enabledIf and CHILD_INDENT or 0), self.y);
	local text = _G[check:GetName().."Text"];
	text:SetText(label);
	check.tooltipText = tooltip;
	check:SetScript("OnClick", function(button)
		local checked = button:GetChecked() and true or false;
		PlaySound(checked and "igMainMenuOptionCheckBoxOn" or "igMainMenuOptionCheckBoxOff");
		set(checked);
		page:Refresh();
	end);
	self.y = self.y - 28;
	return self:Track({
		Refresh = function() check:SetChecked(get()); end,
		SetEnabled = function(enabled)
			if ( enabled ) then check:Enable(); else check:Disable(); end
			SetLabelEnabled(text, enabled);
		end,
	}, cvars, enabledIf);
end

function Page:AddCVarCheckbox(cvar, label, tooltip, enabledIf)
	return self:AddCheckbox(label, tooltip, { cvar },
		function() return CVarBool(cvar); end,
		function(checked) SetCVar(cvar, checked and "1" or "0"); end,
		enabledIf);
end

-- The soft-target enable cvars: 2 and 3 are on (this client has no gamepad).
function Page:AddSoftTargetCheckbox(cvar, label, tooltip)
	return self:AddCheckbox(label, tooltip, { cvar },
		function() return CVarNumber(cvar) >= 2; end,
		function(checked) SetCVar(cvar, checked and "3" or "0"); end);
end

function Page:AddLabel(label, enabledIf)
	local text = self.content:CreateFontString(nil, "ARTWORK", "GameFontHighlight");
	text:SetPoint("TOPLEFT", ROW_INDENT + (enabledIf and CHILD_INDENT or 0) + 4, self.y - 8);
	text:SetText(label);
	return text;
end

-- `choices` is a list of { value, text }.
function Page:AddDropdown(cvar, label, tooltip, choices, enabledIf)
	local page = self;
	local text = self:AddLabel(label, enabledIf);
	local dropdown = CreateFrame("Frame", NextName(), self.content, "UIDropDownMenuTemplate");
	dropdown:SetPoint("TOPLEFT", VALUE_X - 16, self.y);
	UIDropDownMenu_SetWidth(dropdown, 200);
	dropdown.tooltipText = tooltip;
	dropdown:EnableMouse(true);
	dropdown:SetScript("OnEnter", ShowTooltip);
	dropdown:SetScript("OnLeave", HideTooltip);

	local function TextFor(value)
		for _, choice in ipairs(choices) do
			if ( choice[1] == value ) then
				return choice[2];
			end
		end
		return tostring(value);
	end

	local function OnSelect(button)
		SetCVar(cvar, button.value);
		page:Refresh();
	end

	UIDropDownMenu_Initialize(dropdown, function()
		local current = CVarNumber(cvar);
		for _, choice in ipairs(choices) do
			local info = UIDropDownMenu_CreateInfo();
			info.text = choice[2];
			info.value = choice[1];
			info.checked = current == choice[1];
			info.func = OnSelect;
			UIDropDownMenu_AddButton(info);
		end
	end);

	self.y = self.y - 34;
	return self:Track({
		Refresh = function()
			UIDropDownMenu_SetText(dropdown, TextFor(CVarNumber(cvar)));
		end,
		SetEnabled = function(enabled)
			if ( enabled ) then UIDropDownMenu_EnableDropDown(dropdown); else UIDropDownMenu_DisableDropDown(dropdown); end
			SetLabelEnabled(text, enabled);
		end,
	}, { cvar }, enabledIf);
end

-- A box for a whole number; Enter or leaving the box writes it.
function Page:AddNumberBox(cvar, label, tooltip, enabledIf)
	local text = self:AddLabel(label, enabledIf);
	local box = CreateFrame("EditBox", NextName(), self.content, "InputBoxTemplate");
	box:SetPoint("TOPLEFT", VALUE_X + 8, self.y - 3);
	box:SetWidth(70);
	box:SetHeight(20);
	box:SetAutoFocus(false);
	box:SetNumeric(true);
	box:SetMaxLetters(6);
	box.tooltipText = tooltip;
	box:SetScript("OnEnter", ShowTooltip);
	box:SetScript("OnLeave", HideTooltip);

	local function Refresh()
		box:SetText(tostring(CVarNumber(cvar)));
	end
	box:SetScript("OnEnterPressed", function(self)
		self:ClearFocus();
	end);
	box:SetScript("OnEscapePressed", function(self)
		Refresh();
		self:ClearFocus();
	end);
	box:SetScript("OnEditFocusLost", function(self)
		self:HighlightText(0, 0);
		local value = tonumber(self:GetText());
		if ( value ) then
			SetCVar(cvar, value);
		end
		Refresh();
	end);

	self.y = self.y - 30;
	return self:Track({
		Refresh = Refresh,
		SetEnabled = function(enabled)
			box:EnableMouse(enabled);
			if ( not enabled ) then box:ClearFocus(); end
			box:SetAlpha(enabled and 1 or 0.5);
			SetLabelEnabled(text, enabled);
		end,
	}, { cvar }, enabledIf);
end

-- ---------------------------------------------------------------------------
-- Interact Key
-- ---------------------------------------------------------------------------

do
	local page = CreatePage(L.INTERACT_KEY);

	page:AddSoftTargetCheckbox("SoftTargetInteract", L.ENABLE_INTERACT, L.ENABLE_INTERACT_TOOLTIP);
	page:AddDropdown("SoftTargetInteractArc", L.INTERACT_DIRECTION, L.INTERACT_DIRECTION_TOOLTIP, ARC_CHOICES);
	page:AddNumberBox("SoftTargetInteractRange", L.INTERACT_RANGE, L.RANGE_TOOLTIP);
	page:AddCVarCheckbox("SoftTargetInteractRangeIsHard", L.STRICT_INTERACT_RANGE, L.STRICT_INTERACT_RANGE_TOOLTIP);
	page:AddCVarCheckbox("SoftTargetIconInteract", L.INTERACT_ICON, L.INTERACT_ICON_TOOLTIP);
	page:AddCVarCheckbox("SoftTargetNameplateInteract", L.ALWAYS_SHOW_NAMEPLATE, L.INTERACT_NAMEPLATE_TOOLTIP);
	page:AddCheckbox(L.TARGET_TOOLTIP, L.TARGET_TOOLTIP_TOOLTIP, { "SoftTargetTooltipEnemy", "SoftTargetTooltipInteract" },
		function()
			return CVarBool("SoftTargetTooltipEnemy") and CVarBool("SoftTargetTooltipInteract");
		end,
		function(checked)
			SetCVar("SoftTargetTooltipEnemy", checked and "1" or "0");
			SetCVar("SoftTargetTooltipInteract", checked and "1" or "0");
		end);

	page:AddHeader(L.ALL_SOFT_TARGET_ICONS);
	page:AddCVarCheckbox("SoftTargetLowPriorityIcons", L.LOW_PRIORITY_ICONS, L.LOW_PRIORITY_ICONS_TOOLTIP);
	page:AddNumberBox("SoftTargetNameplateSize", L.ICON_SIZE, L.ICON_SIZE_TOOLTIP);

	page:Finish();
end

-- ---------------------------------------------------------------------------
-- Action Targeting
-- ---------------------------------------------------------------------------

do
	local page = CreatePage(L.ACTION_TARGETING);

	page:AddHeader(L.ENEMIES);
	page:AddSoftTargetCheckbox("SoftTargetEnemy", L.ENABLE_ACTION_TARGETING, L.ENABLE_ACTION_TARGETING_TOOLTIP);
	page:AddDropdown("SoftTargetEnemyArc", L.ENEMY_DIRECTION, L.UNIT_DIRECTION_TOOLTIP, ARC_CHOICES);
	page:AddNumberBox("SoftTargetEnemyRange", L.ENEMY_RANGE, L.RANGE_TOOLTIP);
	page:AddCVarCheckbox("SoftTargetIconEnemy", L.ENEMY_ICON, L.ENEMY_ICON_TOOLTIP);

	page:AddHeader(L.FRIENDS);
	page:AddSoftTargetCheckbox("SoftTargetFriend", L.FRIEND_TARGETING, L.FRIEND_TARGETING_TOOLTIP);
	page:AddDropdown("SoftTargetFriendArc", L.FRIEND_DIRECTION, L.UNIT_DIRECTION_TOOLTIP, ARC_CHOICES);
	page:AddNumberBox("SoftTargetFriendRange", L.FRIEND_RANGE, L.RANGE_TOOLTIP);
	page:AddCVarCheckbox("SoftTargetIconFriend", L.FRIEND_ICON, L.FRIEND_ICON_TOOLTIP);
	page:AddCVarCheckbox("SoftTargetNameplateFriend", L.ALWAYS_SHOW_NAMEPLATE, L.FRIEND_NAMEPLATE_TOOLTIP);

	page:AddHeader(L.WHEN_YOU_HAVE_A_TARGET);
	page:AddDropdown("SoftTargetWithLocked", L.KEEP_ACTION_TARGETING, L.KEEP_ACTION_TARGETING_TOOLTIP, WITH_LOCKED_CHOICES);
	page:AddDropdown("SoftTargetMatchLocked", L.PREFER_YOUR_TARGET, L.PREFER_YOUR_TARGET_TOOLTIP, MATCH_LOCKED_CHOICES);
	page:AddDropdown("SoftTargetForce", L.LOOSE_TARGET_FOLLOWS, L.LOOSE_TARGET_FOLLOWS_TOOLTIP, FORCE_CHOICES);

	page:AddHeader(L.TARGETS_THE_GAME_SETS);
	page:AddCVarCheckbox("TargetAutoEnemy", L.TARGET_AUTO_ENEMY, L.TARGET_AUTO_ENEMY_TOOLTIP);
	page:AddCVarCheckbox("TargetAutoFriend", L.TARGET_AUTO_FRIEND, L.TARGET_AUTO_FRIEND_TOOLTIP);
	page:AddCVarCheckbox("TargetEnemyAttacker", L.TARGET_ENEMY_ATTACKER, L.TARGET_ENEMY_ATTACKER_TOOLTIP);
	page:AddCVarCheckbox("TargetAutoLock", L.TARGET_AUTO_LOCK, L.TARGET_AUTO_LOCK_TOOLTIP);

	page:AddHeader(L.TARGET_PRIORITY);
	page:AddDropdown("TargetPriorityCombatLock", L.COMBAT_LOCK, L.COMBAT_LOCK_TOOLTIP, COMBAT_LOCK_CHOICES);
	page:AddCVarCheckbox("TargetPriorityCombatLockContextualRelaxation", L.COMBAT_LOCK_RELAXATION, L.COMBAT_LOCK_RELAXATION_TOOLTIP);
	page:AddDropdown("TargetPriorityPvp", L.PVP_PRIORITY, L.PVP_PRIORITY_TOOLTIP, PVP_PRIORITY_CHOICES);

	-- The rest of the section only applies to the scored Tab.
	page:AddHeader(L.TAB_TARGETING);
	page:AddCVarCheckbox("TargetNearestUseNew", L.SCORED_TAB, L.SCORED_TAB_TOOLTIP);
	local function IsScoredTab() return CVarBool("TargetNearestUseNew"); end
	page:AddDropdown("TargetPriorityAllowAnyOnScreen", L.TAB_ANY_ON_SCREEN, L.TAB_ANY_ON_SCREEN_TOOLTIP, ANY_ON_SCREEN_CHOICES, IsScoredTab);
	page:AddCVarCheckbox("TargetPriorityContinueFromManualTarget", L.TAB_CONTINUE_FROM_CLICK, L.TAB_CONTINUE_FROM_CLICK_TOOLTIP, IsScoredTab);
	page:AddNumberBox("TargetPriorityAutoTargetIgnoreWindow", L.TAB_IGNORE_WINDOW, L.TAB_IGNORE_WINDOW_TOOLTIP, IsScoredTab);
	page:AddCVarCheckbox("TargetPriorityPvpLock", L.TAB_PVP_LOCK, L.TAB_PVP_LOCK_TOOLTIP, IsScoredTab);

	page:AddHeader(L.TARGET_TOOLTIPS);
	page:AddCVarCheckbox("SoftTargetTooltipInteract", L.TOOLTIP_INTERACT, L.TOOLTIP_INTERACT_TOOLTIP);
	page:AddCVarCheckbox("SoftTargetTooltipLocked", L.TOOLTIP_TARGET, L.TOOLTIP_TARGET_TOOLTIP);
	page:AddCVarCheckbox("SoftTargetTooltipEnemy", L.TOOLTIP_ENEMY, L.TOOLTIP_ENEMY_TOOLTIP);
	page:AddCVarCheckbox("SoftTargetTooltipFriend", L.TOOLTIP_FRIEND, L.TOOLTIP_FRIEND_TOOLTIP);
	page:AddNumberBox("SoftTargetTooltipDurationMs", L.TOOLTIP_DURATION, L.TOOLTIP_DURATION_TOOLTIP);

	page:Finish();
end

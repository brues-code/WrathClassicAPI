-- The WrathClassicAPI page in the AddOns tab of Interface Options: every
-- console variable the library adds, in sections, with what it does, its
-- default and its value.
--
-- A cvar's control is a check box or a dropdown when ns.CVarControls
-- (Choices.lua) names one for it, and a value box otherwise. A bitfield cvar's
-- dropdown has a check box for each bit. A control writes its cvar when used
-- (a value box on Enter or when it loses focus), as the soft-targeting pages'
-- controls do: Okay and Cancel change nothing, and Defaults puts back every
-- listed cvar's default. A value that differs from its default shows in green,
-- with a button that puts the default back. In a value box, a value with
-- control characters (a bitfield with no dropdown) shows them as \N and can't
-- be typed. The search box keeps the rows whose name or description has the
-- text in it.
--
-- The list comes from the DLL (ns.GetCVarList), and the rows are built the
-- first time the page shows, so a cvar registered after this file ran is in
-- it too.

local _, ns = ...;

local L = {
	TITLE = "WrathClassicAPI",
	DEV = "DEV",
	SUBTITLE = "Console variables that WrathClassicAPI adds. Type a value and press Enter to change one, or use /console followed by the name and the value.",
	SEARCH = "Search",
	SUMMARY = "%d settings, %d changed from the default",
	NO_MATCH = "No setting matches the search.",
	DEFAULT = "Default: %s",
	DEFAULT_EMPTY = "Default: none",
	RESET = "Reset to Default",

	CAMERA = "Camera",
	ACTION_BARS = "Action Bars",
	NAMEPLATES = "Nameplates",
	SOFT_TARGETING = "Soft Targeting",
	TARGETING = "Targeting",
	SPELLS = "Spells",
	TEXT_TO_SPEECH = "Text to Speech",
	CHARACTER_SELECT = "Character Select",
	SYSTEM = "System",
	OTHER = "Other",
};

-- In display order. A cvar goes to the first section with a prefix that its
-- name starts with (case ignored); any other cvar goes to the last one.
local SECTIONS = {
	{ name = L.CAMERA, prefixes = { "camera" } },
	{ name = L.ACTION_BARS, prefixes = { "ActionButtonUseKeyDown", "countdownForCooldowns" } },
	{ name = L.NAMEPLATES, prefixes = { "nameplate" } },
	{ name = L.SOFT_TARGETING, prefixes = { "SoftTarget" } },
	{ name = L.TARGETING, prefixes = { "Target" } },
	{ name = L.SPELLS, prefixes = { "spell" } },
	{ name = L.TEXT_TO_SPEECH, prefixes = { "TTS" } },
	{ name = L.CHARACTER_SELECT, prefixes = { "lastCharacter" } },
	{ name = L.SYSTEM, prefixes = { "EnableBlinkApplicationIcon", "enableSourceLocationLookup" } },
	{ name = L.OTHER, prefixes = {} },
};

local PAD = 16;
local HEADER_HEIGHT = 92;
local BOX_WIDTH = 120;
local DROPDOWN_WIDTH = 150;
local UNDO_SIZE = 20;
local SCROLLBAR_WIDTH = 28;
local SECTION_GAP = 14;

local GREEN = { 0.25, 1, 0.25 };

local function HasControlChars(value)
	return value:find("%c") ~= nil;
end

local function Readable(value)
	return (value:gsub("%c", function(c) return "\\"..c:byte(); end));
end

local function Current(name)
	return GetCVar(name) or "";
end

local function Default(name)
	return GetCVarDefault(name) or "";
end

local function IsOn(value)
	return (tonumber(value) or 0) ~= 0;
end

-- The text of `value` in a list of { value, text }, or the value itself.
local function ChoiceText(choices, value)
	local number = tonumber(value);
	for _, choice in ipairs(choices) do
		if ( choice[1] == number ) then
			return choice[2];
		end
	end
	return Readable(value);
end

-- Whether bit `index` (1-based, as C_CVar.GetCVarBitfield counts) is set in a
-- bitfield cvar's value: a version byte, then 6 bits to a character.
local function BitSet(value, index)
	local bit0 = index - 1;
	local byte = value:byte(floor(bit0 / 6) + 2);
	return byte ~= nil and bit.band(byte, 2 ^ (bit0 % 6)) ~= 0;
end

-- The texts of the bits set in `value`, or the list's text for none.
local function BitsText(choices, value)
	local texts = {};
	for _, choice in ipairs(choices) do
		if ( BitSet(value, choice[1]) ) then
			texts[#texts + 1] = choice[2];
		end
	end
	return #texts > 0 and table.concat(texts, ", ") or choices.none;
end

local function SameBits(choices, a, b)
	for _, choice in ipairs(choices) do
		if ( BitSet(a, choice[1]) ~= BitSet(b, choice[1]) ) then
			return false;
		end
	end
	return true;
end

local function SectionFor(name)
	local lower = name:lower();
	for _, section in ipairs(SECTIONS) do
		for _, prefix in ipairs(section.prefixes) do
			if ( lower:sub(1, #prefix) == prefix:lower() ) then
				return section;
			end
		end
	end
	return SECTIONS[#SECTIONS];
end

local function ShowTooltip(self)
	GameTooltip:SetOwner(self, "ANCHOR_RIGHT");
	GameTooltip:SetText(self.tooltipText, nil, nil, nil, nil, 1);
end

local function HideTooltip()
	GameTooltip:Hide();
end

-- ---------------------------------------------------------------------------
-- Panel and header
-- ---------------------------------------------------------------------------

local panel = CreateFrame("Frame", nil, UIParent);
panel:Hide();
panel.name = L.TITLE;

local title = panel:CreateFontString(nil, "ARTWORK", "GameFontNormalLarge");
title:SetPoint("TOPLEFT", PAD, -16);
title:SetText(L.TITLE);

local version = panel:CreateFontString(nil, "ARTWORK", "GameFontDisableSmall");
version:SetPoint("BOTTOMLEFT", title, "BOTTOMRIGHT", 6, 1);

local subtitle = panel:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall");
subtitle:SetPoint("TOPLEFT", title, "BOTTOMLEFT", 0, -8);
subtitle:SetPoint("RIGHT", -PAD, 0);
subtitle:SetJustifyH("LEFT");
subtitle:SetText(L.SUBTITLE);

local summary = panel:CreateFontString(nil, "ARTWORK", "GameFontNormalSmall");
summary:SetPoint("TOPLEFT", subtitle, "BOTTOMLEFT", 0, -6);

local search = CreateFrame("EditBox", "WrathClassicAPICVarListSearch", panel, "InputBoxTemplate");
search:SetPoint("TOPRIGHT", -PAD - 4, -14);
search:SetWidth(150);
search:SetHeight(20);
search:SetAutoFocus(false);
search:SetTextInsets(16, 0, 0, 0);

local searchIcon = search:CreateTexture(nil, "OVERLAY");
searchIcon:SetTexture("Interface\\Common\\UI-Searchbox-Icon");
searchIcon:SetWidth(14);
searchIcon:SetHeight(14);
searchIcon:SetPoint("LEFT", 0, -2);
searchIcon:SetVertexColor(0.6, 0.6, 0.6);

local searchHint = search:CreateFontString(nil, "ARTWORK", "GameFontDisableSmall");
searchHint:SetPoint("LEFT", 18, 0);
searchHint:SetText(L.SEARCH);

local divider = panel:CreateTexture(nil, "ARTWORK");
divider:SetTexture(1, 1, 1, 0.15);
divider:SetHeight(1);
divider:SetPoint("TOPLEFT", PAD, -HEADER_HEIGHT + 2);
divider:SetPoint("TOPRIGHT", -PAD, -HEADER_HEIGHT + 2);

local scroll = CreateFrame("ScrollFrame", "WrathClassicAPICVarListScroll", panel, "UIPanelScrollFrameTemplate");
scroll:SetPoint("TOPLEFT", 0, -HEADER_HEIGHT);
scroll:SetPoint("BOTTOMRIGHT", -SCROLLBAR_WIDTH, 4);
local content = CreateFrame("Frame", nil, scroll);
content:SetWidth(1);
content:SetHeight(1);
scroll:SetScrollChild(content);

local noMatch = content:CreateFontString(nil, "ARTWORK", "GameFontDisable");
noMatch:SetPoint("TOP", 0, -24);
noMatch:SetText(L.NO_MATCH);
noMatch:Hide();

-- ---------------------------------------------------------------------------
-- Rows
-- ---------------------------------------------------------------------------

local rows = {};

-- A row's control (CreateBox, CreateToggle, CreateDropdown or
-- CreateBitfieldDropdown) is a table: `Refresh(value, changed)` shows the
-- value, `DefaultText(value)` is how the default reads under it, and
-- `height` / `width` are the room it takes. `Same(a, b)`, when there, tells
-- whether two values set the control alike; otherwise they must be equal.

local function SetChanged(fontString, changed)
	if ( changed ) then
		fontString:SetTextColor(GREEN[1], GREEN[2], GREEN[3]);
	else
		fontString:SetTextColor(HIGHLIGHT_FONT_COLOR.r, HIGHLIGHT_FONT_COLOR.g, HIGHLIGHT_FONT_COLOR.b);
	end
end

local RefreshRow, UpdateSummary;

local function Changed(row)
	RefreshRow(row);
	UpdateSummary();
end

local function CreateBox(row, index)
	local box = CreateFrame("EditBox", "WrathClassicAPICVarListBox"..index, row, "InputBoxTemplate");
	box:SetPoint("TOPRIGHT", row.undo, "TOPLEFT", -8, 0);
	box:SetWidth(BOX_WIDTH);
	box:SetHeight(20);
	box:SetAutoFocus(false);
	box:SetScript("OnEnterPressed", function(self)
		self:ClearFocus();
	end);
	box:SetScript("OnEscapePressed", function(self)
		RefreshRow(row);
		self:ClearFocus();
	end);
	box:SetScript("OnEditFocusLost", function(self)
		self:HighlightText(0, 0);
		local text = self:GetText();
		if ( text ~= Readable(Current(row.name)) ) then
			SetCVar(row.name, text);
		end
		Changed(row);
	end);
	return {
		height = 20,
		width = BOX_WIDTH,
		DefaultText = Readable,
		Refresh = function(value, changed)
			box:SetText(Readable(value));
			box:SetCursorPosition(0);
			local editable = not HasControlChars(value);
			box:EnableMouse(editable);
			box:SetAlpha(editable and 1 or 0.5);
			SetChanged(box, changed);
		end,
	};
end

local function CreateToggle(row, index)
	local check = CreateFrame("CheckButton", "WrathClassicAPICVarListCheck"..index, row, "InterfaceOptionsCheckButtonTemplate");
	check:SetPoint("TOPRIGHT", row.undo, "TOPLEFT", -6, 3);
	check:SetScript("OnClick", function(self)
		local checked = self:GetChecked() and true or false;
		PlaySound(checked and "igMainMenuOptionCheckBoxOn" or "igMainMenuOptionCheckBoxOff");
		SetCVar(row.name, checked and "1" or "0");
		Changed(row);
	end);
	local onOff = ns.CVarChoices.onOff;
	return {
		height = 20,
		width = 26,
		DefaultText = function(value) return onOff[IsOn(value) and 2 or 1][2]; end,
		Refresh = function(value)
			check:SetChecked(IsOn(value));
		end,
	};
end

-- The dropdown frame and its text.
local function NewDropdown(row, index)
	local dropdown = CreateFrame("Frame", "WrathClassicAPICVarListDropDown"..index, row, "UIDropDownMenuTemplate");
	-- The template pads its art with about 16 transparent pixels on each side.
	dropdown:SetPoint("TOPRIGHT", row.undo, "TOPLEFT", 10, 3);
	UIDropDownMenu_SetWidth(dropdown, DROPDOWN_WIDTH);
	return dropdown, _G[dropdown:GetName().."Text"];
end

local function CreateDropdown(row, index, choices)
	local dropdown, text = NewDropdown(row, index);

	local function OnSelect(button)
		SetCVar(row.name, button.value);
		Changed(row);
	end
	UIDropDownMenu_Initialize(dropdown, function()
		local current = tonumber(Current(row.name));
		for _, choice in ipairs(choices) do
			local info = UIDropDownMenu_CreateInfo();
			info.text = choice[2];
			info.value = choice[1];
			info.checked = current == choice[1];
			info.func = OnSelect;
			UIDropDownMenu_AddButton(info);
		end
	end);
	return {
		height = 20,
		width = DROPDOWN_WIDTH + 22,
		DefaultText = function(value) return ChoiceText(choices, value); end,
		Refresh = function(value, changed)
			UIDropDownMenu_SetText(dropdown, ChoiceText(choices, value));
			SetChanged(text, changed);
		end,
	};
end

-- The menu stays open, and each click turns one bit on or off.
local function CreateBitfieldDropdown(row, index, choices)
	local dropdown, text = NewDropdown(row, index);

	local function OnToggle(button, _, _, checked)
		C_CVar.SetCVarBitfield(row.name, button.value, checked);
		Changed(row);
	end
	UIDropDownMenu_Initialize(dropdown, function()
		local current = Current(row.name);
		for _, choice in ipairs(choices) do
			local info = UIDropDownMenu_CreateInfo();
			info.text = choice[2];
			info.value = choice[1];
			info.checked = BitSet(current, choice[1]);
			info.keepShownOnClick = 1;
			info.func = OnToggle;
			UIDropDownMenu_AddButton(info);
		end
	end);
	return {
		height = 20,
		width = DROPDOWN_WIDTH + 22,
		DefaultText = function(value) return BitsText(choices, value); end,
		Same = function(a, b) return SameBits(choices, a, b); end,
		Refresh = function(value, changed)
			UIDropDownMenu_SetText(dropdown, BitsText(choices, value));
			SetChanged(text, changed);
		end,
	};
end

function RefreshRow(row)
	local value = Current(row.name);
	local default = Default(row.name);
	if ( row.control.Same ) then
		row.changed = not row.control.Same(value, default);
	else
		row.changed = value ~= default;
	end
	row.control.Refresh(value, row.changed);
	row.undo:SetShown(row.changed);
end

function UpdateSummary()
	local changed = 0;
	for _, row in ipairs(rows) do
		if ( row.changed ) then
			changed = changed + 1;
		end
	end
	summary:SetFormattedText(L.SUMMARY, #rows, changed);
end

local function RefreshAll()
	for _, row in ipairs(rows) do
		RefreshRow(row);
	end
	UpdateSummary();
end

local function CreateRow(index, cvar, width)
	local row = CreateFrame("Frame", nil, content);
	row.name = cvar.name;
	row.help = cvar.help:lower();
	row.section = SectionFor(cvar.name);
	row:SetWidth(width);

	row.stripe = row:CreateTexture(nil, "BACKGROUND");
	row.stripe:SetAllPoints();
	row.stripe:SetTexture(1, 1, 1, 0.04);

	local undo = CreateFrame("Button", nil, row);
	undo:SetWidth(UNDO_SIZE);
	undo:SetHeight(UNDO_SIZE);
	undo:SetPoint("TOPRIGHT", -PAD + 4, -5);
	undo:SetNormalTexture("Interface\\PaperDollInfoFrame\\UI-GearManager-Undo");
	undo:SetHighlightTexture("Interface\\Buttons\\ButtonHilight-Square", "ADD");
	undo.tooltipText = L.RESET;
	undo:SetScript("OnEnter", ShowTooltip);
	undo:SetScript("OnLeave", HideTooltip);
	undo:SetScript("OnClick", function()
		PlaySound("igMainMenuOptionCheckBoxOn");
		SetCVar(row.name, Default(row.name));
		Changed(row);
	end);
	row.undo = undo;

	local kind = ns.CVarControls[cvar.name];
	local control;
	if ( kind == "toggle" ) then
		control = CreateToggle(row, index);
	elseif ( type(kind) == "table" and kind.bitfield ) then
		control = CreateBitfieldDropdown(row, index, kind);
	elseif ( type(kind) == "table" ) then
		control = CreateDropdown(row, index, kind);
	else
		control = CreateBox(row, index);
	end
	row.control = control;

	local default = row:CreateFontString(nil, "ARTWORK", "GameFontDisableSmall");
	default:SetPoint("TOPRIGHT", undo, "TOPLEFT", -8, -control.height - 3);
	default:SetJustifyH("RIGHT");
	local defaultValue = Default(cvar.name);
	if ( defaultValue == "" ) then
		default:SetText(L.DEFAULT_EMPTY);
	else
		default:SetFormattedText(L.DEFAULT, control.DefaultText(defaultValue));
	end

	local name = row:CreateFontString(nil, "ARTWORK", "GameFontHighlight");
	name:SetPoint("TOPLEFT", PAD, -6);
	name:SetText(cvar.name);

	local textHeight = 18;
	if ( cvar.help ~= "" ) then
		local help = row:CreateFontString(nil, "ARTWORK", "GameFontHighlightSmall");
		help:SetPoint("TOPLEFT", name, "BOTTOMLEFT", 0, -4);
		help:SetWidth(width - PAD * 2 - UNDO_SIZE - 20 - math.max(control.width, default:GetStringWidth()));
		help:SetJustifyH("LEFT");
		help:SetTextColor(0.75, 0.75, 0.75);
		help:SetText(cvar.help);
		textHeight = textHeight + 4 + help:GetHeight();
	end

	row:SetHeight(math.max(textHeight, 4 + control.height + 3 + 12) + 12);
	rows[#rows + 1] = row;
end

-- ---------------------------------------------------------------------------
-- Sections and layout
-- ---------------------------------------------------------------------------

local function CreateSectionHeader(section, width)
	local header = CreateFrame("Frame", nil, content);
	header:SetWidth(width);
	header:SetHeight(24);

	local text = header:CreateFontString(nil, "ARTWORK", "GameFontNormalLarge");
	text:SetPoint("BOTTOMLEFT", PAD, 6);
	text:SetText(section.name);

	local line = header:CreateTexture(nil, "ARTWORK");
	line:SetTexture(1, 0.82, 0, 0.35);
	line:SetHeight(1);
	line:SetPoint("LEFT", text, "RIGHT", 8, 0);
	line:SetPoint("RIGHT", -PAD, 0);

	section.header = header;
end

local function Matches(row, filter)
	return filter == "" or row.name:lower():find(filter, 1, true) ~= nil or row.help:find(filter, 1, true) ~= nil;
end

local function Layout()
	local filter = search:GetText():lower();
	local y = -4;
	local any = false;
	for _, section in ipairs(SECTIONS) do
		local shown = 0;
		for _, row in ipairs(rows) do
			if ( row.section == section and Matches(row, filter) ) then
				if ( shown == 0 ) then
					y = y - (any and SECTION_GAP or 0);
					section.header:ClearAllPoints();
					section.header:SetPoint("TOPLEFT", 0, y);
					section.header:Show();
					y = y - section.header:GetHeight();
				end
				shown = shown + 1;
				row:ClearAllPoints();
				row:SetPoint("TOPLEFT", 0, y);
				row.stripe:SetShown(shown % 2 == 1);
				row:Show();
				y = y - row:GetHeight();
			elseif ( row.section == section ) then
				row:Hide();
			end
		end
		if ( shown == 0 ) then
			section.header:Hide();
		else
			any = true;
		end
	end
	noMatch:SetShown(not any);
	content:SetHeight(-y + 16);
	scroll:SetVerticalScroll(0);
end

local function Build()
	local width = panel:GetWidth() - SCROLLBAR_WIDTH;
	content:SetWidth(width);
	for _, section in ipairs(SECTIONS) do
		CreateSectionHeader(section, width);
	end
	for index, cvar in ipairs(ns.GetCVarList()) do
		CreateRow(index, cvar, width);
	end
	Layout();
end

-- ---------------------------------------------------------------------------
-- Search
-- ---------------------------------------------------------------------------

local function UpdateSearchHint()
	searchHint:SetShown(search:GetText() == "" and not search:HasFocus());
end

search:SetScript("OnEditFocusGained", function(self)
	self:HighlightText();
	UpdateSearchHint();
end);
search:SetScript("OnEditFocusLost", function(self)
	self:HighlightText(0, 0);
	UpdateSearchHint();
end);
search:SetScript("OnEnterPressed", function(self)
	self:ClearFocus();
end);
search:SetScript("OnEscapePressed", function(self)
	self:SetText("");
	self:ClearFocus();
end);
search:SetScript("OnTextChanged", function()
	UpdateSearchHint();
	if ( #rows > 0 ) then
		Layout();
	end
end);

-- ---------------------------------------------------------------------------
-- Interface Options
-- ---------------------------------------------------------------------------

panel:SetScript("OnShow", function()
	local number = WRATH_CLASSIC_API_VERSION or 0;
	if ( number > 0 ) then
		version:SetFormattedText("v%d.%d.%d", floor(number / 10000), floor(number / 100) % 100, number % 100);
	else
		version:SetText(L.DEV);
	end
	if ( #rows == 0 ) then
		Build();
	end
	RefreshAll();
end);

panel.okay = function() end;
panel.cancel = function() end;
panel.refresh = RefreshAll;
panel.default = function()
	for _, cvar in ipairs(ns.GetCVarList()) do
		SetCVar(cvar.name, Default(cvar.name));
	end
	RefreshAll();
end;

-- The second argument puts the page in the AddOns tab, not the Game tab.
InterfaceOptions_AddCategory(panel, L.TITLE);

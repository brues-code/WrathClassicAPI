-- Slash commands 3.80 has that 3.3.5 lacks, as Blizzard_ChatFrameBase's
-- SlashCommands.lua defines them. /stopspelltarget and /petdismiss are secure
-- commands there, so they go into ChatFrame.lua's secure-command table and
-- work from macros in combat; /tm and /randompet are ordinary ones. The
-- command names are the SLASH_* strings in Locales. /fstack takes 3.80's
-- arguments, from its Classic SlashCommandsOverrides.lua. /tinspect leaves out
-- 3.80's kiosk, beta and dangerous-scripts checks: this client has none.

local _, ns = ...;

ns.AddSecureSlashCommand("STOPSPELLTARGET", function(msg)
	if ( SecureCmdOptionParse(msg) ) then
		SpellStopTargeting();
	end
end);

ns.AddSecureSlashCommand("PET_DISMISS", function(msg)
	if ( PetCanBeAbandoned() ) then
		CastSpellByID(Constants.SpellBookSpellIDs.SPELL_ID_DISMISS_PET);
	else
		PetDismiss();
	end
end);

SlashCmdList["TARGET_MARKER"] = function(msg)
	local marker, target = SecureCmdOptionParse(msg);
	if ( not target ) then
		target = "target";
	end

	-- Prefixing with an "!" will prevent toggling the marker if it's already assigned.
	if ( marker and string.find(marker, "^!") ) then
		marker = tonumber(string.match(marker, "%d+"));

		if ( GetRaidTargetIndex(target) == marker ) then
			return;
		end
	-- Prefixing with a "~" will prevent setting the marker if the unit already has any marker.
	elseif ( marker and string.find(marker, "^~") ) then
		marker = tonumber(string.match(marker, "%d+"));

		if ( GetRaidTargetIndex(target) ~= nil ) then
			return;
		end
	else
		marker = tonumber(marker);
	end

	if ( marker ) then
		SetRaidTarget(target, tonumber(marker));	--Using /tm 0 will clear the target marker.
	end
end;

-- 3.80 summons a random companion through the pet journal; here, through
-- the companion list.
SlashCmdList["RANDOMPET"] = function(msg)
	if ( SecureCmdOptionParse(msg) ) then
		local count = GetNumCompanions("CRITTER");
		if ( count > 0 ) then
			CallCompanion("CRITTER", random(count));
		end
	end
end;

SlashCmdList["FRAMESTACK"] = function(msg)
	UIParentLoadAddOn("Blizzard_DebugTools");

	local showHiddenArg, showRegionsArg, showAnchorsArg;

	showHiddenArg, msg = string.match(msg or "", "^%s*(%S+)(.*)$");
	showRegionsArg, msg = string.match(msg or "", "^%s*(%S+)(.*)$");
	showAnchorsArg, msg =  string.match(msg or "", "^%s*(%S+)(.*)$");

	local showHidden = StringToBoolean(showHiddenArg or "", false);
	local showRegions = StringToBoolean(showRegionsArg or "", true);
	local showAnchors = StringToBoolean(showAnchorsArg or "", true);

	FrameStackTooltip_Toggle(showHidden, showRegions, showAnchors);
end

SlashCmdList["TABLEINSPECT"] = function(msg)
	forceinsecure();
	UIParentLoadAddOn("Blizzard_DebugTools");

	local focusedTable = nil;
	if msg ~= "" and msg ~= " " then
		local focusedFunction = loadstring(("return %s"):format(msg));
		focusedTable = focusedFunction and focusedFunction();
	end

	if focusedTable and type(focusedTable) == "table" then
		DisplayTableInspectorWindow(focusedTable);
	else
		local highlightFrame = FrameStackTooltip:SetFrameStack();
		if highlightFrame then
			DisplayTableInspectorWindow(highlightFrame);
		else
			DisplayTableInspectorWindow(UIParent);
		end
	end
end

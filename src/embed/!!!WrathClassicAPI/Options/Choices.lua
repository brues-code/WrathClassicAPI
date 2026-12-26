-- What the options pages offer for a cvar's value, shared by the
-- soft-targeting pages (Panel.lua) and the cvar list (CVarList.lua).
--
--   ns.CVarChoices.<kind> -- a list of { value, text } for a cvar that takes
--                            one of a few numbers. A list with `bitfield` set
--                            is for a bitfield cvar: each value is a bit (the
--                            index C_CVar.GetCVarBitfield takes), turned on and
--                            off on its own, and `none` is the text when no
--                            bit is set
--   ns.CVarControls[name] -- the cvar list's control for a cvar: "toggle"
--                            (0 off, 1 on) or one of the lists above. A cvar
--                            missing here gets a text box.

local _, ns = ...;

local L = {
	CHOICE_OFF = "Off",
	CHOICE_ON = "On",

	SOFT_TARGET_GAMEPAD = "Gamepad only",
	SOFT_TARGET_KEYBOARD_MOUSE = "Keyboard and mouse",
	SOFT_TARGET_ALWAYS = "Always",

	DIRECTION_FRONT = "Directly in front",
	DIRECTION_CONE = "Within 18 degrees",
	DIRECTION_ANY = "Any direction",

	LOOSE_TARGET_FOLLOWS_NONE = "Nothing",
	LOOSE_TARGET_FOLLOWS_ENEMY = "Soft enemy",
	LOOSE_TARGET_FOLLOWS_FRIEND = "Soft friend",

	KEEP_ACTION_TARGETING_ALWAYS = "On, also for the target you attack",

	COMBAT_LOCK_IN_COMBAT = "In combat or attacking",
	COMBAT_LOCK_ATTACKING = "In combat and attacking",

	PVP_PRIORITY_PLAYERS_BOSSES = "Players and bosses",
	PVP_PRIORITY_ALL = "All PvP units",
	PVP_PRIORITY_PLAYERS = "Players only",

	TAB_ANY_IGNORE_COMBAT = "Any enemy in range",
	TAB_ANY_OUT_OF_RANGE = "Also out of range or behind you",

	STACK_NONE = "None",
	STACK_ENEMY_UNITS = "Enemy Units",
	STACK_FRIENDLY_UNITS = "Friendly Units",
};

local choices = {
	onOff = {
		{ 0, L.CHOICE_OFF },
		{ 1, L.CHOICE_ON },
	},
	-- The soft-target enable cvars.
	softTarget = {
		{ 0, L.CHOICE_OFF },
		{ 1, L.SOFT_TARGET_GAMEPAD },
		{ 2, L.SOFT_TARGET_KEYBOARD_MOUSE },
		{ 3, L.SOFT_TARGET_ALWAYS },
	},
	arc = {
		{ 0, L.DIRECTION_FRONT },
		{ 1, L.DIRECTION_CONE },
		{ 2, L.DIRECTION_ANY },
	},
	force = {
		{ 0, L.LOOSE_TARGET_FOLLOWS_NONE },
		{ 1, L.LOOSE_TARGET_FOLLOWS_ENEMY },
		{ 2, L.LOOSE_TARGET_FOLLOWS_FRIEND },
	},
	withLocked = {
		{ 0, L.CHOICE_OFF },
		{ 1, L.CHOICE_ON },
		{ 2, L.KEEP_ACTION_TARGETING_ALWAYS },
	},
	combatLock = {
		{ 0, L.CHOICE_OFF },
		{ 1, L.COMBAT_LOCK_IN_COMBAT },
		{ 2, L.COMBAT_LOCK_ATTACKING },
	},
	pvpPriority = {
		{ 0, L.CHOICE_OFF },
		{ 1, L.PVP_PRIORITY_PLAYERS_BOSSES },
		{ 2, L.PVP_PRIORITY_ALL },
		{ 3, L.PVP_PRIORITY_PLAYERS },
	},
	anyOnScreen = {
		{ 0, L.CHOICE_OFF },
		{ 1, L.TAB_ANY_IGNORE_COMBAT },
		{ 2, L.TAB_ANY_OUT_OF_RANGE },
	},
	-- Enum.NamePlateStackType's bits.
	stackingTypes = {
		bitfield = true,
		none = L.STACK_NONE,
		{ 1, L.STACK_ENEMY_UNITS },
		{ 2, L.STACK_FRIENDLY_UNITS },
	},
};
ns.CVarChoices = choices;

local TOGGLE = "toggle";

ns.CVarControls = {
	ActionButtonUseKeyDown = TOGGLE,
	breakUpLargeNumbers = TOGGLE,
	cameraIndirectVisibility = TOGGLE,
	countdownForCooldowns = TOGGLE,
	EnableBlinkApplicationIcon = TOGGLE,
	enableSourceLocationLookup = TOGGLE,

	nameplateShowEnemyMinions = TOGGLE,
	nameplateShowFriendlyNpcs = TOGGLE,
	nameplateShowFriendlyPlayerGuardians = TOGGLE,
	nameplateShowFriendlyPlayerMinions = TOGGLE,
	nameplateShowFriendlyPlayerPets = TOGGLE,
	nameplateShowFriendlyPlayers = TOGGLE,
	nameplateShowFriendlyPlayerTotems = TOGGLE,
	nameplateStackingTypes = choices.stackingTypes,
	nameplateUseClassColorForFriendlyPlayerUnitNames = TOGGLE,

	SoftTargetInteract = choices.softTarget,
	SoftTargetEnemy = choices.softTarget,
	SoftTargetFriend = choices.softTarget,
	SoftTargetInteractArc = choices.arc,
	SoftTargetEnemyArc = choices.arc,
	SoftTargetFriendArc = choices.arc,
	SoftTargetForce = choices.force,
	SoftTargetWithLocked = choices.withLocked,
	SoftTargetMatchLocked = TOGGLE,
	SoftTargetInteractRangeIsHard = TOGGLE,
	SoftTargetIconEnemy = TOGGLE,
	SoftTargetIconFriend = TOGGLE,
	SoftTargetIconGameObject = TOGGLE,
	SoftTargetIconInteract = TOGGLE,
	SoftTargetLowPriorityIcons = TOGGLE,
	SoftTargetNameplateFriend = TOGGLE,
	SoftTargetNameplateInteract = TOGGLE,
	SoftTargetTooltipEnemy = TOGGLE,
	SoftTargetTooltipFriend = TOGGLE,
	SoftTargetTooltipInteract = TOGGLE,
	SoftTargetTooltipLocked = TOGGLE,

	spellClampingEnable = TOGGLE,

	TargetAutoEnemy = TOGGLE,
	TargetAutoFriend = TOGGLE,
	TargetAutoLock = TOGGLE,
	TargetEnemyAttacker = TOGGLE,
	TargetNearestUseNew = TOGGLE,
	TargetPriorityAllowAnyOnScreen = choices.anyOnScreen,
	TargetPriorityCombatLock = choices.combatLock,
	TargetPriorityCombatLockContextualRelaxation = TOGGLE,
	TargetPriorityCombatLockHighlight = TOGGLE,
	TargetPriorityContinueFromManualTarget = TOGGLE,
	TargetPriorityPvp = choices.pvpPriority,
	TargetPriorityPvpLock = TOGGLE,
	TargetPriorityPvpLockHighlight = TOGGLE,

	TTSUseCharacterSettings = TOGGLE,
};

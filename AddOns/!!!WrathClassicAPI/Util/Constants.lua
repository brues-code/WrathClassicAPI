-- Item IDs
HEARTHSTONE_ITEM_ID = 6948;

--
-- Totems
--

STANDARD_TOTEM_PRIORITIES = {1, 2, 3, 4};

SHAMAN_TOTEM_PRIORITIES = {
	EARTH_TOTEM_SLOT,
	FIRE_TOTEM_SLOT,
	WATER_TOTEM_SLOT,
	AIR_TOTEM_SLOT,
};

-- Druid Forms.
CAT_FORM = 1;
BEAR_FORM = 5;
MOONKIN_FORM = 31;

-- Panel Positions
PANEL_INSET_LEFT_OFFSET = 4;
PANEL_INSET_RIGHT_OFFSET = -6;
PANEL_INSET_BOTTOM_OFFSET = 4;
PANEL_INSET_BOTTOM_BUTTON_OFFSET = 26;
PANEL_INSET_TOP_OFFSET = -24;
PANEL_INSET_ATTIC_OFFSET = -60;

-- Panel default size
PANEL_DEFAULT_WIDTH = 338;
PANEL_DEFAULT_HEIGHT = 424;

--Inline role icons
INLINE_TANK_ICON = "|TInterface\\LFGFrame\\UI-LFG-ICON-PORTRAITROLES.blp:16:16:0:0:64:64:0:19:22:41|t";
INLINE_HEALER_ICON = "|TInterface\\LFGFrame\\UI-LFG-ICON-PORTRAITROLES.blp:16:16:0:0:64:64:20:39:1:20|t";
INLINE_DAMAGER_ICON = "|TInterface\\LFGFrame\\UI-LFG-ICON-PORTRAITROLES.blp:16:16:0:0:64:64:20:39:22:41|t"

-- Incline role icons (no circle)
INLINE_TANK_ICON_SMALL = "|TInterface\\LFGFrame\\LFGROLE.BLP:12:12:0:0:64:16:32:48:0:16|t";
INLINE_HEALER_ICON_SMALL = "|TInterface\\LFGFrame\\LFGROLE.BLP:12:12:0:0:64:16:48:64:0:16|t";
INLINE_DAMAGER_ICON_SMALL = "|TInterface\\LFGFrame\\LFGROLE.BLP:12:12:0:0:64:16:16:32:0:16|t";

--
-- Item quality. 3.3.5 doesn't ship LE_ITEM_QUALITY_* constants (those
-- appeared in 4.x); the engine indexes ITEM_QUALITY_COLORS by raw
-- numeric quality 0..7. Define them here so consumers ported from
-- modern code keep working.
--
LE_ITEM_QUALITY_POOR      = 0;
LE_ITEM_QUALITY_COMMON    = 1;
LE_ITEM_QUALITY_UNCOMMON  = 2;
LE_ITEM_QUALITY_RARE      = 3;
LE_ITEM_QUALITY_EPIC      = 4;
LE_ITEM_QUALITY_LEGENDARY = 5;
LE_ITEM_QUALITY_ARTIFACT  = 6;
LE_ITEM_QUALITY_HEIRLOOM  = 7;

--
-- Inventory
--
-- The quality and faction colors are the C_UIColor globals Color.lua creates,
-- which is why Color.lua loads first.
BAG_ITEM_QUALITY_COLORS = {
	[LE_ITEM_QUALITY_COMMON] = COMMON_GRAY_COLOR,
	[LE_ITEM_QUALITY_UNCOMMON] = UNCOMMON_GREEN_COLOR,
	[LE_ITEM_QUALITY_RARE] = RARE_BLUE_COLOR,
	[LE_ITEM_QUALITY_EPIC] = EPIC_PURPLE_COLOR,
	[LE_ITEM_QUALITY_LEGENDARY] = LEGENDARY_ORANGE_COLOR,
	[LE_ITEM_QUALITY_ARTIFACT] = ARTIFACT_GOLD_COLOR,
	[LE_ITEM_QUALITY_HEIRLOOM] = HEIRLOOM_BLUE_COLOR,
};

-- Loot roll types: the rollType values of C_LootHistory.GetPlayerInfo, and
-- the second argument of RollOnLoot.
LOOT_ROLL_TYPE_PASS = 0;
LOOT_ROLL_TYPE_NEED = 1;
LOOT_ROLL_TYPE_GREED = 2;
LOOT_ROLL_TYPE_DISENCHANT = 3;

-- faction
PLAYER_FACTION_GROUP = { [0] = "Horde", [1] = "Alliance", Horde = 0, Alliance = 1 };

FACTION_LOGO_TEXTURES = {
	[0]	= "Interface\\Icons\\Inv_Misc_Tournaments_banner_Orc",
	[1]	= "Interface\\Icons\\Achievement_PVP_A_A",
};

FACTION_LABELS = {
	[0] = FACTION_HORDE,
	[1] = FACTION_ALLIANCE,
};

FACTION_LABELS_FROM_STRING = {
	["Horde"] = FACTION_HORDE,
	["Alliance"] = FACTION_ALLIANCE,
}
PLAYER_FACTION_COLORS = {
	[0] = PLAYER_FACTION_COLOR_HORDE,
	[1] = PLAYER_FACTION_COLOR_ALLIANCE,
};

-- Quest / project flavor identifier. Wrath Classic's project id is the
-- closest match for 3.3.5a private servers.
WOW_PROJECT_MAINLINE = 1;
WOW_PROJECT_CLASSIC = 2;
WOW_PROJECT_BURNING_CRUSADE_CLASSIC = 5;
WOW_PROJECT_WRATH_CLASSIC = 11;
WOW_PROJECT_CATACLYSM_CLASSIC = 14;
WOW_PROJECT_MISTS_CLASSIC = 19;
WOW_PROJECT_ID = WOW_PROJECT_WRATH_CLASSIC;

--
-- Glyph. Inscription is the headline new Wrath profession, so glyphs
-- are first-class on 3.3.5 (unlike the 1.12 sibling where this is false).
--
INSCRIPTION_AVAILABLE = true;

BASE_MOVEMENT_SPEED = 7;

-- UnitClass returns (localizedName, fileName) with no classID, so the
-- classID comes from UnitClassID.
local className, classFile = UnitClass('player')
local classID = UnitClassID('player')

PlayerUtil = PlayerUtil or {}

function PlayerUtil.GetClassID()
    return classID
end

function PlayerUtil.GetClassName()
	return className
end

function PlayerUtil.GetClassFile()
	return classFile
end

function PlayerUtil.GetClassInfo()
	return {
        classID = classID,
        classFile = classFile,
        className = className
    };
end

function PlayerUtil.GetClassColor()
    local r, g, b = GetClassColor(PlayerUtil.GetClassFile())
	return CreateColor(r, g, b);
end

-- Every race shows its own model.
function PlayerUtil.ShouldUseNativeFormInModelScene()
	return true;
end

function PlayerUtil.GetCurrentSpeed()
    return GetUnitSpeed("player") / BASE_MOVEMENT_SPEED * 100
end

function GetPlayerGuid()
	return UnitGUID("player");
end

function IsPlayerGuid(guid)
	return guid == GetPlayerGuid();
end

function GetNameAndServerNameFromGUID(unitGUID)
	local _, _, _, _, _, name, normalizedRealmName = GetPlayerInfoByGUID(unitGUID);
	return name, normalizedRealmName
end

function ConcatinateServerNameToPlayerName(unitGUID)
	local name, serverName = GetNameAndServerNameFromGUID(unitGUID);
	if (serverName ~= "") then
		serverName = "-"..serverName
	end
	return name..serverName;
end

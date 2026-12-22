-- Backport of retail's Blizzard_DebugTools/DebugObjectUtil.lua, verbatim.

function CanAccessObject(obj)
	return issecure() or not obj:IsForbidden();
end

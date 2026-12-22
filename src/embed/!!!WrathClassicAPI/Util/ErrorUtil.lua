-- Backport of Blizzard_SharedXMLBase/ErrorUtil.lua to 3.3.5a / Lua 5.1.
--
-- Implementation differences from the modern source:
--   - assertsafe has no ProcessExceptionClient to fall back on when no error
--     handler is set; the assertion is then not reported.

function CallErrorHandler(...)
	SetErrorCallstackHeight(GetCallstackHeight() - 1); -- report error from the previous function
	local result = geterrorhandler()(...);
	SetErrorCallstackHeight(nil);
	return result;
end

function assertsafe(cond, msgStringOrFunction, ...)
	if not cond then
		local error = msgStringOrFunction or "non-fatal assertion failed";
		if type(msgStringOrFunction) == 'string' and select('#', ...) > 0 then
			error = msgStringOrFunction:format(...);
		elseif type(msgStringOrFunction) == 'function' then
			error = msgStringOrFunction(...);
		end

		SetErrorCallstackHeight(GetCallstackHeight() - 1); -- report error from the previous function
		if geterrorhandler() then
			geterrorhandler()(error);
		end
		SetErrorCallstackHeight(nil);
	end

	-- Parity with regular 'assert' which returns the input.
	return cond;
end

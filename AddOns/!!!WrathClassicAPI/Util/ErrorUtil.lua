-- Backport of Blizzard_SharedXMLBase/ErrorUtil.lua to 3.3.5a / Lua 5.1.
--
-- Implementation differences from the modern source:
--   - SetErrorCallstackHeight/GetCallstackHeight don't exist; the error is
--     reported from wherever the handler sees it.

function CallErrorHandler(...)
	return geterrorhandler()(...);
end

function assertsafe(cond, msgStringOrFunction, ...)
	if not cond then
		local error = msgStringOrFunction or "non-fatal assertion failed";
		if type(msgStringOrFunction) == 'string' and select('#', ...) > 0 then
			error = msgStringOrFunction:format(...);
		elseif type(msgStringOrFunction) == 'function' then
			error = msgStringOrFunction(...);
		end

		local handler = geterrorhandler();
		if handler then
			handler(error);
		end
	end

	-- Parity with regular 'assert' which returns the input.
	return cond;
end

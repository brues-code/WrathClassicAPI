-- Backport of FrameXML/CallbackRegistryMixin.lua to 3.3.5a / Lua 5.1.
--
-- Implementation differences from the modern source:
--   - 3.3.5 has no taint or Secure-Templates system, so the
--     AttributeDelegate/SetForbidden machinery for inserting event keys
--     and creating deferred-callback tables is unnecessary; the tables are
--     created directly.
--   - securecallfunction/secureexecuterange don't exist. ExecuteRange
--     below reproduces secureexecuterange: each callback runs protected,
--     an error goes to the error handler, and the walk continues.
--   - EnumUtil.MakeEnum is inlined as a plain string table.
--   - GenerateClosure is a local that binds any number of varargs.

local generateOwnerID = CreateCounter()

local CallbackType = { Closure = "Closure", Function = "Function" }

-- Local GenerateClosure: binds `func` plus all of `...` so a later call
-- invokes func(boundArgs..., callArgs...). Pack via select("#", ...) so
-- embedded nils survive.
local function GenerateClosure(func, ...)
    local boundN = select("#", ...)
    local bound = { ... }
    return function(...)
        local callN = select("#", ...)
        local merged = {}
        for i = 1, boundN do merged[i] = bound[i] end
        for i = 1, callN do merged[boundN + i] = (select(i, ...)) end
        return func(unpack(merged, 1, boundN + callN))
    end
end

-- secureexecuterange(tbl, func, ...): calls func(key, value, ...) for every
-- pair, each in its own protected call.
local function ExecuteRange(tbl, func, ...)
    local n = select("#", ...)
    local args = { ... }
    for key, value in pairs(tbl) do
        xpcall(function() func(key, value, unpack(args, 1, n)) end, CallErrorHandler)
    end
end

local function GetOrCreateEntry(tbl, key)
    local entry = tbl[key]
    if entry == nil then
        entry = {}
        tbl[key] = entry
    end
    return entry
end

CallbackRegistryMixin = CallbackRegistryMixin or {}

function CallbackRegistryMixin:OnLoad()
    local callbackTables = {}
    for _, value in pairs(CallbackType) do
        callbackTables[value] = {}
    end
    self.callbackTables = callbackTables

    self.executingEvents = {}
    self.deferredCallbacks = {}
end

function CallbackRegistryMixin:SetUndefinedEventsAllowed(allowed)
    self.isUndefinedEventAllowed = allowed
end

function CallbackRegistryMixin:GetCallbackTables()
    return self.callbackTables
end

function CallbackRegistryMixin:GetCallbackTable(callbackType)
    return self.callbackTables[callbackType]
end

function CallbackRegistryMixin:GetCallbacksByEvent(callbackType, event)
    local callbackTable = self:GetCallbackTable(callbackType)
    return callbackTable[event]
end

-- Returns either the underlying callback table or a temporary table depending
-- on if the event is currently being dispatched. The callbacks stored in the
-- temporary table are merged into the underlying callback table after the
-- dispatch is complete.
function CallbackRegistryMixin:GetMutableCallbacksByEvent(callbackType, event)
    if self.executingEvents[event] == nil then
        return self:GetCallbacksByEvent(callbackType, event)
    end

    local deferrals = GetOrCreateEntry(self.deferredCallbacks, event)
    return GetOrCreateEntry(deferrals, callbackType)
end

function CallbackRegistryMixin:HasRegistrantsForEvent(event)
    for _, callbackTable in pairs(self:GetCallbackTables()) do
        local callbacks = callbackTable[event]
        if callbacks and next(callbacks) then
            return true
        end
    end
    return false
end

function CallbackRegistryMixin:SecureInsertEvent(event)
    for _, callbackTable in pairs(self:GetCallbackTables()) do
        if not callbackTable[event] then
            callbackTable[event] = {}
        end
    end
end

function CallbackRegistryMixin:RegisterCallback(event, func, owner, ...)
    if type(event) ~= "string" then
        error("CallbackRegistryMixin::RegisterCallback 'event' requires string type.")
    elseif type(func) ~= "function" then
        error("CallbackRegistryMixin::RegisterCallback 'func' requires function type.")
    else
        if owner == nil then
            owner = generateOwnerID()
        elseif type(owner) == "number" then
            error("CallbackRegistryMixin:RegisterCallback 'owner' as number is reserved internally.")
        end
    end

    self:SecureInsertEvent(event)

    -- An owner can have a single callback per event. The simplest way to ensure
    -- this is to remove all callbacks for the owner prior to new registration.
    self:UnregisterCallback(event, owner)

    if select("#", ...) > 0 then
        local callbacks = self:GetMutableCallbacksByEvent(CallbackType.Closure, event)
        callbacks[owner] = GenerateClosure(func, owner, ...)
    else
        local callbacks = self:GetMutableCallbacksByEvent(CallbackType.Function, event)
        callbacks[owner] = func
    end

    return owner
end

local function CreateCallbackHandle(cbr, event, owner)
    local handle =
    {
        Unregister = function()
            cbr:UnregisterCallback(event, owner)
        end,
    }
    return handle
end

function CallbackRegistryMixin:RegisterCallbackWithHandle(event, func, owner, ...)
    owner = self:RegisterCallback(event, func, owner, ...)
    return CreateCallbackHandle(self, event, owner)
end

function CallbackRegistryMixin:ReconcileDeferredCallbacks(event, closures, funcs)
    self:CopyDeferredCallbacks(CallbackType.Closure, event, closures)
    self:CopyDeferredCallbacks(CallbackType.Function, event, funcs)
    self.deferredCallbacks[event] = nil
end

function CallbackRegistryMixin:CopyDeferredCallbacks(callbackType, event, target)
    local deferrals = self.deferredCallbacks[event]
    if deferrals == nil then
        return
    end

    local callbacks = deferrals[callbackType]
    if callbacks == nil then
        return
    end

    for owner, callback in pairs(callbacks) do
        target[owner] = callback
    end
end

local function ExecuteClosurePair(owner, closure, ...)
    closure(...)
end

local function ExecuteOwnerPair(owner, func, ...)
    func(owner, ...)
end

function CallbackRegistryMixin:TriggerEvent(event, ...)
    if type(event) ~= "string" then
        error("CallbackRegistryMixin:TriggerEvent 'event' requires string type.")
    elseif not self.isUndefinedEventAllowed and not (self.Event and self.Event[event]) then
        error(string.format("CallbackRegistryMixin:TriggerEvent event '%s' doesn't exist.", event))
    end

    -- Reentrant calls are supported; only the outermost one reconciles.
    local count = (self.executingEvents[event] or 0) + 1
    self.executingEvents[event] = count

    local closures = self:GetCallbacksByEvent(CallbackType.Closure, event)
    if closures then
        ExecuteRange(closures, ExecuteClosurePair, ...)
    end

    local funcs = self:GetCallbacksByEvent(CallbackType.Function, event)
    if funcs then
        ExecuteRange(funcs, ExecuteOwnerPair, ...)
    end

    if count == 1 then
        self.executingEvents[event] = nil

        self:ReconcileDeferredCallbacks(event, closures, funcs)
    end
end

function CallbackRegistryMixin:UnregisterCallback(event, owner)
    if type(event) ~= "string" then
        error("CallbackRegistryMixin:UnregisterCallback 'event' requires string type.")
    elseif owner == nil then
        error("CallbackRegistryMixin:UnregisterCallback 'owner' is required.")
    end

    for _, callbackTable in pairs(self:GetCallbackTables()) do
        -- Only assign nil if the owner is present in the table, otherwise
        -- its insertion could cause a rehash during a dispatch.
        local callbacks = callbackTable[event]
        if callbacks and callbacks[owner] then
            callbacks[owner] = nil
        end
    end

    local deferrals = self.deferredCallbacks[event]
    if deferrals then
        for _, callbacks in pairs(deferrals) do
            callbacks[owner] = nil
        end
    end
end

function CallbackRegistryMixin:UnregisterEvents()
    for _, callbackTable in pairs(self:GetCallbackTables()) do
        wipe(callbackTable)
    end
end

function CallbackRegistryMixin:UnregisterEventsByEventTable(eventTable)
    if type(eventTable) ~= "table" then
        error("CallbackRegistryMixin:UnregisterEventsByEventTable 'eventTable' requires table type.")
    end

    for _, callbackTable in pairs(self:GetCallbackTables()) do
        for event in pairs(eventTable) do
            callbackTable[event] = nil
        end
    end
end

function CallbackRegistryMixin:GenerateCallbackEvents(eventTable)
    if not self.Event then
        self.Event = {}
    end

    if type(eventTable) ~= "table" then
        error("CallbackRegistryMixin:GenerateCallbackEvents 'eventTable' requires table type.")
    end

    for eventIndex, eventName in ipairs(eventTable) do
        if self.Event[eventName] then
            error(string.format("CallbackRegistryMixin:GenerateCallbackEvents: event '%s' already exists.", eventName))
        end
        self.Event[eventName] = eventName
    end
end

function CallbackRegistryMixin.DoesFrameHaveEvent(frame, event)
    return frame.Event and frame.Event[event]
end

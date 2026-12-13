-- Optional client runtime for installed, local material packages.
-- Coalesce changes by owner and never mutate materials inside a draw callback.
-- Autorun and explicit include use this same file. Keep one owner table.
if istable(LilToonRuntimeV1) and isfunction(LilToonRuntimeV1.Request) then
    return LilToonRuntimeV1
end
local api = {}
local owners, pending = {}, {}
local native
local function connect()
    if native then return true end
    if not file.Exists("lua/bin/gmcl_liltoon_runtime_win64.dll","GAME") then return false end
    local ok,err=pcall(require,"liltoon_runtime")
    if not ok or not isfunction(LilToonLocalBatchV1) then
        print("[Gmod-lilToon] runtime module: "..tostring(ok and "missing entry point" or err))
        return false
    end
    native = LilToonLocalBatchV1
    LilToonLocalBatchV1 = nil
    return true
end
local function apply(id, request)
    local code, count = "no-module", 0
    local started = SysTime()
    if connect() then
        code, count = native(id, request.on)
        if count > 0 then owners[id]=true else owners[id]=nil end
    end
    if request.done then
        local ok,err=pcall(request.done,code,count,(SysTime()-started)*1000)
        if not ok then ErrorNoHalt(tostring(err).."\n") end
    end
end
local function commit()
    hook.Remove("PreRender","LilToonRuntimeV1")
    local requests=pending
    pending={}
    for id,request in pairs(requests) do apply(id,request) end
end
function api.Request(id,on,done)
    assert(isstring(id) and id:match("^[a-z0-9_]+$") and #id>=2 and #id<=64)
    assert(isbool(on) and (done==nil or isfunction(done)))
    pending[id]={on=on,done=done}
    hook.Add("PreRender","LilToonRuntimeV1",commit)
end
hook.Add("ShutDown","LilToonRuntimeV1",function()
    hook.Remove("PreRender","LilToonRuntimeV1")
    pending={}
    for id in pairs(owners) do
        local code=native(id,false)
        if code~="source" then print("[Gmod-lilToon] "..id.." "..code) end
    end
    owners={}
end)
LilToonRuntimeV1=api
-- A model may have tried to connect before this autorun file was mounted.
hook.Run("LilToonRuntimeReadyV1",api)
return api

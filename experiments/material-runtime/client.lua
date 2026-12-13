local binds=0
matproxy.Add({name="LTFixture",init=function() end,bind=function(self,mat,e)
    if mat:GetName()=="lt_lab/target" then binds=binds+1 end
end})
local meta={mode=mode,frames={}}
local function stage(s)
    print("LT_LAB "..s)
    file.Append("lt_progress.txt",s.."\n")
end
local function waitFrame()
    coroutine.yield()
    coroutine.yield()
end
local function run()
    local name="lt_lab/target"
    local model="models/lt_lab/test.mdl"
    local m=Material(name)
    local control=Material("lt_lab/control")
    local function create()
        local ent=ClientsideModel(model,RENDERGROUP_BOTH)
        assert(IsValid(ent),"test model")
        ent:SetNoDraw(true)
        ent:SetPos(vector_origin)
        ent:SetAngles(Angle(0,90,0))
        ent:SetupBones()
        return ent
    end
    local a,b=create(),create()
    local rt=GetRenderTarget("lt_lab_rt",128,128)
    local panel=vgui.Create("DModelPanel")
    panel:SetPaintedManually(true)
    panel:SetPos(0,0)
    panel:SetSize(128,128)
    panel:SetCamPos(Vector(-57,0,0))
    panel:SetLookAt(vector_origin)
    panel:SetFOV(45)
    panel:SetAmbientLight(color_white)
    panel:SetDirectionalLight(BOX_TOP,color_white)
    panel:SetDirectionalLight(BOX_FRONT,color_white)
    panel.LayoutEntity=function(_,e) e:SetAngles(Angle(0,90,0)) end
    panel:SetModel(model)
    local function capture(e,label,transition)
        local previous=binds
        render.PushRenderTarget(rt)
        render.Clear(7,11,19,255,true,true)
        if e==panel then
            panel:Paint(128,128)
        else
            cam.Start3D(Vector(-57,0,0),Angle(0,0,0),45,0,0,128,128,1,500)
            render.SuppressEngineLighting(true)
            render.ResetModelLighting(1,1,1)
            e:DrawModel()
            render.SuppressEngineLighting(false)
            cam.End3D()
        end
        -- The queued test applies the change after drawing but BEFORE any GPU readback.
        local drawnShader=m:GetShader()
        if transition then
            render.PopRenderTarget()
            -- Finish this frame with the old material. A one-shot callback
            -- applies the request before submitting the next scene.
            local completed,success,reason=false
            hook.Add("PreRender","lt_lab_switch",function()
                hook.Remove("PreRender","lt_lab_switch")
                success,reason=pcall(transition)
                completed=true
            end)
            coroutine.yield()
            assert(completed and success,reason or "missed frame boundary")
            render.PushRenderTarget(rt)
        end
        render.CapturePixels()
        local l={render.ReadPixel(32,64)}
        local r={render.ReadPixel(96,64)}
        local png=render.Capture({format="png",x=0,y=0,w=128,h=128,alpha=false})
        if png then file.Write("lt_"..label..".png",png) end
        render.PopRenderTarget()
        meta.frames[label]={proxy=binds-previous,left=l,right=r,shader=drawnShader,control=control:GetShader()}
    end
    stage("before")
    capture(a,"before")
    capture(panel,"panelBefore")
    stage("require")
    if not file.Exists("lua/bin/gmcl_lt_lab_win64.dll","GAME") then
        meta.probe="no-module"
        waitFrame()
        capture(b,"noModule")
        panel:Remove()
        a:Remove()
        b:Remove()
        return
    end
    local loaded,reason=pcall(require,"lt_lab")
    assert(loaded,tostring(reason))
    local selectMode=LTMaterialLab
    assert(isfunction(selectMode),"module return "..type(selectMode))
    stage("probe")
    meta.queue=selectMode(4)
    stage(meta.queue)
    meta.probe=selectMode(0)
    stage(meta.probe)
    if meta.probe~="ready" then capture(a,"blocked");panel:Remove();a:Remove();b:Remove();return end
    local function change(n)
        local start=SysTime()
        local status=selectMode(n)
        local elapsed=(SysTime()-start)*1000
        stage(status.." "..elapsed)
        return status,elapsed
    end
    meta.check,meta.preflight=change(3)
    local donor
    if mode=="warm" and meta.check=="validated" then
        stage("prewarm")
        donor=create()
        local start=SysTime()
        donor:SetSubMaterial(0,"lt_lab/candidate")
        capture(donor,"donor")
        stage("drawn")
        meta.warmup=(SysTime()-start)*1000
        waitFrame()
    end
    stage("apply")
    meta.on,meta.cold=change(1)
    waitFrame()
    capture(a,"warm")
    capture(panel,"panelOn")
    capture(b,"shared")
    local c=create()
    capture(c,"new")
    if meta.on=="enabled" then
        b:SetSkin(1)
        capture(b,"otherSkin")
        b:SetSkin(0)
        capture(b,"skinBack")
        render.MaterialOverride(control)
        capture(b,"override")
        render.MaterialOverride(nil)
        capture(b,"unmasked")
        if mode=="loss" then
            file.Write("lt_request.txt","hide test VCS")
            while not file.Exists("lt_ack.txt","DATA") do waitFrame() end
            -- Request the enhanced path again after a resource-change event.
            meta.loss,meta.lossRestore=change(1)
            waitFrame()
            capture(a,"loss")
            capture(c,"newLoss")
        end
    end
    if mode=="queued" then
        assert(meta.queue=="queued","queued rendering required")
        for i=1,8 do
            waitFrame()
            capture(a,"queuedOn"..i,function() assert(selectMode(2)=="restored") end)
            capture(a,"queuedOff"..i,function() assert(selectMode(1)=="enabled") end)
        end
    end
    meta.off,meta.restore=change(2)
    waitFrame()
    capture(a,"after")
    capture(panel,"panelAfter")
    capture(c,"newAfter")
    if meta.on=="enabled" and mode~="loss" then
        local samples={}
        for i=1,64 do
            if i%8==1 then waitFrame() end
            local start=SysTime()
            assert(selectMode(1)=="enabled")
            assert(selectMode(1)=="unchanged")
            assert(selectMode(2)=="restored")
            samples[i]=(SysTime()-start)*1000
        end
        table.sort(samples)
        meta.p50=samples[32]
        meta.p95=samples[61]
        meta.worst=samples[64]
        waitFrame()
        capture(a,"last")
    end
    panel:Remove();a:Remove();b:Remove();c:Remove()
    if donor then donor:Remove() end
    meta.finalQueue=selectMode(4)
    stage("done")
end
local task=coroutine.create(run)
local started=false
hook.Add("PostRender","lt_lab",function()
    if CurTime()<4 or not IsValid(LocalPlayer()) then return end
    if not started then file.Write("lt_progress.txt","") started=true end
    local ok,err=coroutine.resume(task)
    if ok and coroutine.status(task)~="dead" then return end
    hook.Remove("PostRender","lt_lab")
    if not ok then
        meta.error=tostring(err)
        render.MaterialOverride(nil)
        if LTMaterialLab then pcall(LTMaterialLab,2) end
    end
    file.Write("lt_result.txt",util.TableToJSON(meta))
end)


-- Only copied into the disposable offline client. No server hooks or commands.
local keys = {"$outlinezbias", PROBE_KEYS}
local function check()
    local result = {stock={},values={},shaders={},pixels={},counts={},bias={},clear={}}
    local mdl = ClientsideModel("models/props_c17/oildrum001.mdl",RENDERGROUP_OPAQUE)
    assert(IsValid(mdl), "missing test mesh")
    mdl:SetNoDraw(true)
    mdl:SetPos(Vector(0,0,0))
    mdl:SetAngles(Angle(0,0,0))
    mdl:SetupBones()
    local rt = GetRenderTarget("lilcheck",128,128)
    for _,name in ipairs({"one","two"}) do
        local mat = Material((string.sub(name,-5)=="_demo" and "lilsource/" or "lilcheck/")..name)
        if name=="one" and file.Exists("materials/lilcheck/native/one.vmt","GAME") then
            local base = mat:GetTexture("$basetexture")
            assert(base and base:GetName()=="lilcheck/white", "cutout lost its base texture")
            assert(mat:GetString("$fallbackmaterial")=="lilcheck/native/one", "missing fallback")
            assert(bit.band(mat:GetInt("$flags") or 0, 256)~=0, "alpha test disabled")
            assert(math.abs((mat:GetFloat("$alphatestreference") or 0)-0.35)<0.001, "wrong cutoff")
            result.cutout_fallback = true
        end
        table.insert(result.counts,table.Count(mat:GetKeyValues()))
        table.insert(result.bias,mat:GetString("$outlinezbias") or "nil")
        local row = {}
        for i,key in ipairs(keys) do row[i]=mat:GetFloat(key) or -1 end
        table.insert(result.values,row)
        table.insert(result.shaders,mat:GetShader())
        render.PushRenderTarget(rt)
        render.Clear(7,11,19,255,true,true)
        render.CapturePixels()
        local r0,g0,b0=render.ReadPixel(64,64)
        table.insert(result.clear,{r0,g0,b0})
        cam.Start3D(Vector(-90,0,24),Angle(0,0,0),45,0,0,128,128,1,500)
        render.SetBlend(1)
        render.SetColorModulation(1,1,1)
        render.SuppressEngineLighting(true)
        render.ResetModelLighting(0.75,0.75,0.75)
        render.MaterialOverride(mat)
        mdl:DrawModel()
        render.MaterialOverride(nil)
        render.SuppressEngineLighting(false)
        cam.End3D()
        render.CapturePixels()
        local r,g,b=render.ReadPixel(64,64)
        table.insert(result.pixels,{r,g,b})
        local data=render.Capture({format="png",x=0,y=0,w=128,h=128,alpha=false})
        if data then file.Write(name..".png",data) end
        -- Keep the same target. The stock model material must still render normally
        -- after removing the override, without a new frame or a tone map reset.
        render.Clear(7,11,19,255,true,true)
        cam.Start3D(Vector(-90,0,24),Angle(0,0,0),45,0,0,128,128,1,500)
        render.SuppressEngineLighting(true)
        render.ResetModelLighting(0.75,0.75,0.75)
        mdl:DrawModel()
        render.SuppressEngineLighting(false)
        cam.End3D()
        render.CapturePixels()
        local sr,sg,sb=render.ReadPixel(64,64)
        table.insert(result.stock,{sr,sg,sb})
        render.PopRenderTarget()
    end
    mdl:Remove()
    return result
end
hook.Add("PostRender","lilcheck",function()
    if CurTime()<4 or not IsValid(LocalPlayer()) then return end
    hook.Remove("PostRender","lilcheck")
    local ok,result=pcall(check)
    file.Write("lilcheck.txt",util.TableToJSON(ok and result or {error=tostring(result)}))
end)

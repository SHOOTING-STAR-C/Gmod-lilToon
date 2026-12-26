-- Run only in a disposable single-player client on gm_flatgrass.
if SERVER then
    concommand.Add("beam_flash",function(ply,_,args)
        ply:AllowFlashlight(true)
        ply:Flashlight(args[1]=="1")
        print("Test light",CurTime(),ply:FlashlightIsOn(),ply:CanUseFlashlight(),ply:Alive())
    end)
    return
end
local origin, start, lamp
local shots = {"off","torch","red","shadow","end"}
local models={}
local stage=0
hook.Add("CreateMove","beam",function(cmd) cmd:SetViewAngles(Angle()) end)
hook.Add("CalcView","beam",function()
    if origin then return {origin=origin,angles=Angle(),fov=65} end
end)
hook.Add("HUDShouldDraw","beam",function() return false end)
hook.Add("Think","beam",function()
    local ply=LocalPlayer()
    if CurTime()<6 or not IsValid(ply) then return end
    if not start then
        start=RealTime()
        for _,key in ipairs({"r_flashlightdepthtexture","r_shadowrendertotexture","r_shadows","r_flashlightmodels","mat_supportflashlight","r_flashlightdrawfrustum","r_newflashlight"}) do
            if GetConVar(key) then print(key,GetConVar(key):GetString()) end
        end
        origin=ply:EyePos()
        for i,mat in ipairs({"lilsource/demo","models/debug/debugwhite"}) do
            local m=ClientsideModel("models/props_c17/oildrum001.mdl",RENDERGROUP_OPAQUE)
            m:SetPos(origin+Vector(112,i==1 and 16 or -16,-24))
            m:SetAngles(Angle())
            m:SetMaterial(mat)
            models[i]=m
        end
    end
    local n=1+math.floor((RealTime()-start)/1.4)
    if n==stage then return end
    stage=n
    if n==2 or n==3 then RunConsoleCommand("beam_flash",n==2 and "1" or "0") end
    if n==3 then
        lamp=ProjectedTexture()
        lamp:SetPos(origin)
        lamp:SetAngles(Angle())
        lamp:SetFOV(48)
        lamp:SetFarZ(500)
        lamp:SetTexture("effects/flashlight001")
        lamp:SetColor(Color(255,0,0))
        lamp:SetBrightness(3)
        lamp:SetEnableShadows(false)
        lamp:Update()
    elseif n==4 then
        lamp:SetEnableShadows(true)
        lamp:Update()
    elseif n==5 then
        lamp:Remove()
    end
    timer.Simple(0.85,function()
        hook.Add("PostRender","beam",function()
            hook.Remove("PostRender","beam")
            local buf=render.Capture({format="png",x=0,y=0,w=ScrW(),h=ScrH(),alpha=false})
            if buf then file.Write("beam_"..shots[n]..".png",buf) end
            file.Append("beam.txt",shots[n].." "..tostring(ply:FlashlightIsOn()).." "..tostring(ply:EyeAngles()).."\n")
            if n==5 then hook.Remove("Think","beam") end
        end)
    end)
end)

-- Diagnostic only. Models opt into the native shader through their own VMTs.
concommand.Add("lil_status",function()
    local mat=Material("lilsource/demo")
    local shader=mat:GetShader() or "unknown"
    local ok=not mat:IsError() and shader=="Gmod-lilToon"
    local text=ok and "Gmod-lilToon 已注册，示例材质识别成功" or ("公共材质不可用，当前 shader 为 "..shader)
    print("[Gmod-lilToon] "..text)
    chat.AddText(ok and Color(122,232,187) or Color(255,150,120),"[Gmod-lilToon] "..text)
    hook.Run("Gmod-lilToonReport")
end)

-- Read through IMaterial, as StudioRender does independently of the shader.
-- Never apply the inspected material to a model or change lighting settings.
concommand.Add("lil_diagnose",function(_,_,args)
    local name=args[1] or "lilsource/coverage_demo"
    if #name>240 or name:find("..",1,true) or name:find("[%c:]") or name:find("^[/\\]") then
        print("[Gmod-lilToon] 请使用 materials/ 下的相对材质名，省略 .vmt。")
        return
    end
    local lines={os.date("%Y-%m-%d %H:%M:%S").." map="..game.GetMap().." material="..name}
    for _,key in ipairs({"dlas_enabled","dlas_max_lights","dlas_firstperson_shadow","mat_queue_mode",
                         "studio_queue_mode","gmod_mcore_test","cl_threaded_bone_setup"}) do
        local setting=GetConVar(key)
        lines[#lines+1]=key.."="..(setting and tostring(setting:GetInt()) or "unknown")
    end
    local function save()
        file.Write("liltoon_diagnose.txt",table.concat(lines,"\n").."\n")
    end
    save()
    local ok,err=pcall(function()
        local mat=Material(name)
        local shader=mat:GetShader()
        lines[#lines+1]="shader="..tostring(shader)
        if mat:IsError() or shader~="Gmod-lilToon" then
            lines[#lines+1]="WARN 材质不可用或使用了其他着色器，请检查路径和回退材质。"
            return
        end
        local count=table.Count(mat:GetKeyValues() or {})
        lines[#lines+1]="keys="..count
        if count==0 then
            lines[#lines+1]="WARN 材质参数不可读，请检查核心版本和 VMT 中的额外变量。"
            return
        end
        local base=mat:GetTexture("$basetexture")
        local flags=mat:GetInt("$flags")
        local cutoff=mat:GetFloat("$alphatestreference")
        lines[#lines+1]="base="..(base and base:GetName() or "nil")
        lines[#lines+1]="fallback="..tostring(mat:GetString("$fallbackmaterial"))
        lines[#lines+1]="alphaTest="..tostring(flags and bit.band(flags,256)~=0).." cutoff="..tostring(cutoff)
        if not base or not flags or (bit.band(flags,256)~=0 and not cutoff) then
            lines[#lines+1]="WARN 无法读回基础纹理、标记或裁切阈值，请检查阴影深度绘制所需参数。"
        end
    end)
    if not ok then lines[#lines+1]="ERROR "..tostring(err) end
    save()
    print("[Gmod-lilToon] garrysmod/data/liltoon_diagnose.txt\n"..table.concat(lines,"\n"))
end)

-- Two self-contained clientside samples. No world entities or player overrides.
local preview
local function sample(frame,x,w,h,name,label)
    local mat=Material("lilsource/"..name)
    local caption=vgui.Create("DLabel",frame)
    caption:SetPos(x,34)
    caption:SetSize(w,26)
    caption:SetFont("DermaDefaultBold")
    caption:SetTextColor(Color(232,239,253))
    caption:SetContentAlignment(5)
    caption:SetText(label)
    if mat:IsError() or mat:GetShader()~="Gmod-lilToon" then
        caption:SetText("材质加载失败 / "..name)
        return
    end
    local panel=vgui.Create("DPanel",frame)
    panel:SetPos(x,66)
    panel:SetSize(w,h)
    function panel:Paint(width,height)
        surface.SetDrawColor(25,32,46,255)
        surface.DrawRect(0,0,width,height)
    end
    local view=vgui.Create("DModelPanel",panel)
    view:Dock(FILL)
    view:SetPaintedManually(true)
    table.insert(frame.samples,view)
    view:SetModel("models/props_c17/oildrum001.mdl")
    view:SetCamPos(Vector(-86,0,32))
    view:SetLookAt(Vector(0,0,23))
    view:SetFOV(41)
    view:SetAmbientLight(Color(175,175,175))
    view:SetDirectionalLight(BOX_TOP,Color(235,235,245))
    view:SetDirectionalLight(BOX_FRONT,Color(208,208,218))
    function view:LayoutEntity(ent)
        ent:SetAngles(Angle(0,frame.yaw,0))
    end
    function view:PreDrawModel()
        render.MaterialOverride(mat)
    end
    function view:PostDrawModel()
        render.MaterialOverride(nil)
    end
end

concommand.Add("lil_p1_preview",function()
    if IsValid(preview) then preview:Remove() end
    local frame=vgui.Create("DFrame")
    preview=frame
    local w=math.floor(math.min(960,ScrW()-32,(ScrH()-32)*1.55))
    local col=math.floor((w-36)/2)
    local h=math.floor(col*1.05)
    frame.yaw=0
    frame.samples={}
    -- Paint both models after the VGUI controls, in the same lighting state.
    function frame:PaintOver()
        for _,view in ipairs(self.samples) do
            view:PaintManual()
            render.SetColorModulation(1,1,1)
            render.SetBlend(1)
        end
    end
    frame:SetSize(w,h+120)
    frame:SetTitle("Gmod-lilToon   /   P1")
    function frame:Paint(width,height)
        surface.SetDrawColor(44,54,73,255)
        surface.DrawRect(0,0,width,height)
        surface.SetDrawColor(34,42,59,255)
        surface.DrawRect(0,0,width,28)
    end
    frame:Center()
    frame:SetDeleteOnClose(true)
    sample(frame,12,col,h,"coverage_demo","4×4 抖动裁切   /   Cutout")
    sample(frame,24+col,col,h,"prepass_demo","透明预绘   /   Prepass")
    local angle=vgui.Create("DNumSlider",frame)
    angle:SetPos(16,h+74)
    angle:SetSize(w-32,32)
    angle:SetText("旋转 / Rotate")
    angle.Label:SetTextColor(Color(232,239,253))
    angle:SetMinMax(-180,180)
    angle:SetDecimals(0)
    angle:SetValue(0)
    function angle:OnValueChanged(value) frame.yaw=value end
    frame:MakePopup()
end)

-- Check once when the client enters a map. Applying the native DLL requires GMod to be closed;
-- the management script performs the verified download and installation outside the game.
local function versionParts(value)
    local text=string.Trim(tostring(value or ""))
    local major,minor,patch=text:match("^v?(%d+)%.(%d+)%.(%d+)$")
    if not major then return nil end
    return tonumber(major),tonumber(minor),tonumber(patch)
end

local function isNewerVersion(latest,current)
    local a,b,c=versionParts(latest)
    if not a then return false end
    local x,y,z=versionParts(current)
    if not x then return false end
    if a~=x then return a>x end
    if b~=y then return b>y end
    return c>z
end

local updateCheckStarted=false
hook.Add("InitPostEntity","GmodLilToon.CheckForUpdates",function()
    if updateCheckStarted then return end
    updateCheckStarted=true
    timer.Simple(15,function()
        if not http or not util or not util.JSONToTable then return end
        http.Fetch("https://api.github.com/repos/SHOOTING-STAR-C/Gmod-lilToon/releases/latest",function(body)
            local release=util.JSONToTable(body or "")
            if not istable(release) or release.draft or release.prerelease or
                not isNewerVersion(release.tag_name,file.Read("addons/lilsource_core/Gmod-lilToon-version.txt","GAME")) then
                return
            end
            Derma_Query(
                "发现 Gmod-lilToon 新版本 "..release.tag_name.."。\n\n请退出 GMod，然后在管理包文件夹双击「06-检查更新.cmd」。脚本会自动下载、校验并安装更新。",
                "Gmod-lilToon 更新",
                "知道了",
                function() end,
                "查看发行说明",
                function()
                    if isstring(release.html_url) and release.html_url:match("^https://github%.com/SHOOTING%-STAR%-C/Gmod%-lilToon/releases/") then
                        gui.OpenURL(release.html_url)
                    end
                end
            )
        end,function() end,{
            ["User-Agent"]="Gmod-lilToon-Updater",
            ["Accept"]="application/vnd.github+json"
        })
    end)
end)

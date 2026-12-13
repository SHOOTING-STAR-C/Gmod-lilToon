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

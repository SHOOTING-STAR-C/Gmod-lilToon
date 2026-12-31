if (style.selected())
    uploadStyle(&pixels, params, fields, style, cap, cap2);
if (layout) {
    LayerConstants data{{}, params, (float)pShaderAPI->CurrentTime()};
    data.set(0, transparent, IS_FLAG_SET(MATERIAL_VAR_ALPHATEST) != 0, cap, cap2);
    data.set(1, on[0], on[1], on[2], on[3]);
    if (on[0])
        data.paint(2, COLOR2ND, MAIN2NDTEXUV, MAIN2NDTEX_SCROLLROTATE, MAIN2NDTEXANGLE,
                   MAIN2NDTEXBLENDMODE, MAIN2NDENABLELIGHTING, MAIN2NDTEXALPHAMODE, MAIN2NDTEX_CULL,
                   MAIN2NDTEXISDECAL, MAIN2NDTEXISMSDF, MAIN2NDTEXSHOULDCOPY,
                   MAIN2NDTEXSHOULDFLIPCOPY);
    if (on[1])
        data.paint(7, COLOR3RD, MAIN3RDTEXUV, MAIN3RDTEX_SCROLLROTATE, MAIN3RDTEXANGLE,
                   MAIN3RDTEXBLENDMODE, MAIN3RDENABLELIGHTING, MAIN3RDTEXALPHAMODE, MAIN3RDTEX_CULL,
                   MAIN3RDTEXISDECAL, MAIN3RDTEXISMSDF, MAIN3RDTEXSHOULDCOPY,
                   MAIN3RDTEXSHOULDFLIPCOPY);
    if (on[2])
        data.emission(12, EMISSIONCOLOR, EMISSIONMAPUV, EMISSIONMAP_SCROLLROTATE, EMISSIONBLENDMODE,
                      EMISSIONBLEND, EMISSIONBLINK, EMISSIONFLUORESCENCE, EMISSIONMAINSTRENGTH,
                      EMISSIONBLENDMASKUV, EMISSIONBLENDMASK_SCROLLROTATE);
    if (on[3])
        data.emission(18, EMISSION2NDCOLOR, EMISSION2NDMAPUV, EMISSION2NDMAP_SCROLLROTATE,
                      EMISSION2NDBLENDMODE, EMISSION2NDBLEND, EMISSION2NDBLINK,
                      EMISSION2NDFLUORESCENCE, EMISSION2NDMAINSTRENGTH, EMISSION2NDBLENDMASKUV,
                      EMISSION2NDBLENDMASK_SCROLLROTATE);
    pixels.SetPixelShaderConstant(32, &data.rows[0][0], 25);
}
// c64..c127 match the declarations in src/shaders/surface_ps30.hlsl.
auto set = [&](int reg, float x, float y, float z, float w) {
    float v[] = {x, y, z, w};
    if (reg == 67 || reg == 72 || reg == 73 || reg == 87 || reg == 112 || reg == 118)
        fields.adjust(reg, v);
    if (reg == 72 && maskFields)
        v[0] = maskFields->bias;
    if (reg == 112 && faces)
        v[2] = faces->bias;
    pixels.SetPixelShaderConstant(reg, v);
};
auto f = [&](int index) { return params[index]->GetFloatValue(); };
float color[4] = {1, 1, 1, 1};
ComputeModulationColor(color);
for (int i = 0; i < 3; ++i)
    if (color[i] <= 1)
        color[i] = GammaToLinear(color[i]);
float linearTint[4];
params[MAINCOLOR]->GetVecValue(linearTint, 4);
for (int i = 0; i < 4; ++i)
    color[i] *= linearTint[i];
pixels.SetPixelShaderConstant(64, color);
params[SHADOWCOLOR]->GetVecValue(color, 3);
fields.tint(65, color);
pixels.SetPixelShaderConstant(65, color);
params[SHADOW2NDCOLOR]->GetVecValue(color, 4);
fields.tint(66, color);
pixels.SetPixelShaderConstant(66, color);
set(67, f(SHADOWBORDER), f(SHADOWBLUR), f(SHADOW2NDBORDER), f(SHADOW2NDBLUR));
if (cap || cap2 || reflection || glitter || edges) {
    set(68, f(MATCAPBLEND), f(MATCAPMAINSTRENGTH), f(MATCAPENABLELIGHTING),
        params[MATCAPBLENDMODE]->GetIntValue());
    pShaderAPI->GetWorldSpaceCameraPosition(color);
    pixels.SetPixelShaderConstant(69, color);
    float view[16] = {};
    pShaderAPI->GetMatrix(MATERIAL_VIEW, view);
    set(70, view[0], view[4], view[8], 0);
    set(71, view[1], view[5], view[9], 0);
}
set(72, f(BUMPSCALE), f(SHADOWSTRENGTH), f(MATCAPZROTCANCEL), f(MATCAPSHADOWMASK));
set(73, f(MONOCHROMELIGHTING), f(ASUNLIT), lightLift, splitCube ? f(REFLECTIONCUBERANGE) : 0);
auto vector = [&](int reg, int id) {
    float value[4] = {};
    params[id]->GetVecValue(value, 4);
    if (reg == 117)
        fields.tint(reg, value);
    pixels.SetPixelShaderConstant(reg, value);
};
if (extended) {
    pixels.SetPixelShaderConstant(74, hsvg);
    set(75, masked ? (float)maskMode : 0, f(ALPHAMASKSCALE), f(ALPHAMASKVALUE), first);
    vector(76, ALPHAMASKUV);
    pixels.SetPixelShaderConstant(77, normalST);
    vector(78, BUMP2NDUV);
    set(79, tone, gradation, f(BUMP2NDSCALE), second);

    if (!rtx)
        uploadMainUV(pShaderAPI, &pixels, mainST, motion, animated, rawBC, pass,
                     params[BASETEXTURETRANSFORM]->GetMatrixValue().Base(), prepass, false);
}
if (cap) {
    vector(91, MATCAPCOLOR);
}
if (cap2) {
    vector(92, MATCAP2NDCOLOR);
    set(93, f(MATCAP2NDBLEND), f(MATCAP2NDMAINSTRENGTH), f(MATCAP2NDENABLELIGHTING),
        f(MATCAP2NDBLENDMODE));
}
if (cap || cap2) {
    set(94, f(MATCAPNORMALSTRENGTH), f(MATCAP2NDNORMALSTRENGTH), f(MATCAP2NDZROTCANCEL),
        f(MATCAP2NDSHADOWMASK));
}
if ((style.selected() || sparse) && !edges)
    set(102, 0, 0, 0, 0);
if (edges) {
    vector(95, RIMCOLOR);
    set(96, f(RIMBORDER), f(RIMBLUR), f(RIMFRESNELPOWER), f(RIMMAINSTRENGTH));
    set(97, f(RIMENABLELIGHTING), f(RIMSHADOWMASK), f(RIMBLENDMODE), f(RIMNORMALSTRENGTH));
    vector(98, RIMSHADECOLOR);
    set(99, f(RIMSHADEBORDER), f(RIMSHADEBLUR), f(RIMSHADEFRESNELPOWER), f(RIMSHADENORMALSTRENGTH));
    vector(100, BACKLIGHTCOLOR);
    set(101, f(BACKLIGHTBORDER), f(BACKLIGHTBLUR), f(BACKLIGHTDIRECTIVITY), f(BACKLIGHTVIEWSTRENGTH));
    set(102, f(USERIM), f(USERIMSHADE), f(USEBACKLIGHT), f(BACKLIGHTMAINSTRENGTH));
}
if (reflection) {
    vector(103, REFLECTIONCOLOR);
    vector(104, REFLECTIONCUBECOLOR);
    set(105, f(METALLIC), f(SMOOTHNESS), f(APPLYSPECULAR), f(SPECULARTOON));
    set(106, f(SPECULARBORDER), f(SPECULARBLUR), f(REFLECTIONBLENDMODE),
        f(REFLECTIONCUBEENABLELIGHTING));
}
if (glitter) {
    vector(107, GLITTERCOLOR);
    vector(108, GLITTERPARAMS1);
    vector(109, GLITTERPARAMS2);
    set(110, f(GLITTERMAINSTRENGTH), f(GLITTERSHADOWMASK), f(GLITTERENABLELIGHTING),
        f(GLITTERSENSITIVITY));
    set(111, f(GLITTERPOSTCONTRAST), f(GLITTERSCALERANDOMIZE), f(GLITTERNORMALSTRENGTH),
        f(GLITTERVRPARALLAXSTRENGTH));
}
set(112, f(LIGHTMINLIMIT), f(LIGHTMAXLIMIT), f(FLIPNORMAL), f(BACKLIGHTBACKFACEMASK));
if (edges) {
    set(113, f(RIMDIRSTRENGTH), f(RIMDIRRANGE), f(RIMINDIRRANGE), f(RIMINDIRBORDER));
    vector(114, RIMINDIRCOLOR);
}
set(115, f(RIMINDIRBLUR), f(BACKLIGHTNORMALSTRENGTH), f(SHADOWBORDERRANGE), f(SHADOWMAINSTRENGTH));
vector(116, SHADOWBORDERCOLOR);
vector(117, SHADOW3RDCOLOR);
set(118, f(SHADOW3RDBORDER), f(SHADOW3RDBLUR), f(USESHADOW), f(SHADOWENVSTRENGTH));
if (glitter || edges)
    set(119, glitter ? (float)pShaderAPI->CurrentTime() * 0.05f : 0, f(RIMBACKFACEMASK),
        f(GLITTERBACKFACEMASK), 0);
if (glitter) {
    vector(123, GLITTERCOLORUV);
}
if (cap2)
    vector(124, MATCAP2NDMASKUV);
set(120, f(MATCAPLOD), f(MATCAP2NDLOD), f(REFLECTANCE),
    params[REFLECTIONCUBETEX]->IsTexture() && params[APPLYREFLECTION]->GetIntValue());
set(121, f(MATCAPAPPLYTRANSPARENCY), f(MATCAP2NDAPPLYTRANSPARENCY), f(RIMAPPLYTRANSPARENCY),
    f(GLITTERAPPLYTRANSPARENCY));
set(122, IS_FLAG_SET(MATERIAL_VAR_TRANSLUCENT) && params[PREMULTIPLY]->GetIntValue(),
    f(REFLECTIONAPPLYTRANSPARENCY), f(MATCAPPERSPECTIVE), f(MATCAP2NDPERSPECTIVE));
set(125, f(AASTRENGTH), f(SPECULARNORMALSTRENGTH), f(REFLECTIONNORMALSTRENGTH), rawBC);
if (cap)
    vector(126, MATCAPUV);
if (cap2)
    vector(127, MATCAP2NDUV);

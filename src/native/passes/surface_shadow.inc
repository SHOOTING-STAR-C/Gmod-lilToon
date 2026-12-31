SetInitialShadowState();
if (rtx) {
    pShaderShadow->DrawFlags(SHADER_DRAW_POSITION | SHADER_DRAW_NORMAL | SHADER_DRAW_TEXCOORD0);
    pShaderShadow->EnableTexture(SHADER_SAMPLER0, true);
    materialState(pShaderShadow, pass, false, preCutoff, params[PREMULTIPLY]->GetIntValue() != 0,
                  params[TRANSPARENTZWRITE]->GetIntValue() != 0);
    if (hull) {
        pShaderShadow->EnableCulling(false);
        pShaderShadow->EnableTexture(SHADER_SAMPLER1, true);
        pShaderShadow->EnableTexture(SHADER_SAMPLER2, true);
        pShaderShadow->EnableTexture(SHADER_SAMPLER3, true);
    }
    Draw();
    return;
}
pShaderShadow->VertexShaderVertexFormat(VERTEX_POSITION | VERTEX_NORMAL | VERTEX_FORMAT_COMPRESSED, 1,
                                        0, 4);
pShaderShadow->EnableTexture(SHADER_SAMPLER0, true);
pShaderShadow->EnableSRGBRead(SHADER_SAMPLER0, true);
pShaderShadow->EnableTexture(SHADER_SAMPLER1, first);
pShaderShadow->EnableTexture(SHADER_SAMPLER2, cap);
pShaderShadow->EnableSRGBRead(SHADER_SAMPLER2, cap);
pShaderShadow->EnableTexture(SHADER_SAMPLER3, cap);
pShaderShadow->EnableSRGBRead(SHADER_SAMPLER3, cap && rawBC);
bool enabled[] = {cap2, cap2, reflection, reflection && !sharedMetal, reflection, glitter};
for (int i = 0; i < 6; i++) {
    auto slot = static_cast<Sampler_t>(4 + i);
    pShaderShadow->EnableTexture(slot, enabled[i]);
    pShaderShadow->EnableSRGBRead(slot, enabled[i] && i != 4 && (rawBC || i == 0 || i == 2 || i == 5));
}
pShaderShadow->EnableTexture(SHADER_SAMPLER10, splitCube);
pShaderShadow->EnableSRGBRead(SHADER_SAMPLER10, false);
if (layout) {
    auto enable = [&](int index, bool active, bool srgb) {
        auto sampler = static_cast<Sampler_t>(index);
        pShaderShadow->EnableTexture(sampler, active);
        pShaderShadow->EnableSRGBRead(sampler, active && srgb);
    };
    const bool extra[] = {adjust, gradation > 0, second, second};
    for (int j = 0; j < 4; ++j) {
        bool msdf = (j == 0 && params[MAIN2NDTEXISMSDF]->GetIntValue()) ||
                    (j == 1 && params[MAIN3RDTEXISMSDF]->GetIntValue());
        enable(11 + j, on[j], !msdf);
        if (maskSlots && maskSlots[j])
            enable(maskSlots[j], on[j], j >= 2);
        if (detailSlots && detailSlots[j])
            enable(detailSlots[j], extra[j], false);
    }
    enable(15, masked, false);
    // Layered reflection has a fixed metal slot, including when s6 and s7 share a map.
    if (sharedMetal)
        enable(7, true, true);
} else if (extended) {
    const bool extra[] = {adjust, gradation > 0, masked, second, second};
    for (int j = 0; j < 5; ++j) {
        auto slot = static_cast<Sampler_t>(11 + j);
        pShaderShadow->EnableTexture(slot, extra[j]);
        pShaderShadow->EnableSRGBRead(slot, false);
    }
}
if (style.selected()) {
    for (int j = 0; j < 9; ++j) {
        if (!style.active[j])
            continue;
        auto slot = static_cast<Sampler_t>(style.slot(j));
        pShaderShadow->EnableTexture(slot, true);
        pShaderShadow->EnableSRGBRead(slot, j >= 3 && j <= 5);
    }
    if (sharedMetal) {
        pShaderShadow->EnableTexture(SHADER_SAMPLER7, true);
        pShaderShadow->EnableSRGBRead(SHADER_SAMPLER7, true);
    }
}
if(sceneRead && geometryEnabled(fields.light)) {
    pShaderShadow->EnableTexture(SHADER_SAMPLER9,true);
    pShaderShadow->EnableSRGBRead(SHADER_SAMPLER9,true);
}
// Gamma-space additive effects from Unity's built-in pipeline.
// Leave all regular surfaces and existing VMTs in sRGB mode.
const bool gammaAdd = fields.light && fields.light->valid && fields.light->gammaadd[0] > 0 &&
                      IS_FLAG_SET(MATERIAL_VAR_ADDITIVE) && pass.transparent;
pShaderShadow->EnableSRGBWrite(!gammaAdd);
materialState(pShaderShadow, pass, prepass, preCutoff, params[PREMULTIPLY]->GetIntValue() != 0,
              params[TRANSPARENTZWRITE]->GetIntValue() != 0);
pShaderShadow->SetVertexShader(geometryEnabled(fields.light) ? "lilsrc_geometry_vs30" : "lilsrc_model_vs30", 0);
pShaderShadow->SetPixelShader(binding.shader(), 0);

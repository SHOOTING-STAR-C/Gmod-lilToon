if (!rtx && sceneRead && geometryEnabled(fields.light))
    pShaderAPI->BindStandardTexture(SHADER_SAMPLER9,TEXTURE_FRAME_BUFFER_FULL_TEXTURE_0);
BindTexture(SHADER_SAMPLER0, BASETEXTURE, FRAME);
if (first)
    BindTexture(SHADER_SAMPLER1, BUMPMAP);
auto bind = [&](Sampler_t slot, int id) {
    if (params[id]->IsTexture())
        BindTexture(slot, id);
    else
        pShaderAPI->BindStandardTexture(slot, TEXTURE_WHITE);
};
if (layout) {
    for (int j = 0; j < 4; ++j) {
        if (!on[j])
            continue;
        bind(static_cast<Sampler_t>(11 + j), maps[j]);
        if (maskSlots && maskSlots[j])
            bind(static_cast<Sampler_t>(maskSlots[j]), masks[j]);
    }
    if (masked)
        bind(SHADER_SAMPLER15, ALPHAMASK);
    if (detailSlots) {
        if (adjust)
            bind(static_cast<Sampler_t>(detailSlots[0]), MAINCOLORADJUSTMASK);
        if (gradation > 0)
            bind(static_cast<Sampler_t>(detailSlots[1]), MAINGRADATIONTEX);
        if (second) {
            bind(static_cast<Sampler_t>(detailSlots[2]), BUMP2NDMAP);
            bind(static_cast<Sampler_t>(detailSlots[3]), BUMP2NDSCALEMASK);
        }
    }
    if (sharedMetal)
        bind(SHADER_SAMPLER7, REFLECTIONCOLORTEX);
} else {
    if (adjust)
        bind(SHADER_SAMPLER11, MAINCOLORADJUSTMASK);
    if (gradation > 0)
        bind(SHADER_SAMPLER12, MAINGRADATIONTEX);
    if (masked)
        bind(SHADER_SAMPLER13, ALPHAMASK);
    if (second) {
        BindTexture(SHADER_SAMPLER14, BUMP2NDMAP);
        bind(SHADER_SAMPLER15, BUMP2NDSCALEMASK);
    }
}
if (style.selected()) {
    for (int j = 0; j < 9; ++j)
        if (style.active[j])
            BindTexture(static_cast<Sampler_t>(style.slot(j)), style.ids[j]);
    if (sharedMetal && !layout)
        bind(SHADER_SAMPLER7, REFLECTIONCOLORTEX);
}
if (cap2) {
    BindTexture(SHADER_SAMPLER4, MATCAP2NDTEX);
    bind(SHADER_SAMPLER5, MATCAP2NDBLENDMASK);
}
if (reflection) {
    bind(SHADER_SAMPLER6, REFLECTIONCOLORTEX);
    if (!sharedMetal)
        bind(SHADER_SAMPLER7, METALLICGLOSSMAP);
    if (params[REFLECTIONCUBETEX]->IsTexture())
        BindTexture(SHADER_SAMPLER8, REFLECTIONCUBETEX);
    if (splitCube)
        BindTexture(SHADER_SAMPLER10, REFLECTIONCUBEHIGH);
}
if (glitter)
    bind(SHADER_SAMPLER9, GLITTERCOLORTEX);
if (cap) {
    BindTexture(SHADER_SAMPLER2, MATCAPTEX);
    if (params[MATCAPBLENDMASK]->IsTexture())
        BindTexture(SHADER_SAMPLER3, MATCAPBLENDMASK);
    else
        pShaderAPI->BindStandardTexture(SHADER_SAMPLER3, TEXTURE_WHITE);
}

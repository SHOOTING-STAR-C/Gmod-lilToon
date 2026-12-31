// Capture the full parameter block before the SM3 register remap.
if (rtx) {
    LightState_t state{};
    pShaderAPI->GetDX9LightState(&state);
    uploadMainLight(pShaderAPI, state, set);
    pShaderAPI->SetPixelShaderStateAmbientLightCube(0);
    const float ambient = pShaderAPI->GetAmbientLightCubeLuminance();
    for (int i = 80; i < 86; ++i)
        set(i, ambient, ambient, ambient, 0);

    rtxliltoon_Draw data{sizeof(rtxliltoon_Draw), RTXLILTOON_ABI_VERSION, RTXLILTOON_PARAMETER_SCHEMA, 1};
    static_assert(sizeof(data.rows) == sizeof(pixels.rows));
    memcpy(data.rows, pixels.rows, sizeof(data.rows));
    auto &r = data.rows;
    memcpy(r, params[BASETEXTURETRANSFORM]->GetMatrixValue().Base(), 2 * sizeof(r[0]));
    memcpy(r[2], mainST, sizeof(r[2]));
    if (rawBC) {
        r[2][1] *= -1;
        r[2][3] += mainST[1];
    }
    r[3][0] = 1;
    if (animated)
        LayerMath::motion(r[3], motion, motion[2], (float)pShaderAPI->CurrentTime(), false);
    if (pass.detail(false, false)) {
        pass.upload(&pixels, r[2], r[3], params[BASETEXTURETRANSFORM]->GetMatrixValue().Base(), false, false);
        memcpy(r[57], pixels.rows[57], 4 * sizeof(r[0]));
        memcpy(r[128], pixels.rows[128], 4 * sizeof(r[0]));
        memcpy(r[143], pixels.rows[143], 5 * sizeof(r[0]));
    }
    if (first && !extended)
        memcpy(r[77], normalST, sizeof(r[77]));

    auto slot = [&](int n) -> float {
        if (n <= 0 || n >= 16) return 0;
        data.textureMask |= 1u << n;
        return (float)n;
    };
    for (int i = 0; i < 4; ++i) {
        if (layout && on[i]) {
            r[4][i] = slot(11 + i);
            if (maskSlots) r[5][i] = slot(maskSlots[i]);
        }
    }
    if (!layout || detailSlots) {
        if (adjust) r[6][0] = slot(layout ? detailSlots[0] : 11);
        if (gradation > 0) r[6][1] = slot(layout ? detailSlots[1] : 12);
        if (second) {
            r[6][2] = slot(layout ? detailSlots[2] : 14);
            r[6][3] = slot(layout ? detailSlots[3] : 15);
        }
    }
    if (style.selected())
        for (int i = 0; i < 9; ++i)
            if (style.active[i]) r[7 + i / 4][i % 4] = slot(style.slot(i));
    if (masked) r[10][0] = slot(layout ? 15 : 13);
    if (first) r[10][1] = slot(1);
    if (cap) { r[10][2] = slot(2); slot(3); }
    if (cap2) { r[10][3] = slot(4); slot(5); }
    if (glitter) r[11][0] = slot(9);
    if (reflection) {
        r[11][1] = slot(6);
        r[11][2] = sharedMetal ? 6.f : slot(7);
    }
    if (reflection && r[120][3] && !hull) {
        slot(8);
        if (splitCube) slot(10);
    }
    r[14][3] = pass.threshold();
    r[15][3] = fields.light && fields.light->valid ? fields.light->widthUV[0] : 0;
    if (hull) {
        // The shell owns its samplers, independent of the main layout.
        data.textureMask = 1;
        const auto &ink = OutlineOptions::read(params[OUTLINEZBIAS], params[OUTLINEZBIAS]->GetStringValue());
        r[11][3] = f(OUTLINEWIDTH) / 2.54f;
        params[OUTLINECOLOR]->GetVecValue(r[12], 4);
        r[15][0] = 1;
        r[15][1] = clamp(f(OUTLINEFIXWIDTH), 0.f, 1.f);
        r[15][2] = ink.bias;
        r[31][0] = f(OUTLINEENABLELIGHTING);
        r[31][1] = ink.extended;
        pShaderAPI->GetWorldSpaceCameraPosition(r[69]);
        bind(SHADER_SAMPLER1, OUTLINETEX);
        r[31][3] = slot(1);
        if (masked) {
            bind(SHADER_SAMPLER2, ALPHAMASK);
            r[10][0] = slot(2);
        }
        if (params[OUTLINEWIDTHMASK]->IsTexture()) {
            bind(SHADER_SAMPLER3, OUTLINEWIDTHMASK);
            r[31][2] = slot(3);
        }
        if (ink.extended) {
            for (int j = 0; j < 4; ++j) {
                r[136][j] = ink.uv[j];
                r[138][j] = ink.hsvg[j];
                r[139][j] = ink.lit[j];
                r[140][j] = ink.light[j];
            }
            r[140][3] = ink.hsvg.present;
            if (rawBC) {
                r[136][3] += r[136][1];
                r[136][1] *= -1;
            }
            LayerMath::motion(r[137], ink.motion.v, ink.motion[2], (float)pShaderAPI->CurrentTime(), false);
            float view[16];
            pShaderAPI->GetMatrix(MATERIAL_VIEW, view);
            for (int j = 0; j < 3; ++j) {
                r[141][j] = view[4 * j];
                r[142][j] = view[4 * j + 1];
            }
        }
    }
    // Only animated rows carry time since the entire block is part of the cache key.
    r[13][1] = style.selected();
    r[13][2] = rawBC;
    r[13][3] = state.m_bAmbientLight;
    const float strength = binding.legacy ? 1.f : fields.vertexLightStrength();
    const int count = strength > 0 ? clamp(state.m_nNumLights - 1, 0, 3) : 0;
    r[14][0] = (float)count;
    r[14][1] = transparent;
    r[14][2] = pass.cutout;
    for (int j = 0; j < count; ++j) {
        const LightDesc_t &light = pShaderAPI->GetLight(j + 1);
        const bool local = light.m_Type != MATERIAL_LIGHT_DIRECTIONAL;
        const bool spot = light.m_Type == MATERIAL_LIGHT_SPOT;
        const Vector position = local ? light.m_Position : -light.m_Direction;
        float source[5][4] = {
            {position.x, position.y, position.z, (float)local},
            {light.m_Color.x * strength, light.m_Color.y * strength, light.m_Color.z * strength, 0},
            {local ? light.m_Attenuation0 : 1, local ? light.m_Attenuation1 : 0,
             local ? light.m_Attenuation2 : 0, local ? light.m_Range : 0},
            {}, {}
        };
        if (spot) {
            memcpy(source[3], light.m_Direction.Base(), 3 * sizeof(float));
            source[3][3] = light.m_PhiDot;
            source[4][0] = 1.f / MAX(light.m_ThetaDot - light.m_PhiDot, 0.0001f);
            source[4][1] = MAX(light.m_Falloff, 0.001f);
        }
        memcpy(r[16 + j * 5], source, sizeof(source));
    }
    if (beginRtxToon(data)) {
        struct Scope { ~Scope() { endRtxToon(); } } scope;
        Draw();
    } else if (!hull) {
        Draw();
    }
    return;
}

// Source supplies a separate draw for each projected light. Do not replay the
// base material, self illumination, transparent prepass or outline in that draw.
if (UsingFlashlight(params)) {
    trace.stage("flashlight.state");
    SHADOW_STATE {
        SetInitialShadowState();
        pShaderShadow->VertexShaderVertexFormat(VERTEX_POSITION | VERTEX_NORMAL | VERTEX_FORMAT_COMPRESSED,
                                                1, nullptr, 4);
        materialState(pShaderShadow, pass, false, preCutoff, false, false);
        pShaderShadow->EnableDepthWrites(false);
        pShaderShadow->EnableAlphaWrites(false);
        if (!transparent && (!faces || !faces->write.present || faces->write[0]))
            pShaderShadow->DepthFunc(SHADER_DEPTHFUNC_EQUAL);
        pShaderShadow->EnableBlending(true);
        pShaderShadow->BlendOp(SHADER_BLEND_OP_ADD);
        pShaderShadow->BlendFunc(transparent ? SHADER_BLEND_SRC_ALPHA : SHADER_BLEND_ONE, SHADER_BLEND_ONE);
        pShaderShadow->EnableSRGBWrite(true);
        for (int slot : {0, 1, 2, 7, 8, 11, 12, 13, 14, 15}) {
            auto sampler = static_cast<Sampler_t>(slot);
            pShaderShadow->EnableTexture(sampler, true);
            pShaderShadow->EnableSRGBRead(sampler, slot == 0 || slot == 7);
        }
        pShaderShadow->SetShadowDepthFiltering(SHADER_SAMPLER8);
        pShaderShadow->SetVertexShader(geometryEnabled(fields.light) ? "lilsrc_geometry_vs30" : "lilsrc_model_vs30", 0);
        pShaderShadow->SetPixelShader("lilsrc_flashlight_ps30", 0);
    }
    DYNAMIC_STATE {
        trace.stage("flashlight.light");
        pShaderAPI->SetDefaultState();
        VMatrix projection;
        ITexture *depth = nullptr;
        const auto &light = pShaderAPI->GetFlashlightStateEx(projection, &depth);
        const bool shadows = light.m_bEnableShadows && depth && !IsErrorTexture(depth);
        const bool cookie = light.m_pSpotlightTexture && !IsErrorTexture(light.m_pSpotlightTexture);
        if (cookie)
            BindTexture(SHADER_SAMPLER7, light.m_pSpotlightTexture, light.m_nSpotlightTextureFrame);
        else
            pShaderAPI->BindStandardTexture(SHADER_SAMPLER7, TEXTURE_WHITE);
        if (shadows)
            BindTexture(SHADER_SAMPLER8, depth);
        else
            pShaderAPI->BindStandardTexture(SHADER_SAMPLER8, TEXTURE_WHITE);
        const float shadowMode = !shadows ? 0 : g_pHardwareConfig->GetShadowFilterMode() == 0 ? 1 : 2;
        const auto &pos = light.m_vecLightOrigin;
        float origin[4] = {pos.x, pos.y, pos.z, shadowMode};
        float falloff[4] = {light.m_fConstantAtten, light.m_fLinearAtten, light.m_fQuadraticAtten, light.m_FarZ};
        PixelBlock pixels{};
        pixels.SetPixelShaderConstant(80, projection.Base(), 4);
        pixels.SetPixelShaderConstant(84, origin);
        pixels.SetPixelShaderConstant(85, falloff);
        // Match the SDK SetFlashLightColorFromState exposure and blend convention.
        float scale = g_pHardwareConfig->GetHDREnabled() ? 0.25f : 2.0f;
        if (g_pHardwareConfig->UsesSRGBCorrectBlending())
            scale *= 2.5f;
        float rgb[4] = {scale * light.m_Color[0], scale * light.m_Color[1], scale * light.m_Color[2],
                        shadows ? light.m_flShadowAtten : 0.0f};
        fields.adjust(87, rgb);
        static thread_local unsigned seen = 0;
        const unsigned bit = 1u << int(shadowMode);
        if (!(seen & bit)) {
            Diag::info("flashlight cookie=%d shadow=%.0f far=%.2f rgb=%.3f/%.3f/%.3f", cookie, shadowMode,
                       falloff[3], rgb[0], rgb[1], rgb[2]);
            seen |= bit;
        }
        trace.stage("flashlight.surface");
        pixels.SetPixelShaderConstant(87, rgb);
        BindTexture(SHADER_SAMPLER0, BASETEXTURE, FRAME);
        auto bindMap = [&](Sampler_t sampler, int id, bool active) {
            if (active && params[id]->IsTexture())
                BindTexture(sampler, id);
            else
                pShaderAPI->BindStandardTexture(sampler, TEXTURE_WHITE);
        };
        bindMap(SHADER_SAMPLER1, BUMPMAP, first);
        bindMap(SHADER_SAMPLER2, SHADOWSTRENGTHMASK, params[USESHADOW]->GetFloatValue() > 0);
        bindMap(SHADER_SAMPLER11, MAINCOLORADJUSTMASK, adjust);
        bindMap(SHADER_SAMPLER12, MAINGRADATIONTEX, gradation > 0);
        bindMap(SHADER_SAMPLER13, ALPHAMASK, masked);
        bindMap(SHADER_SAMPLER14, BUMP2NDMAP, second);
        bindMap(SHADER_SAMPLER15, BUMP2NDSCALEMASK, second);

        auto f = [&](int id) { return params[id]->GetFloatValue(); };
        float color[4] = {1, 1, 1, 1}, linearTint[4];
        ComputeModulationColor(color);
        params[MAINCOLOR]->GetVecValue(linearTint, 4);
        for (int i = 0; i < 4; ++i) {
            if (i < 3 && color[i] <= 1)
                color[i] = GammaToLinear(color[i]);
            color[i] *= linearTint[i];
        }
        pixels.SetPixelShaderConstant(64, color);
        float probe[4] = {f(MONOCHROMELIGHTING), f(ASUNLIT)};
        float limits[4] = {f(LIGHTMINLIMIT), f(LIGHTMAXLIMIT)};
        fields.adjust(73, probe);
        fields.adjust(112, limits);
        float controls[4] = {maskFields ? maskFields->bias : f(BUMPSCALE), faces ? faces->bias : f(FLIPNORMAL),
                             probe[0], probe[1]};
        float alpha[4] = {masked ? float(maskMode) : 0, f(ALPHAMASKSCALE), f(ALPHAMASKVALUE), float(first)};
        float flags[4] = {float(tone), gradation, f(BUMP2NDSCALE), float(second)};
        pixels.SetPixelShaderConstant(72, controls);
        pixels.SetPixelShaderConstant(74, hsvg);
        pixels.SetPixelShaderConstant(75, alpha);
        params[ALPHAMASKUV]->GetVecValue(pixels.rows[76], 4);
        pixels.SetPixelShaderConstant(77, normalST);
        params[BUMP2NDUV]->GetVecValue(pixels.rows[78], 4);
        pixels.SetPixelShaderConstant(79, flags);
        // Keep the original 20 live rows. An additive light needs no ambient floor.
        float bands[4] = {f(SHADOWBORDER), f(SHADOWBLUR)};
        fields.adjust(67, bands);
        limits[0] = f(SHADOWNORMALSTRENGTH);
        limits[2] = bands[0];
        limits[3] = bands[1];
        pixels.SetPixelShaderConstant(112, limits);
        float shade[4] = {};
        params[SHADOWCOLOR]->GetVecValue(shade, 3);
        fields.tint(65, shade);
        const float strength = clamp(f(USESHADOW) * (fields.shade ? fields.shade->bias : f(SHADOWSTRENGTH)), 0.f, 1.f);
        for (int j = 0; j < 3; ++j)
            shade[j] = 1.f + (clamp(shade[j], 0.f, 1.f) - 1.f) * strength;
        shade[3] = float(rawBC);
        pixels.SetPixelShaderConstant(125, shade);

        float zero[4] = {};
        pShaderAPI->SetVertexShaderConstant(50, zero);
        uploadGeometry(pShaderAPI, fields.light);
        const auto *matrix = params[BASETEXTURETRANSFORM]->GetMatrixValue().Base();
        pShaderAPI->SetVertexShaderConstant(48, matrix, 2);
        uploadMainUV(pShaderAPI, &pixels, mainST, motion, animated, rawBC, pass, matrix, false, false);
        pShaderAPI->SetVertexShaderIndex(4 + 2 * (pShaderAPI->GetCurrentNumBones() > 0) +
                                         (vertexCompression == VERTEX_COMPRESSION_ON));
        pixels.submitFlashlight(pShaderAPI);
    }
    trace.stage("flashlight.draw");
    Draw();
    return;
}

// The SDK exposes culling on/off in the shadow state. Cull the front via VFACE
// instead of mutating the engine's global winding state. Only enabled materials draw.
if (params[USEOUTLINE]->GetIntValue() && params[OUTLINEWIDTH]->GetFloatValue() > 0) {
    trace.stage("outline.state");
    const auto &pack = OutlineOptions::read(params[OUTLINEZBIAS], params[OUTLINEZBIAS]->GetStringValue());
    if (pShaderShadow && !pack.valid)
        Diag::warning("Gmod-lilToon: invalid outline parameters. Ignoring invalid fields.\n");
    const bool cutout = IS_FLAG_SET(MATERIAL_VAR_ALPHATEST);
    SHADOW_STATE {
        SetInitialShadowState();
        pShaderShadow->VertexShaderVertexFormat(VERTEX_POSITION | VERTEX_NORMAL | VERTEX_FORMAT_COMPRESSED, 1, 0,
                                                4);
        pShaderShadow->EnableCulling(false);
        pShaderShadow->DepthFunc(SHADER_DEPTHFUNC_NEAREROREQUAL);
        pShaderShadow->EnableDepthWrites(!transparent);
        pShaderShadow->EnableAlphaTest(cutout || !transparent || pass.tinyCut());
        if (!cutout && (!transparent || pass.tinyCut()))
            pShaderShadow->AlphaFunc(SHADER_ALPHAFUNC_GEQUAL, 1.f / 255.f);
        if (cutout) {
            if (pass.mode(false) == 1 || pass.mode(false) == 2)
                pShaderShadow->AlphaFunc(SHADER_ALPHAFUNC_GREATER, 0);
            else
                pShaderShadow->AlphaFunc(SHADER_ALPHAFUNC_GEQUAL, pass.threshold());
            if (pass.atoc())
                pShaderShadow->EnableAlphaToCoverage(true);
        }
        if (transparent) {
            pShaderShadow->EnableBlending(true);
            pShaderShadow->BlendFunc(params[PREMULTIPLY]->GetIntValue() ? SHADER_BLEND_ONE
                                                                        : SHADER_BLEND_SRC_ALPHA,
                                     SHADER_BLEND_ONE_MINUS_SRC_ALPHA);
        }
        for (int j = 0; j < 3; ++j) {
            auto slot = static_cast<Sampler_t>(j);
            pShaderShadow->EnableTexture(slot, true);
            pShaderShadow->EnableSRGBRead(slot, j == 1);
        }
        pShaderShadow->EnableSRGBWrite(true);
        pShaderShadow->SetVertexShader(geometryEnabled(fields.light) ? "lilsrc_geometry_vs30" : "lilsrc_model_vs30", 0);
        pShaderShadow->SetPixelShader("lilsrc_surface_ps30", 0);
    }
    DYNAMIC_STATE {
        pShaderAPI->SetDefaultState();
        PixelBlock pixels{};
        auto f = [&](int id) { return params[id]->GetFloatValue(); };
        if (transparent || cutout)
            BindTexture(SHADER_SAMPLER0, BASETEXTURE, FRAME);
        else
            pShaderAPI->BindStandardTexture(SHADER_SAMPLER0, TEXTURE_WHITE);
        if (params[OUTLINETEX]->IsTexture())
            BindTexture(SHADER_SAMPLER1, OUTLINETEX);
        else
            pShaderAPI->BindStandardTexture(SHADER_SAMPLER1, TEXTURE_WHITE);
        if (masked && params[ALPHAMASK]->IsTexture())
            BindTexture(SHADER_SAMPLER2, ALPHAMASK);
        else
            pShaderAPI->BindStandardTexture(SHADER_SAMPLER2, TEXTURE_WHITE);

        float geometry[4] = {f(OUTLINEWIDTH) / 2.54f, clamp(f(OUTLINEFIXWIDTH), 0.f, 1.f), pack.bias, 0};
        float eye[4] = {};
        pShaderAPI->GetWorldSpaceCameraPosition(eye);
        bool sampleWidth = false;
        if (params[OUTLINEWIDTHMASK]->IsTexture()) {
            ITexture *mask = params[OUTLINEWIDTHMASK]->GetTextureValue();
            if (outlineTextureAPI && outlineTextureAPI == pShaderAPI && !IsErrorTexture(mask) &&
                mask->GetActualWidth() > 0 && mask->GetActualHeight() > 0) {
                auto handle = GetShaderAPITextureBindHandle(OUTLINEWIDTHMASK, -1);
                if (handle != INVALID_SHADERAPI_TEXTURE_HANDLE) {
                    outlineTextureAPI->BindVertexTexture(SHADER_VERTEXTEXTURE_SAMPLER0, handle);
                    geometry[3] = float(mask->GetActualWidth());
                    eye[3] = float(mask->GetActualHeight()) * (rawBC ? -1.f : 1.f);
                    sampleWidth = true;
                }
            }
            static thread_local bool reported = false;
            if (!reported) {
                Diag::info("outline width direct=%d apiMatch=%d size=%.0fx%.0f", sampleWidth,
                           outlineTextureAPI == pShaderAPI, geometry[3], eye[3]);
                reported = true;
            }
        }
        pShaderAPI->SetVertexShaderConstant(234, geometry);
        pShaderAPI->SetVertexShaderConstant(235, eye);
        uploadGeometry(pShaderAPI, fields.light);
        pShaderAPI->SetVertexShaderConstant(48, params[BASETEXTURETRANSFORM]->GetMatrixValue().Base(), 2);
        uploadMainUV(pShaderAPI, &pixels, mainST, motion, animated, rawBC, pass,
                     params[BASETEXTURETRANSFORM]->GetMatrixValue().Base(), false, true);
        float tint[4] = {1, 1, 1, 1}, mainColor[4];
        ComputeModulationColor(tint);
        params[MAINCOLOR]->GetVecValue(mainColor, 4);
        float ink[4], transform[4];
        params[OUTLINECOLOR]->GetVecValue(ink, 4);
        params[ALPHAMASKUV]->GetVecValue(transform, 4);
        float options[4] = {f(OUTLINEENABLELIGHTING), float(transparent || cutout),
                            float(transparent && params[PREMULTIPLY]->GetIntValue()), tint[3] * mainColor[3]};
        float alpha[4] = {masked ? float(maskMode) : 0, f(ALPHAMASKSCALE), f(ALPHAMASKVALUE), 0};
        pixels.SetPixelShaderConstant(132, ink);
        pixels.SetPixelShaderConstant(133, options);
        pixels.SetPixelShaderConstant(134, alpha);
        pixels.SetPixelShaderConstant(135, transform);
        pShaderAPI->SetPixelShaderStateAmbientLightCube(0);
        LightState_t lights = {};
        pShaderAPI->GetDX9LightState(&lights);
        const float strength = fields.vertexLightStrength();
        uploadVertexLights(pShaderAPI, strength > 0 ? clamp(lights.m_nNumLights - 1, 0, 3) : 0, strength, false);
        uploadMainLight(pShaderAPI, lights, [&](int reg, float x, float y, float z, float w) {
            float row[4] = {x, y, z, w};
            fields.adjust(reg, row);
            pixels.SetPixelShaderConstant(reg, row);
        });
        // 复用描边的空分量，避免超出 22 行动态常量。
        pixels.rows[87][3] = pixels.rows[90][0];
        pixels.rows[134][3] = pixels.rows[90][1];
        float probe[4] = {f(MONOCHROMELIGHTING), f(ASUNLIT)};
        fields.adjust(73, probe);
        float limits[4] = {f(LIGHTMINLIMIT), f(LIGHTMAXLIMIT), probe[0], probe[1]};
        fields.adjust(112, limits);
        pixels.SetPixelShaderConstant(112, limits);
        pShaderAPI->SetVertexShaderIndex(CharacterStyle::OutlineVS + 4 * sampleWidth +
                                         2 * (pShaderAPI->GetCurrentNumBones() > 0) +
                                         (vertexCompression == VERTEX_COMPRESSION_ON));
        if (pack.extended) {
            float data[7][4] = {};
            for (int j = 0; j < 4; ++j) {
                data[0][j] = pack.uv[j];
                data[2][j] = pack.hsvg[j];
                data[3][j] = pack.lit[j];
                data[4][j] = pack.light[j];
            }
            data[4][3] = pack.hsvg.present ? 1.f : 0.f;
            if (rawBC) {
                data[0][3] += data[0][1];
                data[0][1] *= -1;
            }
            LayerMath::motion(data[1], pack.motion.v, pack.motion[2], (float)pShaderAPI->CurrentTime(), false);
            if (pack.lit[3] > 0) {
                float view[16];
                pShaderAPI->GetMatrix(MATERIAL_VIEW, view);
                for (int j = 0; j < 3; ++j) {
                    data[5][j] = view[4 * j];
                    data[6][j] = view[4 * j + 1];
                }
            }
            pixels.SetPixelShaderConstant(136, &data[0][0], 7);
        }
        const int program = pack.extended ? Compact::OutlineExtended : CharacterStyle::OutlinePS;
        // Shared VCS slots 1..4 mirror tools.lib.builtin.OUTLINES. All rows are live.
        const bool coverage = pass.detail(false, true);
        const int logical = Compact::surfaceIndex(program, coverage);
        const int slot = 1 + int(pack.extended) + 2 * int(coverage);
        trace.stage("outline.submit");
        pixels.submit(pShaderAPI, logical, {logical, slot});
    }
    trace.stage("outline.draw");
    Draw();
}

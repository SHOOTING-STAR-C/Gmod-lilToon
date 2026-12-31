pShaderAPI->SetPixelShaderStateAmbientLightCube(0);
LightState_t state = {};
pShaderAPI->GetDX9LightState(&state);
const float strength = binding.legacy ? 1.f : fields.vertexLightStrength();
int extraCount = strength > 0 ? clamp(state.m_nNumLights - 1, 0, 3) : 0;
const auto route = binding.pass(prepass, extraCount);
const bool pixelFill = route.pixel;
float exponent[3] = {-1, -1, -1};
if (!pixelFill) {
    uploadVertexLights(pShaderAPI, extraCount, strength, binding.legacy);
    if (binding.widenBands()) {
        for (int lane = 1; lane <= 3; lane += 2)
            if (pixels.rows[67][lane] > 0 && pixels.rows[67][lane] < 1)
                pixels.rows[67][lane] = MIN(1.f, pixels.rows[67][lane] * 1.25f);
    }
} else {
    // Refraction can reconstruct screen UV from VPOS without reserving
    // three interpolators for projected position and the camera basis.
    if (sceneRead) {
        ShaderViewport_t viewport;
        viewport.Init();
        pShaderAPI->GetViewports(&viewport, 1);
        pixels.rows[70][3] = 1.f / MAX(viewport.m_nWidth, 1);
        pixels.rows[71][3] = 1.f / MAX(viewport.m_nHeight, 1);
        pixels.rows[69][3] = (float)viewport.m_nTopLeftX;
        pixels.rows[119][3] = (float)viewport.m_nTopLeftY;
    }
    float data[3][3][4] = {};
    for (int j = 0; j < extraCount; j++) {
        const LightDesc_t &l = pShaderAPI->GetLight(j + 1);
        bool local = l.m_Type != MATERIAL_LIGHT_DIRECTIONAL;
        Vector pos = local ? l.m_Position : -l.m_Direction;
        bool spot = l.m_Type == MATERIAL_LIGHT_SPOT;
        float scale = spot ? 1.0f / MAX(l.m_ThetaDot - l.m_PhiDot, 0.0001f) : 0;
        exponent[j] = spot ? MAX(l.m_Falloff, 0.001f) : 0;
        float light[3][4] = {{pos.x, pos.y, pos.z, (float)local},
                             {l.m_Color.x * strength, l.m_Color.y * strength, l.m_Color.z * strength,
                              spot ? -l.m_PhiDot * scale : 0},
                             {0, 0, 0, 0}};
        if (spot)
            for (int k = 0; k < 3; ++k)
                light[2][k] = -l.m_Direction[k] * scale;
        memcpy(data[j], light, sizeof(light));
        set(61 + j, local ? l.m_Attenuation0 : 1, local ? l.m_Attenuation1 : 0,
            local ? l.m_Attenuation2 : 0, local ? l.m_Range : 0);
    }
    pShaderAPI->SetVertexShaderConstant(217, &data[0][0][0], 9);
}
uploadMainLight(pShaderAPI, state, set);
if (pixelFill) {
    pixels.rows[87][3] = exponent[0];
    pixels.rows[90][2] = exponent[1];
    pixels.rows[90][3] = exponent[2];
}

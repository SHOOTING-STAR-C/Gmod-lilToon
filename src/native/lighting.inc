// 表面和描边共用 Source 光源，旧包保留顶点法线衰减。
static void uploadVertexLights(IShaderDynamicAPI *pShaderAPI, int extraCount, float strength, bool legacy) {
    float countRegister[4] = {(float)extraCount, float(legacy), 0, 0};
    pShaderAPI->SetVertexShaderConstant(50, countRegister);
    for (int j = 0; j < extraCount; j++) {
        const LightDesc_t &l = pShaderAPI->GetLight(j + 1);
        bool local = l.m_Type != MATERIAL_LIGHT_DIRECTIONAL;
        Vector pos = local ? l.m_Position : -l.m_Direction;
        float data[5][4] = {{pos.x, pos.y, pos.z, (float)local},
                            {l.m_Color.x * strength, l.m_Color.y * strength, l.m_Color.z * strength, 0},
                            {local ? l.m_Attenuation0 : 1, local ? l.m_Attenuation1 : 0,
                             local ? l.m_Attenuation2 : 0, local ? l.m_Range : 0},
                            {l.m_Direction.x, l.m_Direction.y, l.m_Direction.z, l.m_PhiDot},
                            {1.0f / MAX(l.m_ThetaDot - l.m_PhiDot, 0.0001f), MAX(l.m_Falloff, 0.001f),
                             (float)(l.m_Type == MATERIAL_LIGHT_SPOT), 0}};
        pShaderAPI->SetVertexShaderConstant(217 + 5 * j, &data[0][0], 5);
    }
}

template <class Set>
static void uploadMainLight(IShaderDynamicAPI *pShaderAPI, const LightState_t &state, Set set) {
    if (state.m_nNumLights) {
        const LightDesc_t &l = pShaderAPI->GetLight(0);
        bool local = l.m_Type != MATERIAL_LIGHT_DIRECTIONAL;
        Vector pos = local ? l.m_Position : -l.m_Direction;
        set(86, pos.x, pos.y, pos.z, local ? 1 : 0);
        set(87, l.m_Color.x, l.m_Color.y, l.m_Color.z, 1);
        if (local)
            set(88, l.m_Attenuation0, l.m_Attenuation1, l.m_Attenuation2, l.m_Range);
        else
            set(88, 1, 0, 0, 0);
        if (l.m_Type == MATERIAL_LIGHT_SPOT) {
            set(89, l.m_Direction.x, l.m_Direction.y, l.m_Direction.z, l.m_PhiDot);
            set(90, 1.0f / MAX(l.m_ThetaDot - l.m_PhiDot, 0.0001f), MAX(l.m_Falloff, 0.001f), 1, 0);
        } else
            set(90, 0, 1, 0, 0);
    } else {
        set(86, 0, 0, 1, 0);
        set(87, 0, 0, 0, 0);
        set(88, 1, 0, 0, 0);
        set(90, 0, 1, 0, 0);
    }
}

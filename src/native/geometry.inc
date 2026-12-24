// Keep the default model bank and all legacy draw layouts unchanged.
static bool geometryEnabled(const Packed::Lighting *v) {
    return v && v->valid && (v->spin.present || v->widthUV[0]>0 || v->orbit0[3]>0 || v->scene[0]>0) &&
           g_pHardwareConfig && g_pHardwareConfig->NumVertexShaderConstants() >= 248;
}
static void uploadGeometry(IShaderDynamicAPI *api, const Packed::Lighting *v) {
    if (!geometryEnabled(v)) return;
    float data[12][4] = {};
    const float t = (float)api->CurrentTime();
    const float angle = fmodf(v->spin[3]*t,360.0f)*0.01745329252f;
    float len = 0;
    for (int k=0;k<3;k++) len+=v->axis[k]*v->axis[k];
    float view[16];
    api->GetMatrix(MATERIAL_VIEW,view);
    for (int k=0;k<3;k++) {
        data[0][k]=v->spin[k];
        data[1][k]=len>1e-8f ? v->axis[k]/sqrtf(len) : float(k==2);
        data[2][k]=view[4*k];
        data[3][k]=view[4*k+1];
    }
    data[0][3]=cosf(angle); data[1][3]=sinf(angle);
    data[2][3]=v->widthUV.get(0); data[3][3]=t;
    const Packed::Field *population[]={&v->orbit0,&v->orbit1,&v->orbit2,&v->orbit3,
                                       &v->life0,&v->life1,&v->life2,&v->life3};
    for(int i=0;i<8;i++) for(int j=0;j<4;j++) data[4+i][j]=(*population[i])[j];
    api->SetVertexShaderConstant(236,data[0],12);
}

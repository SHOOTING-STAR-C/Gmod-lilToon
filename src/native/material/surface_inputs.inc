bool rawBC = params[UNITYBC]->GetIntValue() != 0;
const bool first = params[USEBUMPMAP]->GetIntValue() && params[BUMPMAP]->IsTexture();
const bool second = params[USEBUMP2NDMAP]->GetIntValue() && params[BUMP2NDMAP]->IsTexture();
const bool bump = first || second, cap = params[MATCAPTEX]->IsTexture();
const int maskMode = params[ALPHAMASKMODE]->GetIntValue();
const bool masked = maskMode >= 1 && maskMode <= 4;
const float gradation = clamp(params[MAINGRADATIONSTRENGTH]->GetFloatValue(), 0.0f, 1.0f);
float mainST[4], motion[4], hsvg[4], normalST[4];
params[MAINTEXUV]->GetVecValue(mainST, 4);
params[MAINTEX_SCROLLROTATE]->GetVecValue(motion, 4);
params[MAINTEXHSVG]->GetVecValue(hsvg, 4);
params[BUMPUV]->GetVecValue(normalST, 4);
auto transformed = [](const float *v) { return v[0] != 1 || v[1] != 1 || v[2] != 0 || v[3] != 0; };
const bool tone = hsvg[0] != 0 || hsvg[1] != 1 || hsvg[2] != 1 || hsvg[3] != 1;
const bool animated = motion[0] != 0 || motion[1] != 0 || motion[2] != 0 || motion[3] != 0;
const bool adjust = tone || gradation > 0;
const bool transparent = IS_FLAG_SET(MATERIAL_VAR_TRANSLUCENT);
const auto *faces = extension<Packed::Faces>(params[FLIPNORMAL], warn, "$flipnormal");
const auto *pre = transparent ? extension<Packed::Prepass>(params[PRECUTOFF], warn, "$precutoff") : nullptr;
const auto *maskFields = extension<Packed::Masks>(params[BUMPSCALE], warn, "$bumpscale");
const SurfacePass pass{faces,
                       pre,
                       maskFields,
                       transparent,
                       IS_FLAG_SET(MATERIAL_VAR_ALPHATEST) != 0,
                       IS_FLAG_SET(MATERIAL_VAR_NOCULL) != 0,
                       params[ALPHATESTREFERENCE]->GetFloatValue()};
const float preCutoff = pre ? pre->bias : params[PRECUTOFF]->GetFloatValue();
const bool baseDetail =
    adjust || masked || second || transformed(mainST) || animated || (first && transformed(normalST));
bool cap2 = params[MATCAP2NDTEX]->IsTexture();
bool reflection = params[USEREFLECTION]->GetIntValue() != 0;
bool sharedMetal = reflection && params[METALLICFROMREFLECTION]->GetIntValue() != 0;
bool splitCube =
    reflection && params[REFLECTIONCUBERANGE]->GetFloatValue() > 0 && params[REFLECTIONCUBEHIGH]->IsTexture();
bool glitter = params[USEGLITTER]->GetIntValue() != 0;
bool edges = params[USERIM]->GetFloatValue() || params[USERIMSHADE]->GetFloatValue() ||
             params[USEBACKLIGHT]->GetFloatValue();
const bool on[] = {params[USEMAIN2NDTEX]->GetIntValue() != 0, params[USEMAIN3RDTEX]->GetIntValue() != 0,
                   params[USEEMISSION]->GetIntValue() != 0, params[USEEMISSION2ND]->GetIntValue() != 0};
const int maps[] = {MAIN2NDTEX, MAIN3RDTEX, EMISSIONMAP, EMISSION2NDMAP};
const int masks[] = {MAIN2NDBLENDMASK, MAIN3RDBLENDMASK, EMISSIONBLENDMASK, EMISSION2NDBLENDMASK};
const bool requested = on[0] || on[1] || on[2] || on[3];
int layout = 0;
const int caps = cap2 ? 2 : int(cap);
int maskBits = 0;
if (requested)
    for (int j = 0; j < 4; ++j)
        if (on[j] && params[masks[j]]->IsTexture())
            maskBits |= 1 << j;
const SurfaceFields fields(params, warn);

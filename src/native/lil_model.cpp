#include "outline_options.h"
#include "surface_pass.h"
#include "shaderlib/cshader.h"
#include "mathlib/vmatrix.h"
#include "layer_layout.h"
#include "layer_constants.h"
#include "compact_layout.h"
#include "addon.h"

#include "shader_base.h"
__BEGIN_SHADER_INTERNAL(LilShaderBase, GmodLilToon, "Three toon shadow bands, dual MatCap, reflection, rim and glitter", 0)
BEGIN_SHADER_PARAMS
#include "parameters.inc"
END_SHADER_PARAMS
#include "pixel_block.h"
#include "packed_inputs.inc"
#include "geometry.inc"
static constexpr int OUTLINEWIDTHMASK = FLASHLIGHTTEXTURE;
#include "surface_state.inc"
#include "style_inputs.inc"
// The SDK macro requires a C++ namespace identifier. SHADER_INIT resolves
// this class member for GetName(), so VMTs use the exact hyphenated name.
static constexpr const char *s_Name = "Gmod-lilToon";
SHADER_INIT_PARAMS() {
    Diag::info("params init=%x material=%.240s", Diag::materialId(params), pMaterialName ? pMaterialName : "?");
#include "material_defaults.inc"
    const auto *geometry=extension<Packed::Lighting>(params[ASUNLIT],false,"$asunlit");
    if (geometry && geometry->valid && geometry->scene[0]>0)
        SET_FLAGS2(MATERIAL_VAR2_NEEDS_FULL_FRAME_BUFFER_TEXTURE);
    SET_FLAGS2(MATERIAL_VAR2_SUPPORTS_HW_SKINNING);
    SET_FLAGS2(MATERIAL_VAR2_LIGHTING_VERTEX_LIT);
    SET_FLAGS2(MATERIAL_VAR2_SUPPORTS_FLASHLIGHT);
    SET_FLAGS2(MATERIAL_VAR2_NEEDS_TANGENT_SPACES);
}
SHADER_FALLBACK {
    return Diag::guard("fallback", params, [&] { return fallback(params); });
}
const char *fallback(IMaterialVar **params) const {
    if (!params || !params[LOWLIGHTLIFT] || !g_pHardwareConfig) {
        Diag::failure("native fallback: missing parameters or hardware interface init=%x", Diag::materialId(params));
        return "VertexLitGeneric";
    }
    const auto binding = Addon::read(params[LOWLIGHTLIFT]);
    if (!Addon::valid(binding, Compact::CoverageFirst + Compact::CoverageOffset)) {
        Diag::warning("Gmod-lilToon: invalid addon binding %.96s, requesting native fallback. init=%x reason=%s\n",
                      params[LOWLIGHTLIFT]->GetStringValue(), Diag::materialId(params),
                      binding.invalid ? "format/ABI" : binding.name ? "pack/slot" : "missing binding");
        return "VertexLitGeneric";
    }
    const int dx = g_pHardwareConfig->GetDXSupportLevel();
    const int ps = g_pHardwareConfig->NumPixelShaderConstants();
    const int vs = g_pHardwareConfig->NumVertexShaderConstants();
    static thread_local bool reported = false;
    if (!reported) {
        Diag::info("hardware dx=%d psConstants=%d vsConstants=%d", dx, ps, vs);
        reported = true;
    }
    if (dx < 95 || ps < 32 || vs < 236) {
        Diag::warning("Gmod-lilToon: hardware fallback init=%x dx=%d psConstants=%d vsConstants=%d\n",
                      Diag::materialId(params), dx, ps, vs);
        return "VertexLitGeneric";
    }
    return nullptr;
}
SHADER_INIT {
    Diag::info("textures begin id=%x material=%.240s binding=%.96s", Diag::materialId(params),
               pMaterialName ? pMaterialName : "?", params[LOWLIGHTLIFT]->GetStringValue());
    bool rawBC = params[UNITYBC]->GetIntValue() != 0;
    auto logTexture = [&](int id) {
        auto *v = params[id];
        Diag::info("texture id=%x key=%s source=%.240s", Diag::materialId(params), GetParamName(id),
                   v->GetType() == MATERIAL_VAR_TYPE_STRING ? v->GetStringValue() : "<resolved>");
    };
    auto load = [&](int id, int flags = 0) {
        logTexture(id);
        LoadTexture(id, flags);
    };
    load(BASETEXTURE, TEXTUREFLAGS_SRGB);
    if (params[USEOUTLINE]->GetIntValue() && params[OUTLINEWIDTHMASK]->IsDefined())
        load(OUTLINEWIDTHMASK, TEXTUREFLAGS_VERTEXTEXTURE);
    if (IS_FLAG_SET(MATERIAL_VAR_ALPHATEST)) {
        const auto *fallback = params[FLASHLIGHTTEXTUREFRAME];
        const bool base = params[BASETEXTURE]->IsTexture();
        const int registered = GetNumParams();
        Diag::info("cutout id=%x registered=%d baseTexture=%d cutoff=%.4f fallback=%.240s",
                   Diag::materialId(params), registered, base, params[ALPHATESTREFERENCE]->GetFloatValue(),
                   fallback && fallback->GetType() == MATERIAL_VAR_TYPE_STRING ? fallback->GetStringValue() : "-");
        if (!base || registered > 255)
            Diag::failure("cutout depth risk id=%x registered=%d baseTexture=%d", Diag::materialId(params),
                          registered, base);
    }
    const int paint[] = {SHADOWCOLORTEX, SHADOW2NDCOLORTEX, SHADOW3RDCOLORTEX, OUTLINETEX};
    for (int id : paint)
        if (params[id]->IsDefined())
            load(id, TEXTUREFLAGS_SRGB);
    const int dataMaps[] = {SHADOWSTRENGTHMASK,  SHADOWBORDERMASK,         SHADOWBLURMASK,
                            ANISOTROPYSCALEMASK, ANISOTROPYSHIFTNOISEMASK, ANISOTROPYTANGENTMAP};
    for (int id : dataMaps)
        if (params[id]->IsDefined())
            load(id);
    if (params[BUMPMAP]->IsDefined()) {
        logTexture(BUMPMAP);
        if (rawBC)
            LoadTexture(BUMPMAP);
        else
            LoadBumpMap(BUMPMAP);
    }
    if (params[BUMP2NDMAP]->IsDefined()) {
        logTexture(BUMP2NDMAP);
        if (rawBC)
            LoadTexture(BUMP2NDMAP);
        else
            LoadBumpMap(BUMP2NDMAP);
    }
    const int emissionMaps[] = {EMISSIONMAP, EMISSIONBLENDMASK, EMISSION2NDMAP, EMISSION2NDBLENDMASK};
    for (int id : emissionMaps)
        if (params[id]->IsDefined())
            load(id, TEXTUREFLAGS_SRGB);
    if (params[MAIN2NDTEX]->IsDefined())
        load(MAIN2NDTEX, params[MAIN2NDTEXISMSDF]->GetIntValue() ? 0 : TEXTUREFLAGS_SRGB);
    if (params[MAIN3RDTEX]->IsDefined())
        load(MAIN3RDTEX, params[MAIN3RDTEXISMSDF]->GetIntValue() ? 0 : TEXTUREFLAGS_SRGB);
    const int linearMaps[] = {MAIN2NDBLENDMASK, MAIN3RDBLENDMASK, MAINCOLORADJUSTMASK,
                              MAINGRADATIONTEX, ALPHAMASK,        BUMP2NDSCALEMASK};
    for (int id : linearMaps) {
        if (params[id]->IsDefined())
            load(id);
    }
    if (params[MATCAPTEX]->IsDefined())
        load(MATCAPTEX, TEXTUREFLAGS_SRGB);
    if (params[MATCAPBLENDMASK]->IsDefined())
        load(MATCAPBLENDMASK, rawBC ? TEXTUREFLAGS_SRGB : 0);
    if (params[MATCAP2NDTEX]->IsDefined())
        load(MATCAP2NDTEX, TEXTUREFLAGS_SRGB);
    if (params[MATCAP2NDBLENDMASK]->IsDefined())
        load(MATCAP2NDBLENDMASK, rawBC ? TEXTUREFLAGS_SRGB : 0);
    if (params[REFLECTIONCOLORTEX]->IsDefined())
        load(REFLECTIONCOLORTEX, TEXTUREFLAGS_SRGB);
    if (!params[METALLICFROMREFLECTION]->GetIntValue() && params[METALLICGLOSSMAP]->IsDefined())
        load(METALLICGLOSSMAP, rawBC ? TEXTUREFLAGS_SRGB : 0);
    if (params[REFLECTIONCUBETEX]->IsDefined()) {
        logTexture(REFLECTIONCUBETEX);
        LoadCubeMap(REFLECTIONCUBETEX, 0);
    }
    if (params[REFLECTIONCUBERANGE]->GetFloatValue() > 0 && params[REFLECTIONCUBEHIGH]->IsDefined()) {
        logTexture(REFLECTIONCUBEHIGH);
        LoadCubeMap(REFLECTIONCUBEHIGH, 0);
    }
    if (params[GLITTERCOLORTEX]->IsDefined())
        load(GLITTERCOLORTEX, TEXTUREFLAGS_SRGB);
    Diag::info("features id=%x translucent=%d alphaTest=%d outline=%d bump=%d/%d matcap=%d/%d "
               "reflection=%d glitter=%d layers=%d/%d emission=%d/%d rawBC=%d",
               Diag::materialId(params), !!IS_FLAG_SET(MATERIAL_VAR_TRANSLUCENT), !!IS_FLAG_SET(MATERIAL_VAR_ALPHATEST),
               params[USEOUTLINE]->GetIntValue(), params[USEBUMPMAP]->GetIntValue(), params[USEBUMP2NDMAP]->GetIntValue(),
               params[MATCAPTEX]->IsTexture(), params[MATCAP2NDTEX]->IsTexture(), params[USEREFLECTION]->GetIntValue(),
               params[USEGLITTER]->GetIntValue(), params[USEMAIN2NDTEX]->GetIntValue(), params[USEMAIN3RDTEX]->GetIntValue(),
               params[USEEMISSION]->GetIntValue(), params[USEEMISSION2ND]->GetIntValue(), rawBC);
    Diag::info("textures ready id=%x", Diag::materialId(params));
}
SHADER_DRAW {
    Diag::traceDraw(params, pShaderShadow != nullptr, [&](Diag::DrawTrace &trace) {
        render(params, pShaderShadow, pShaderAPI, vertexCompression, trace);
    });
}
void render(IMaterialVar **params, IShaderShadow *pShaderShadow, IShaderDynamicAPI *pShaderAPI,
            VertexCompressionType_t vertexCompression, Diag::DrawTrace &trace) {
    if (!params[LOWLIGHTLIFT]) {
        static thread_local bool warned = false;
        if (!warned)
            Diag::failure("draw skipped: missing binding variable");
        warned = true;
        return;
    }
    const auto binding = Addon::read(params[LOWLIGHTLIFT]);
    if (!binding.name) {
        static thread_local bool reported = false;
        if (!reported || pShaderShadow)
            Diag::warning("Gmod-lilToon: draw skipped, missing or invalid binding id=%x\n", Diag::materialId(params));
        reported = true;
        return;
    }
    trace.binding(binding.name, binding.main.logical, binding.main.slot, binding.pre.logical, binding.pre.slot);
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
    const bool warn = pShaderShadow != nullptr;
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
    const SurfaceFields fields(params, pShaderShadow != nullptr);
#include "flashlight_pass.inc"
    const bool sceneRead = fields.light && fields.light->valid && fields.light->scene[0]>0 && !glitter;
    auto style =
        styleBinding(params, fields, caps, reflection, adjust || second, requested, maskBits != 0, glitter);
    const Compact::Plan *sparse = nullptr;
    if (style.profile)
        layout = style.profile->layout;
    else if (requested) {
        layout = LayerLayout::select(caps != 0, reflection, maskBits != 0, adjust || second);
        if (!layout) {
            sparse = Compact::select(caps, reflection, adjust, second, maskBits);
            if (sparse)
                layout = 4;
            else if (pShaderShadow)
                Diag::warning("Gmod-lilToon: no layer sampler layout (caps=%d reflection=%d masks=0x%x adjust=%d "
                        "normal2=%d). Drawing without paint or emission.\n",
                        caps, reflection, maskBits, adjust, second);
        }
    }
    if (style.needed && !style.profile)
        Compact::attach(style, sparse, glitter);
    if (style.needed && !style.selected()) {
        const int layers = on[0] + 2 * on[1] + 4 * on[2] + 8 * on[3];
        if (requested)
            Compact::attachMulti(style, layout, sparse, layers, masked, glitter);
        if (!style.selected() && pShaderShadow)
            Diag::warning("Gmod-lilToon: no matching style sampler layout (caps=%d reflection=%d layers=0x%x masks=0x%x "
                    "style=0x%x glitter=%d opacity=%d requested=%d freeLayerSlots=%d). Skipping style maps and "
                    "anisotropy.\n",
                    caps, reflection, layers, maskBits, style.maps, glitter, masked,
                    Compact::demands.rows[style.maps].count,
                    layout ? Compact::available(layers, masked, glitter).size : 0);
    }
    const bool mainDetail = style.selected() || layout || baseDetail;
    const int *maskSlots = sparse ? sparse->maskSlots : LayerLayout::maskSlots(layout);
    const int *detailSlots = sparse ? sparse->detailSlots : LayerLayout::detailSlots(layout);

    // Optional depth-writing prepass for transparent surfaces.
    auto drawLayer = [&](bool prepass) {
        const bool effects = pass.detail(prepass);
        const bool extended = mainDetail || effects;
        SHADOW_STATE {
            trace.stage(prepass ? "pre.state" : "main.state");
            SetInitialShadowState();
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
        }
        DYNAMIC_STATE {
            trace.stage(prepass ? "pre.textures" : "main.textures");
            pShaderAPI->SetDefaultState();
            PixelBlock pixels{};
            if(sceneRead && geometryEnabled(fields.light))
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
                uploadStyle(&pixels, params, fields, style, cap, cap2);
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
            set(73, f(MONOCHROMELIGHTING), f(ASUNLIT), binding.lift, splitCube ? f(REFLECTIONCUBERANGE) : 0);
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
            trace.stage(prepass ? "pre.lighting" : "main.lighting");
            pShaderAPI->SetPixelShaderStateAmbientLightCube(0);
            LightState_t state = {};
            pShaderAPI->GetDX9LightState(&state);
            int extraCount = clamp(state.m_nNumLights - 1, 0, 3);
            const auto route = binding.pass(prepass, extraCount);
            const bool pixelFill = route.pixel;
            float exponent[3] = {-1, -1, -1};
            if (!pixelFill) {
                float countRegister[4] = {(float)extraCount, 0, 0, 0};
                pShaderAPI->SetVertexShaderConstant(50, countRegister);
                for (int j = 0; j < extraCount; j++) {
                    const LightDesc_t &l = pShaderAPI->GetLight(j + 1);
                    bool local = l.m_Type != MATERIAL_LIGHT_DIRECTIONAL;
                    Vector pos = local ? l.m_Position : -l.m_Direction;
                    float data[5][4] = {{pos.x, pos.y, pos.z, (float)local},
                                        {l.m_Color.x, l.m_Color.y, l.m_Color.z, 0},
                                        {local ? l.m_Attenuation0 : 1, local ? l.m_Attenuation1 : 0,
                                         local ? l.m_Attenuation2 : 0, local ? l.m_Range : 0},
                                        {l.m_Direction.x, l.m_Direction.y, l.m_Direction.z, l.m_PhiDot},
                                        {1.0f / MAX(l.m_ThetaDot - l.m_PhiDot, 0.0001f), MAX(l.m_Falloff, 0.001f),
                                         (float)(l.m_Type == MATERIAL_LIGHT_SPOT), 0}};
                    pShaderAPI->SetVertexShaderConstant(217 + 5 * j, &data[0][0], 5);
                }
                // Keep the published pixel program. Only widen nonzero shadow ramps.
                for (int lane = 1; lane <= 3; lane += 2)
                    if (pixels.rows[67][lane] > 0 && pixels.rows[67][lane] < 1)
                        pixels.rows[67][lane] = MIN(1.f, pixels.rows[67][lane] * 1.25f);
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
                                         {l.m_Color.x, l.m_Color.y, l.m_Color.z, spot ? -l.m_PhiDot * scale : 0},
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
            if (pixelFill) {
                pixels.rows[87][3] = exponent[0];
                pixels.rows[90][2] = exponent[1];
                pixels.rows[90][3] = exponent[2];
            }
            uploadGeometry(pShaderAPI, fields.light);
            pShaderAPI->SetVertexShaderConstant(48, params[BASETEXTURETRANSFORM]->GetMatrixValue().Base(), 2);
            pShaderAPI->SetVertexShaderIndex((pixelFill ? 16 : 0) + 4 * extended + 2 * (pShaderAPI->GetCurrentNumBones() > 0) +
                                             (vertexCompression == VERTEX_COMPRESSION_ON));
            int base = 96 * extended + 4 * cap2 + 2 * cap + bump;
            const int program = style.selected() ? style.index
                                : sparse         ? Compact::program(sparse, glitter)
                                : layout ? LayerLayout::program(layout, glitter, edges)
                                         : base + (sharedMetal ? 64 + 16 * edges + 8 * glitter
                                                               : 32 * edges + 16 * glitter + 8 * reflection);
            trace.stage(prepass ? "pre.submit" : "main.submit");
            pixels.submit(pShaderAPI, Compact::surfaceIndex(program, effects), route);
        }
        trace.stage(prepass ? "pre.draw" : "main.draw");
        Draw();
    };
    if (transparent && preCutoff >= 0)
        drawLayer(true);
    drawLayer(false);
#include "outline_pass.inc"
}
END_SHADER

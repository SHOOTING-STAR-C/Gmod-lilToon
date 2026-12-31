#include "material/outline_options.h"
#include "material/surface_pass.h"
#include "shaderlib/cshader.h"
#include "mathlib/vmatrix.h"
#include "layout/layer_layout.h"
#include "material/layer_constants.h"
#include "layout/compact_layout.h"
#include "engine/addon.h"

#include "engine/shader_base.h"
#include "rtx/rtx_liltoon_api.h"
bool rtxToonEnabled();
bool beginRtxToon(const rtxliltoon_Draw &data);
void endRtxToon();

// The RTX guard reports DX80 to third-party shaders only in fixed-function mode.
static bool useRtxToon() {
    return rtxToonEnabled() && g_pHardwareConfig && g_pHardwareConfig->GetDXSupportLevel() == 80;
}

__BEGIN_SHADER_INTERNAL(LilShaderBase, GmodLilToon, "Three toon shadow bands, dual MatCap, reflection, rim and glitter", 0)
BEGIN_SHADER_PARAMS
#include "material/parameters.inc"
END_SHADER_PARAMS
#include "engine/pixel_block.h"
#include "material/packed_inputs.inc"
#include "passes/geometry.inc"
#include "passes/lighting.inc"
static constexpr int OUTLINEWIDTHMASK = FLASHLIGHTTEXTURE;
#include "passes/surface_state.inc"
#include "material/style_inputs.inc"
// The SDK macro requires a C++ namespace identifier. SHADER_INIT resolves
// this class member for GetName(), so VMTs use the exact hyphenated name.
static constexpr const char *s_Name = "Gmod-lilToon";
SHADER_INIT_PARAMS() {
    Diag::info("params init=%x material=%.240s", Diag::materialId(params), pMaterialName ? pMaterialName : "?");
#include "material/material_defaults.inc"
    if (useRtxToon()) {
        SET_FLAGS2(MATERIAL_VAR2_LIGHTING_VERTEX_LIT);
        return;
    }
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
    if (!useRtxToon() && (dx < 95 || ps < 32 || vs < 236)) {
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
    const bool rtx = useRtxToon();
    const bool warn = pShaderShadow != nullptr;
    const float lightLift = binding.lift;
#include "material/surface_inputs.inc"
    if (!rtx) {
#include "passes/flashlight_pass.inc"
    }
#include "layout/select.inc"

    // Optional depth-writing prepass for transparent surfaces.
    auto drawLayer = [&](bool prepass, bool hull = false) {
        const bool effects = pass.detail(prepass);
        const bool extended = mainDetail || effects;
        SHADOW_STATE {
            trace.stage(prepass ? "pre.state" : "main.state");
#include "passes/surface_shadow.inc"
        }
        DYNAMIC_STATE {
            trace.stage(prepass ? "pre.textures" : "main.textures");
            pShaderAPI->SetDefaultState();
            PixelBlock pixels{};
#include "passes/surface_textures.inc"
#include "material/surface_constants.inc"
            trace.stage(prepass ? "pre.lighting" : "main.lighting");
#include "rtx/rtx_draw.inc"
#include "passes/surface_lighting.inc"
            uploadGeometry(pShaderAPI, fields.light);
            pShaderAPI->SetVertexShaderConstant(48, params[BASETEXTURETRANSFORM]->GetMatrixValue().Base(), 2);
            pShaderAPI->SetVertexShaderIndex((pixelFill ? 16 : 0) + 4 * extended + 2 * (pShaderAPI->GetCurrentNumBones() > 0) +
                                             (vertexCompression == VERTEX_COMPRESSION_ON));
            trace.stage(prepass ? "pre.submit" : "main.submit");
            pixels.submit(pShaderAPI, surfaceProgram(extended, effects), route);
        }
        trace.stage(prepass ? "pre.draw" : "main.draw");
        Draw();
    };
    if (!rtx && transparent && preCutoff >= 0)
        drawLayer(true);
    drawLayer(false);
    if (rtx) {
        if (params[USEOUTLINE]->GetIntValue() && params[OUTLINEWIDTH]->GetFloatValue() > 0)
            drawLayer(false, true);
        return;
    }
#include "passes/outline_pass.inc"
}
END_SHADER

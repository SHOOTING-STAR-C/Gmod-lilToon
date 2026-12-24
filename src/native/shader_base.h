#pragma once
#include "diagnostics.h"
#include "materialsystem/itexture.h"
#include "shaderapi/ishaderapi.h"
extern IShaderAPI *outlineTextureAPI;

// GMod counts extra VMT keys as well as registered parameters. Appending
// $fallbackmaterial to 255 parameters wraps the material's byte count to zero.
// StudioRender then gets a null $basetexture during alpha-tested depth draws.
// This shader never reads the SDK flashlight animation frame. Reuse its
// metadata slot without moving $frame, the base texture or any addon inputs.
class LilShaderBase : public CBaseShader {
  public:
    void InitShaderParams(IMaterialVar **params, const char *name) override {
        Diag::guard("initParams", params, [&] { CBaseShader::InitShaderParams(params, name); });
    }
    void InitShaderInstance(IMaterialVar **params, IShaderInit *init, const char *name, const char *group) override {
        Diag::guard("initTextures", params, [&] { CBaseShader::InitShaderInstance(params, init, name, group); });
    }
    void DrawElements(IMaterialVar **params, int flags, IShaderShadow *shadow, IShaderDynamicAPI *api,
                      VertexCompressionType_t compression, CBasePerMaterialContextData **context) override {
        if (!params || (!shadow && !api)) {
            static thread_local bool reported = false;
            if (!reported)
                Diag::failure("draw skipped: params=%d shadow=%d api=%d", !!params, !!shadow, !!api);
            reported = true;
            return;
        }
        Diag::guard("draw", params, [&] {
            CBaseShader::DrawElements(params, flags, shadow, api, compression, context);
        });
    }

    const char *GetParamName(int i) const override {
        if (i == FLASHLIGHTTEXTURE) return "$outlinewidthmask";
        return i == FLASHLIGHTTEXTUREFRAME ? "$fallbackmaterial" : CBaseShader::GetParamName(i);
    }
    ShaderParamType_t GetParamType(int i) const override {
        if (i == FLASHLIGHTTEXTURE) return SHADER_PARAM_TYPE_TEXTURE;
        return i == FLASHLIGHTTEXTUREFRAME ? SHADER_PARAM_TYPE_STRING : CBaseShader::GetParamType(i);
    }
    const char *GetParamDefault(int i) const override {
        if (i == FLASHLIGHTTEXTURE) return "";
        return i == FLASHLIGHTTEXTUREFRAME ? "" : CBaseShader::GetParamDefault(i);
    }
    const char *GetParamHelp(int i) const override {
        if (i == FLASHLIGHTTEXTURE) return "Linear red channel scales outline extrusion at each vertex";
        return i == FLASHLIGHTTEXTUREFRAME ? "Native fallback material path" : CBaseShader::GetParamHelp(i);
    }
};

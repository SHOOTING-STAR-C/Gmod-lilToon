#pragma once

// GMod counts extra VMT keys as well as registered parameters. Appending
// $fallbackmaterial to 255 parameters wraps the material's byte count to zero.
// StudioRender then gets a null $basetexture during alpha-tested depth draws.
// This shader never reads the SDK flashlight animation frame. Reuse its
// metadata slot without moving $frame, the base texture or any addon inputs.
class LilShaderBase : public CBaseShader {
  public:
    const char *GetParamName(int i) const override {
        return i == FLASHLIGHTTEXTUREFRAME ? "$fallbackmaterial" : CBaseShader::GetParamName(i);
    }
    ShaderParamType_t GetParamType(int i) const override {
        return i == FLASHLIGHTTEXTUREFRAME ? SHADER_PARAM_TYPE_STRING : CBaseShader::GetParamType(i);
    }
    const char *GetParamDefault(int i) const override {
        return i == FLASHLIGHTTEXTUREFRAME ? "" : CBaseShader::GetParamDefault(i);
    }
    const char *GetParamHelp(int i) const override {
        return i == FLASHLIGHTTEXTUREFRAME ? "Native fallback material path" : CBaseShader::GetParamHelp(i);
    }
};

// The SDK declarations describe defaults, but GMod leaves unspecified
// parameters undefined here, then zero-fills them before SHADER_DRAW.
// Parse the public declaration table once and only write missing values.
struct DefaultValue {
    int id;
    ShaderParamType_t kind;
    float data[4] = {};
    DefaultValue(int index, ShaderParamType_t type, const char *text) : id(index), kind(type) {
        if (kind == SHADER_PARAM_TYPE_TEXTURE)
            return;
        const char *end = text + strlen(text);
        for (int j = 0; j < 4 && text < end; ++j) {
            while (text < end && (*text == '[' || *text == ' '))
                ++text;
            if (text == end || *text == ']')
                break;
            auto item = std::from_chars(text, end, data[j]);
            if (item.ec != std::errc{})
                break;
            text = item.ptr;
        }
    }
};
#pragma push_macro("SHADER_PARAM")
#undef SHADER_PARAM
#define SHADER_PARAM(name, kind, value, help) {int(name), kind, value},
static const DefaultValue defaults[] = {
#include "parameters.inc"
};
#pragma pop_macro("SHADER_PARAM")
const bool legacyLighting = params[LOWLIGHTLIFT] && Addon::read(params[LOWLIGHTLIFT]).legacy;
for (const auto &item : defaults) {
    IMaterialVar *var = params[item.id];
    if (item.kind == SHADER_PARAM_TYPE_TEXTURE || var->IsDefined())
        continue;
    switch (item.kind) {
    case SHADER_PARAM_TYPE_FLOAT:
        if (legacyLighting && (item.id == LIGHTMINLIMIT || item.id == LIGHTMAXLIMIT))
            var->SetFloatValue(item.id == LIGHTMINLIMIT ? 0.f : 32.f);
        else
            var->SetFloatValue(item.data[0]);
        break;
    case SHADER_PARAM_TYPE_INTEGER:
        var->SetIntValue(int(item.data[0]));
        break;
    case SHADER_PARAM_TYPE_VEC3:
        var->SetVecValue(item.data, 3);
        break;
    case SHADER_PARAM_TYPE_VEC4:
        var->SetVecValue(item.data, 4);
        break;
    default:
        break;
    }
}

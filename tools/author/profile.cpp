#include <cstdio>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
using std::abort;
using std::clamp;
using std::string;
using std::vector;
struct IMaterialVar {
    float v[16] = {};
    string str;
    bool texture = false;
    bool IsTexture() const { return texture; }
    int GetType() { return str.find('|') != str.npos; }
    const char *GetStringValue() { return str.c_str(); }
    int GetIntValue() const { return (int)v[0]; }
    float GetFloatValue() const { return v[0]; }
    const IMaterialVar &GetMatrixValue() { return *this; }
    const float *Base() const { return v; }
    void GetVecValue(float *o, int n) { memcpy(o, v, n * 4); }
    void read(const char *t, bool tex) {
        str = t;
        texture = tex && str.size();
        if (tex)
            return;
        if (*t == '[')
            ++t;
        for (int i = 0; i < 4; i++) {
            char *e;
            v[i] = strtof(t, &e);
            if (e == t)
                break;
            t = e;
        }
    }
};
#define MATERIAL_VAR_TYPE_STRING 1
namespace Diag {
inline void warning(const char *, ...) {
}
} // namespace Diag
#define ComputeModulationColor(...) ((void)0)
#define GammaToLinear(x) (x)
#define IS_FLAG_SET(id) (params[id]->GetIntValue())
struct Pass {
    int program;
    float data[148][4];
};
static_assert(sizeof(Pass) == 4 + 148 * 16);
struct IShaderDynamicAPI {
    Pass passes[2];
    int count = 0;
    void GetMatrix(int, float *v) {
        for (int i = 0; i < 16; i++)
            v[i] = float(i % 5 == 0);
    }
    void GetWorldSpaceCameraPosition(float *) {}
    void SetVertexShaderConstant(int, const float *) {}
    float CurrentTime() { return 0; }
};
struct PixelBlock {
    float rows[148][4] = {};
    float CurrentTime() { return 0; }
    void SetPixelShaderConstant(int r, const float *v, int n = 1) { memcpy(rows[r], v, n * 16); }
    void SetVertexShaderConstant(int, const float *) {}
    void GetWorldSpaceCameraPosition(float *) {}
    void GetMatrix(int, float *) {}
    void submit(IShaderDynamicAPI *api, int i) {
        if (api->count >= 2)
            abort();
        auto &p = api->passes[api->count++];
        p.program = i;
        memcpy(p.data, rows, sizeof(rows));
    }
};
enum {
    MATERIAL_VIEW,
    BASETEXTURETRANSFORM,
    MATERIAL_VAR_NOCULL,
    MATERIAL_VAR_ALPHATEST,
    MATERIAL_VAR_TRANSLUCENT,
#define SHADER_PARAM(id, kind, val, help) id,
#include "material/parameters.inc"
#undef SHADER_PARAM
    COUNT
};

#include "material/outline_options.h"
#include "material/surface_pass.h"
#include "layout/layer_layout.h"
#include "material/layer_constants.h"
#include "layout/compact_layout.h"
#include "material/packed_inputs.inc"
#include "material/style_inputs.inc"

// Evaluate the same material inputs, sampler layout and constant rows as the draw pass.
void eval(IMaterialVar **params, IShaderDynamicAPI *pShaderAPI) {
    constexpr bool warn = false;
    constexpr bool rtx = false;
    const float lightLift = params[LOWLIGHTLIFT]->GetFloatValue();
#include "material/surface_inputs.inc"
#include "layout/select.inc"
    auto drawLayer = [&](bool prepass) {
        const bool effects = pass.detail(prepass);
        const bool extended = mainDetail || effects;
        PixelBlock pixels{};
#include "material/surface_constants.inc"
        pixels.submit(pShaderAPI, surfaceProgram(extended, effects));
    };
    if (transparent && preCutoff >= 0)
        drawLayer(true);
    drawLayer(false);
}
#include <fcntl.h>
#include <io.h>
extern "C" int evaluate(const char *const *entries, int count, Pass *out, int legacy) noexcept {
    try {
        IMaterialVar variables[COUNT];
        IMaterialVar *params[COUNT];
        for (int i = 0; i < COUNT; i++)
            params[i] = variables + i;
#define SHADER_PARAM(id, kind, val, help) params[id]->read(val, !strcmp(#kind, "SHADER_PARAM_TYPE_TEXTURE"));
#include "material/parameters.inc"
#undef SHADER_PARAM
        if (legacy) {
            params[LIGHTMINLIMIT]->read("0", false);
            params[LIGHTMAXLIMIT]->read("32", false);
            params[LOWLIGHTLIFT]->read("0.65", false);
        }
        for (int i = 0; i < 5; i++)
            params[i]->read("0", false);
        for (int i = 0; i < count; i++) {
            const char *line = entries[i * 2], *value = entries[i * 2 + 1];
#define SHADER_PARAM(id, kind, val, help)                                                                         \
    if (!strcmp(line, #id))                                                                                       \
        params[id]->read(value, !strcmp(#kind, "SHADER_PARAM_TYPE_TEXTURE"));
#include "material/parameters.inc"
#undef SHADER_PARAM
            if (!strcmp(line, "TRANSLUCENT"))
                params[MATERIAL_VAR_TRANSLUCENT]->read(value, false);
            if (!strcmp(line, "ALPHATEST"))
                params[MATERIAL_VAR_ALPHATEST]->read(value, false);
            if (!strcmp(line, "NOCULL"))
                params[MATERIAL_VAR_NOCULL]->read(value, false);
        }
        IShaderDynamicAPI api;
        eval(params, &api);
        memcpy(out, api.passes, api.count * sizeof(Pass));
        return api.count;
    } catch (...) {
        return -1;
    }
}
#ifndef AUTHOR_LIBRARY
int main(int argc, char **argv) {
    const int legacy = argc == 2 && !strcmp(argv[1], "--legacy");
    _setmode(_fileno(stdout), _O_BINARY);
    char line[2048];
    while (fgets(line, sizeof(line), stdin)) {
        vector<string> tokens;
        while (fgets(line, sizeof(line), stdin) && line[0] != '!') {
            char *value = strchr(line, ' ');
            if (!value)
                return 2;
            *value++ = 0;
            value[strcspn(value, "\r\n")] = 0;
            tokens.emplace_back(line);
            tokens.emplace_back(value);
        }
        vector<const char *> ptr;
        for (auto &s : tokens)
            ptr.push_back(s.c_str());
        Pass out[2];
        int count = evaluate(ptr.data(), int(ptr.size() / 2), out, legacy);
        if (count < 1)
            return 3;
        fwrite(out, sizeof(Pass), count, stdout);
        int sentinel = -1;
        fwrite(&sentinel, 4, 1, stdout);
    }
}
#endif

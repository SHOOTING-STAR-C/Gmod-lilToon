#pragma once
// Record state transitions with the native materialState function. Symbols are
// intentionally reordered so directly casting Unity enum values fails this test.
namespace StateChecks {
enum ShaderDepthFunc_t {
    SHADER_DEPTHFUNC_EQUAL,
    SHADER_DEPTHFUNC_ALWAYS,
    SHADER_DEPTHFUNC_NEVER,
    SHADER_DEPTHFUNC_NEAREROREQUAL,
    SHADER_DEPTHFUNC_FARTHEROREQUAL,
    SHADER_DEPTHFUNC_NEARER,
    SHADER_DEPTHFUNC_FARTHER,
    SHADER_DEPTHFUNC_NOTEQUAL
};
enum ShaderBlendOp_t {
    SHADER_BLEND_OP_MAX,
    SHADER_BLEND_OP_MIN,
    SHADER_BLEND_OP_ADD,
    SHADER_BLEND_OP_REVSUBTRACT,
    SHADER_BLEND_OP_SUBTRACT
};
enum ShaderBlendFactor_t {
    SHADER_BLEND_SRC_ALPHA,
    SHADER_BLEND_SRC_ALPHA_SATURATE,
    SHADER_BLEND_ZERO,
    SHADER_BLEND_ONE,
    SHADER_BLEND_ONE_MINUS_SRC_COLOR,
    SHADER_BLEND_DST_ALPHA,
    SHADER_BLEND_ONE_MINUS_SRC_ALPHA,
    SHADER_BLEND_DST_COLOR,
    SHADER_BLEND_SRC_COLOR,
    SHADER_BLEND_ONE_MINUS_DST_ALPHA,
    SHADER_BLEND_ONE_MINUS_DST_COLOR
};
enum {
    SHADER_ALPHAFUNC_GREATER = 1,
    SHADER_ALPHAFUNC_GEQUAL = 2
};
struct IShaderShadow {
    int depth = -1, write = -1, src = -1, dst = -1, srcA = -1, dstA = -1, rgb = -1, a = -1, op = -1, opA = -1;
    bool alphaTest = false, blend = false, cull = false, atoc = false, separate = false;
    float cutoff = -1;
    void EnableAlphaTest(bool x) { alphaTest = x; }
    void EnableBlending(bool x) { blend = x; }
    void EnableCulling(bool x) { cull = x; }
    void EnableAlphaToCoverage(bool x) { atoc = x; }
    void EnableDepthWrites(bool x) { write = x; }
    void EnableColorWrites(bool x) { rgb = x; }
    void EnableAlphaWrites(bool x) { a = x; }
    void EnableBlendingSeparateAlpha(bool x) { separate = x; }
    void DepthFunc(int x) { depth = x; }
    void AlphaFunc(int, float x) { cutoff = x; }
    void BlendFunc(int x, int y) {
        src = x;
        dst = y;
    }
    void BlendFuncSeparateAlpha(int x, int y) {
        srcA = x;
        dstA = y;
    }
    void BlendOp(int x) { op = x; }
    void BlendOpSeparateAlpha(int x) { opA = x; }
};
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#include "../src/native/surface_state.inc"
#undef MAX
static void check() {
    IShaderShadow s;
    SurfacePass pass{nullptr, nullptr, nullptr, true, false, false, .5f};
    materialState(&s, pass, false, .8f, false, false);
    if (pass.detail() || !s.cull || s.write != 0 || !s.blend || s.alphaTest || s.src != SHADER_BLEND_SRC_ALPHA ||
        s.dst != SHADER_BLEND_ONE_MINUS_SRC_ALPHA)
        std::exit(55);
    auto face = Packed::read<Packed::Faces>(
        nullptr, "0|v2|write=1|cull=0|ztest=3|src=1|dst=1|op=4|srcA=1|dstA=10|opA=1|channels=14");
    auto pre = Packed::read<Packed::Prepass>(nullptr, "0.3|v2|write=0|ztest=2|cull=1|output=2|channels=0");
    pass.face = &face;
    pass.pre = &pre;
    s = {};
    materialState(&s, pass, false, .3f, true, false);
    if (!face.valid || pass.detail() || s.cull || !s.write || s.depth != SHADER_DEPTHFUNC_EQUAL || !s.separate ||
        s.rgb != 1 || s.a != 0 || s.op != SHADER_BLEND_OP_MAX || s.opA != SHADER_BLEND_OP_SUBTRACT ||
        s.dstA != SHADER_BLEND_ONE_MINUS_SRC_ALPHA || s.src != SHADER_BLEND_ONE || s.dst != SHADER_BLEND_ONE)
        std::exit(56);
    s = {};
    materialState(&s, pass, true, .3f, true, false);
    if (!pass.detail(true) || s.cull || s.write != 0 || s.depth != SHADER_DEPTHFUNC_NEARER || s.rgb || s.a ||
        s.separate || s.alphaTest)
        std::exit(57);
    face = Packed::read<Packed::Faces>(nullptr, "0|v2|cut=0.001|cull=0");
    pre = Packed::read<Packed::Prepass>(nullptr, "0.5|v2|color=1,1,1,1|output=0|cull=2");
    for (bool first : {true, false}) {
        s = {};
        materialState(&s, pass, first, .5f, true, false);
        if (pass.detail(first) || !s.alphaTest || s.cull != first || !s.blend ||
            s.cutoff != (first ? .5f : 1.f / 255.f))
            std::exit(60);
    }
    pre = Packed::read<Packed::Prepass>(nullptr, "0.5|v2|color=1,1,1,0.8|output=0");
    if (!pass.detail(true) || pass.mode(true) != 3)
        std::exit(61);
    face = Packed::read<Packed::Faces>(nullptr, "0|v2|atoc=1");
    pass.transparent = false;
    pass.cutout = true;
    s = {};
    materialState(&s, pass, false, -1, false, false);
    if (!s.atoc || !s.alphaTest || s.blend || !pass.detail(false, true) || pass.mode(false) != 1)
        std::exit(58);
    if (Packed::read<Packed::Faces>(nullptr, "0|v2|channels=4").valid ||
        Packed::read<Packed::Prepass>(nullptr, "0|v2|dstA=9").valid)
        std::exit(59);
}
} // namespace StateChecks

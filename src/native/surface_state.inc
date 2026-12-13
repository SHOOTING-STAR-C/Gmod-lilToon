// Unity enum values are not assumed to equal SDK enum values.
static void materialState(IShaderShadow *shadow, const SurfacePass &pass, bool first, float preCutoff,
                          bool premultiply, bool transparentWrite) {
    const auto *face = pass.face;
    const auto *pre = pass.pre;
    const int test = pass.mode(first);
    shadow->EnableCulling(pass.cull(first) == 2);
    // Explicit clip uses tinted source opacity, including when the prepass returns a flat color.
    shadow->EnableAlphaTest(test != 3 && (first || pass.cutout || pass.tinyCut()));
    float threshold = first ? preCutoff : pass.threshold();
    if (pass.transparent && threshold > 0)
        threshold = MAX(1.f / 255.f, threshold);
    if (test == 1 || test == 2)
        shadow->AlphaFunc(SHADER_ALPHAFUNC_GREATER, 0);
    else
        shadow->AlphaFunc(SHADER_ALPHAFUNC_GEQUAL, threshold);
    if (!first && pass.atoc())
        shadow->EnableAlphaToCoverage(true);
    const auto configure = [&](const auto *v) {
        if (v && v->ztest.present) {
            static constexpr ShaderDepthFunc_t compare[] = {
                SHADER_DEPTHFUNC_ALWAYS,   SHADER_DEPTHFUNC_NEVER,          SHADER_DEPTHFUNC_NEARER,
                SHADER_DEPTHFUNC_EQUAL,    SHADER_DEPTHFUNC_NEAREROREQUAL,  SHADER_DEPTHFUNC_FARTHER,
                SHADER_DEPTHFUNC_NOTEQUAL, SHADER_DEPTHFUNC_FARTHEROREQUAL, SHADER_DEPTHFUNC_ALWAYS};
            shadow->DepthFunc(compare[int(v->ztest[0])]);
        } else if (pass.transparent)
            shadow->DepthFunc(SHADER_DEPTHFUNC_NEAREROREQUAL);
        if (v && v->write.present)
            shadow->EnableDepthWrites(v->write[0] != 0);
        else if (pass.transparent)
            shadow->EnableDepthWrites(first || transparentWrite);
        if (v && v->channels.present) {
            const int bits = int(v->channels[0]);
            shadow->EnableColorWrites((bits & 14) != 0);
            shadow->EnableAlphaWrites((bits & 1) != 0);
        }
        const bool alpha = v && (v->srcA.present || v->dstA.present || v->opA.present);
        if (pass.transparent || alpha || (v && (v->src.present || v->dst.present || v->op.present))) {
            static constexpr ShaderBlendFactor_t factors[] = {SHADER_BLEND_ZERO,
                                                              SHADER_BLEND_ONE,
                                                              SHADER_BLEND_DST_COLOR,
                                                              SHADER_BLEND_SRC_COLOR,
                                                              SHADER_BLEND_ONE_MINUS_DST_COLOR,
                                                              SHADER_BLEND_SRC_ALPHA,
                                                              SHADER_BLEND_ONE_MINUS_SRC_COLOR,
                                                              SHADER_BLEND_DST_ALPHA,
                                                              SHADER_BLEND_ONE_MINUS_DST_ALPHA,
                                                              SHADER_BLEND_SRC_ALPHA_SATURATE,
                                                              SHADER_BLEND_ONE_MINUS_SRC_ALPHA};
            static constexpr ShaderBlendOp_t ops[] = {SHADER_BLEND_OP_ADD, SHADER_BLEND_OP_SUBTRACT,
                                                      SHADER_BLEND_OP_REVSUBTRACT, SHADER_BLEND_OP_MIN,
                                                      SHADER_BLEND_OP_MAX};
            int src = pass.transparent && !premultiply ? 5 : 1, dst = pass.transparent ? 10 : 0;
            if (v) {
                if (v->src.present)
                    src = int(v->src[0]);
                if (v->dst.present)
                    dst = int(v->dst[0]);
                if (v->op.present)
                    shadow->BlendOp(ops[int(v->op[0])]);
            }
            shadow->EnableBlending(true);
            shadow->BlendFunc(factors[src], factors[dst]);
            if (alpha) {
                shadow->EnableBlendingSeparateAlpha(true);
                shadow->BlendFuncSeparateAlpha(factors[int(v->srcA[0])], factors[int(v->dstA[0])]);
                shadow->BlendOpSeparateAlpha(ops[int(v->opA[0])]);
            }
        }
    };
    if (first)
        configure(pre);
    else
        configure(face);
}

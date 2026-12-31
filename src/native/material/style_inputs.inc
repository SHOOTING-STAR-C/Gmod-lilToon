// Included inside GmodLilToon's SDK class so it sees the registered parameter indices.
CharacterStyle::Binding styleBinding(IMaterialVar **params, const SurfaceFields &fields, int caps, bool reflection,
                                     bool extra, bool layers, bool masks, bool glitter) {
    CharacterStyle::Binding result;
    auto f = [&](int id) { return params[id]->GetFloatValue(); };
    result.anisotropy = f(USEANISOTROPY) && ((reflection && f(ANISOTROPY2REFLECTION)) ||
                                             (caps && (f(ANISOTROPY2MATCAP) || f(ANISOTROPY2MATCAP2ND))));
    const bool shadows = f(USESHADOW) != 0;
    if (!shadows && !result.anisotropy)
        return result;
    bool needed =
        result.anisotropy || (shadows && (f(SHADOWNORMALSTRENGTH) != 1 || f(SHADOW2NDNORMALSTRENGTH) != 1 ||
                                          f(SHADOW3RDNORMALSTRENGTH) != 1 || f(BACKFACEFORCESHADOW) != 0));
    const bool noise =
        reflection && result.anisotropy && f(ANISOTROPY2REFLECTION) && f(APPLYSPECULAR) &&
        (f(ANISOTROPYSHIFTNOISESCALE) != 0 ||
         (fields.secondPower(f(ANISOTROPY2NDSPECULARSTRENGTH)) != 0 && f(ANISOTROPY2NDSHIFTNOISESCALE) != 0));
    const int ids[] = {SHADOWSTRENGTHMASK,   SHADOWBORDERMASK,    SHADOWBLURMASK,
                       SHADOWCOLORTEX,       SHADOW2NDCOLORTEX,   SHADOW3RDCOLORTEX,
                       ANISOTROPYTANGENTMAP, ANISOTROPYSCALEMASK, ANISOTROPYSHIFTNOISEMASK};
    for (int j = 0; j < 9; ++j) {
        result.ids[j] = ids[j];
        result.active[j] = (j < 6 ? shadows : (j == 8 ? noise : result.anisotropy)) && params[ids[j]]->IsTexture();
        needed |= result.active[j];
    }
    if (!needed)
        return result;
    result.choose(caps, reflection, extra, layers, masks, glitter);
    result.needed = true;
    return result;
}

void uploadStyle(PixelBlock *api, IMaterialVar **params, const SurfaceFields &fields,
                 const CharacterStyle::Binding &style, bool cap, bool cap2) {
    auto f = [&](int id) { return params[id]->GetFloatValue(); };
    auto on = [&](int j) { return style.flag(j); };
    float data[10][4] = {};
    auto row = [&](int reg, float a, float b, float c, float d) {
        auto v = data[reg - 16];
        v[0] = a;
        v[1] = b;
        v[2] = c;
        v[3] = d;
    };
    row(16, f(SHADOWNORMALSTRENGTH), f(SHADOW2NDNORMALSTRENGTH), f(SHADOW3RDNORMALSTRENGTH), f(SHADOWPOSTAO));
    params[SHADOWAOSHIFT]->GetVecValue(data[1], 4);
    params[SHADOWAOSHIFT2]->GetVecValue(data[2], 4);
    row(19, on(0), on(1), on(2), f(BACKFACEFORCESHADOW));
    row(20, on(3), on(4), on(5), style.anisotropy);
    if (style.anisotropy) {
        row(21, on(6), on(7), on(8), f(ANISOTROPYSCALE));
        row(22, f(ANISOTROPY2REFLECTION), f(ANISOTROPY2MATCAP), f(ANISOTROPY2MATCAP2ND), 0);
        row(23, f(ANISOTROPYTANGENTWIDTH), f(ANISOTROPYBITANGENTWIDTH), f(ANISOTROPYSHIFT),
            f(ANISOTROPYSHIFTNOISESCALE));
        row(24, f(ANISOTROPY2NDTANGENTWIDTH), f(ANISOTROPY2NDBITANGENTWIDTH), f(ANISOTROPY2NDSHIFT),
            f(ANISOTROPY2NDSHIFTNOISESCALE));
    }
    row(25, f(ANISOTROPYSPECULARSTRENGTH), f(ANISOTROPY2NDSPECULARSTRENGTH), cap, cap2);
    if (style.anisotropy)
        fields.applyFiber(data);
    api->SetPixelShaderConstant(132, &data[0][0], 10);
}

void uploadMainUV(IShaderDynamicAPI *api, PixelBlock *pixels, const float *st, const float *motion, bool animated, bool rawBC,
                  const SurfacePass &pass, const float *matrix, bool first, bool hull) {
    float mainST[4] = {st[0], rawBC ? -st[1] : st[1], st[2], st[3] + (rawBC ? st[1] : 0)};
    float transform[4] = {1, 0, 0, 0};
    if (animated)
        LayerMath::motion(transform, motion, motion[2], (float)api->CurrentTime(), false);
    api->SetVertexShaderConstant(232, mainST);
    api->SetVertexShaderConstant(233, transform);
    if (pass.detail(first, hull))
        pass.upload(pixels, mainST, transform, matrix, first, hull);
}

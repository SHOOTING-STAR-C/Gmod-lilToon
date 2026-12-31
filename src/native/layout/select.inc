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
        else if (warn)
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
    if (!style.selected() && warn)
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

auto surfaceProgram = [&](bool extended, bool effects) {
    int base = 96 * extended + 4 * cap2 + 2 * cap + bump;
    const int program = style.selected() ? style.index
                        : sparse         ? Compact::program(sparse, glitter)
                        : layout ? LayerLayout::program(layout, glitter, edges)
                                 : base + (sharedMetal ? 64 + 16 * edges + 8 * glitter
                                                       : 32 * edges + 16 * glitter + 8 * reflection);
    return Compact::surfaceIndex(program, effects);
};

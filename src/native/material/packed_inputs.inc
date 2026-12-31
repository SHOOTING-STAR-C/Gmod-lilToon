// Included inside the shader class. Ordinary numeric IMaterialVars never
// stringify or touch the parser. Cache references live only during this draw.
template <class T> static const T *extension(IMaterialVar *var, bool warn, const char *key) {
    if (var->GetType() != MATERIAL_VAR_TYPE_STRING)
        return nullptr;
    const auto &parsed = Packed::read<T>(var, var->GetStringValue());
    if (!parsed.valid && warn)
        Diag::warning("Gmod-lilToon: invalid %s extension, using scalar only.\n", key);
    return &parsed;
}
struct SurfaceFields {
    const Packed::Lighting *light;
    const Packed::Shadow *shade;
    const Packed::Fiber *fiber;
    SurfaceFields(IMaterialVar **v, bool warn)
        : light(extension<Packed::Lighting>(v[ASUNLIT], warn, "$asunlit")),
          shade(extension<Packed::Shadow>(v[SHADOWSTRENGTH], warn, "$shadowstrength")),
          fiber(extension<Packed::Fiber>(v[ANISOTROPYSCALE], warn, "$anisotropyscale")) {}
    float vertexLightStrength() const { return light && light->valid ? light->vertex[0] : 0.f; }
    float secondPower(float fallback) const { return fiber ? fiber->power2.get(fallback) : fallback; }
    void applyFiber(float (&data)[10][4]) const {
        if (!fiber)
            return;
        data[5][3] = fiber->bias;
        auto lobe = [](float *row, float &weight, const Packed::Field &width, const Packed::Field &across,
                       const Packed::Field &shift, const Packed::Field &power) {
            row[0] = width.get(row[0]);
            row[1] = across.get(row[1]);
            row[2] = shift.get(row[2]);
            weight = power.get(weight);
        };
        lobe(data[7], data[9][0], fiber->width, fiber->across, fiber->shift, fiber->power);
        lobe(data[8], data[9][1], fiber->width2, fiber->across2, fiber->shift2, fiber->power2);
    }
    // Apply only supplied fields, retaining standalone values and live proxy changes.
    void adjust(int reg, float *v) const {
        if (light) {
            if (reg == 73) {
                v[0] = light->mono.get(v[0]);
                v[1] = light->bias;
                v[2] = light->lift.get(v[2]);
            } else if (reg == 112) {
                v[0] = light->minimum.get(v[0]);
                v[1] = light->maximum.get(v[1]);
                if ((light->minimum.present || light->maximum.present) && v[0] > v[1])
                    v[0] = v[1];
            } else if (reg == 87) {
                for (int i = 0; i < 3; ++i)
                    v[i] *= light->tint[i];
            }
        }
        if (shade) {
            if (reg == 67) {
                v[0] = shade->border.get(v[0]);
                v[1] = shade->blur.get(v[1]);
                v[2] = shade->border2.get(v[2]);
                v[3] = shade->blur2.get(v[3]);
            } else if (reg == 72)
                v[1] = shade->bias;
            else if (reg == 118) {
                v[0] = shade->border3.get(v[0]);
                v[1] = shade->blur3.get(v[1]);
                v[3] = shade->env.get(v[3]);
            }
        }
    }
    void tint(int reg, float *v) const {
        if (shade && (reg == 65 || reg == 66 || reg == 117))
            for (int i = 0; i < 3; ++i)
                v[i] *= shade->tint[i];
    }
};

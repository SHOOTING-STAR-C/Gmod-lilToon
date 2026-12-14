// Included in the SDK shader class. Only submit() touches the engine PS cache.
// The SM3 compiler's c32..147 are virtual addresses, not Source register numbers.
struct PixelBlock {
    float rows[148][4];
    void SetPixelShaderConstant(int first, const float *value, int count = 1) {
        if (first >= 32 && first < 148 && count > 0 && count <= 148 - first)
            memcpy(rows[first], value, count * sizeof(rows[0]));
    }

    void submit(IShaderDynamicAPI *api, int program) const {
        struct FixedRow { unsigned char id; unsigned int bits[4]; };
        struct Plan { int index, start, size, count; unsigned char live[22]; };
#include "ps32_plans.inc"
        static_assert(sizeof(offsets) / sizeof(offsets[0]) == Compact::CoverageFirst + Compact::CoverageOffset + 1);
        const Plan *selected = nullptr;
        if (program >= 0 && program < int(sizeof(offsets) / sizeof(offsets[0])) - 1) {
            for (int i = offsets[program]; i < offsets[program + 1]; ++i) {
                const Plan &p = plans[i];
                int j = 0;
                for (; j < p.size; ++j) {
                    const FixedRow &v = fixed[p.start + j];
                    if (memcmp(rows[v.id], v.bits, 16))
                        break;
                }
                if (j == p.size) {
                    selected = &p;
                    break;
                }
            }
        }
        if (!selected) {
            static thread_local bool warned = false;
            if (!warned) {
                Warning("Gmod-lilToon: PS32 profile missing for %d, using basic lighting.\n", program);
                warned = true;
            }
            selected = &plans[0];
        }
        float block[22][4];
        for (int j = 0; j < selected->count; ++j)
            memcpy(block[j], rows[selected->live[j]], 16);
        // SDK shader_constant_register_map.h reserves c12 and c29..30 for fog and light scale.
        // Keep c31 untouched as well. The generated table limits live[] to 22 entries.
        const int count = selected->count;
        if (count > 0)
            api->SetPixelShaderConstant(6, &block[0][0], count < 6 ? count : 6);
        if (count > 6 && count <= 22)
            api->SetPixelShaderConstant(13, &block[6][0], count - 6);
        api->SetPixelShaderIndex(selected->index);
    }
};

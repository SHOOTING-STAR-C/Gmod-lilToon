// Only this staging block uploads pixel constants to the engine PS cache.
// The SM3 compiler's c32..147 are virtual addresses, not Source register numbers.
struct PixelBlock {
    float rows[148][4];
    void SetPixelShaderConstant(int first, const float *value, int count = 1) {
        if (first >= 32 && first < 148 && count > 0 && count <= 148 - first)
            memcpy(rows[first], value, count * sizeof(rows[0]));
    }

    void submit(IShaderDynamicAPI *api, int program, Addon::Route route) const {
        struct LivePlan { int count; unsigned char live[22]; };
#include "addon_live.inc"
#include "pixel_live.inc"
#include "v1_1_6/addon_live.inc"
#include "v1_1_6/pixel_live.inc"
        static_assert(sizeof(pixelPlans) == sizeof(livePlans));
        static_assert(sizeof(legacyPixelPlans) == sizeof(legacyLivePlans));
        static_assert(sizeof(legacyLivePlans) == sizeof(livePlans));
        static_assert(sizeof(livePlans) / sizeof(livePlans[0]) == Compact::CoverageFirst + Compact::CoverageOffset);
        const bool match = program == route.logical && route.slot > 0 &&
                           program >= 0 && program < int(sizeof(livePlans) / sizeof(livePlans[0]));
        const bool pixel = match && route.pixel;
        const LivePlan *plans = route.legacy ? (pixel ? legacyPixelPlans : legacyLivePlans)
                                            : (pixel ? pixelPlans : livePlans);
        const auto &selected = plans[match ? program : 0];
        Diag::program(program, match ? route.slot : 0);
        if (!match) {
            static thread_local bool warned = false;
            if (!warned)
                Diag::warning("Gmod-lilToon: addon layout changed (%d -> %d, slot=%d), using basic lighting.\n",
                              route.logical, program, route.slot);
            warned = true;
        }
        upload(api, selected.live, selected.count);
        api->SetPixelShaderIndex(match ? route.slot : 0);
    }

    void submitFlashlight(IShaderDynamicAPI *api, int slot) const {
        static constexpr unsigned char live[] = {
#include "flashlight_live.inc"
        };
        static constexpr unsigned char legacy[] = {
#include "v1_1_6/flashlight_live.inc"
        };
        static_assert(sizeof(live) <= 22 && sizeof(legacy) <= 22);
        // ps32.link maps c80..85 to c0..5. The light pass never needs the ambient cube.
        api->SetPixelShaderConstant(0, rows[80], 6);
        upload(api, slot ? legacy : live, slot ? sizeof(legacy) : sizeof(live));
        api->SetPixelShaderIndex(slot);
    }

    void upload(IShaderDynamicAPI *api, const unsigned char *live, int count) const {
        if (count <= 0 || count > 22)
            return;
        float block[22][4];
        for (int j = 0; j < count; ++j)
            memcpy(block[j], rows[live[j]], 16);
        // SDK shader_constant_register_map.h reserves c12 and c29..30 for fog and light scale.
        // Keep c31 untouched as well. The generated table limits live[] to 22 entries.
        api->SetPixelShaderConstant(6, &block[0][0], count < 6 ? count : 6);
        if (count > 6 && count <= 22)
            api->SetPixelShaderConstant(13, &block[6][0], count - 6);
    }
};

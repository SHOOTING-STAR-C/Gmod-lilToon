#pragma once
#include <charconv>
#include "addon_abi.inc"

// VMT wire format: scalar|d1|LLLLSSSSPPPPQQQQ|glt_<ABI>_<digest>_ps30
// Logical programs L,P -> dynamic combos S,Q (ffff0000 = absent prepass).
// Only compiled addon bindings are accepted.
namespace Addon {
constexpr int OutlineCount = 4;
struct Route {
    int logical = -1;
    int slot = 0;
    bool pixel = false;
    bool legacy = false;
};
struct Binding {
    const char *name = nullptr;
    float lift = 0;
    Route main, pre;
    bool invalid = false, paired = false, legacy = false;
    const char *shader() const {
        return name && !strcmp(name, LIL_CORE_KEY) ? "lilsrc_surface_ps30" : name;
    }
    // Legacy programs keep their original slot. Dual packs use adjacent
    // standard/pixel slots, including the separate transparent prepass.
    Route pass(bool depth, int extraLights) const {
        Route r = depth ? pre : main;
        r.legacy = legacy;
        if (paired && extraLights > 0 && r.slot > 0) {
            ++r.slot;
            r.pixel = true;
        }
        return r;
    }
    // 同一帧可交替绘制不同版本。所有附加通道均从本次材质绑定选择。
    Route outline(int logical, bool extended, bool coverage) const {
        const int slot = 1 + int(extended) + 2 * int(coverage) + (legacy ? OutlineCount : 0);
        return {logical, slot, false, legacy};
    }
    int flashlightSlot() const { return legacy ? 1 : 0; }
    bool widenBands() const { return legacy && paired; }
};
inline Binding read(IMaterialVar *v) {
    if (v->GetType() != MATERIAL_VAR_TYPE_STRING)
        return {};
    const char *p = v->GetStringValue();
    const char *end = p + strlen(p);
    Binding b;
    auto number = std::from_chars(p, end, b.lift);
    if (number.ptr == end)
        return {};
    b.invalid = true;
    constexpr char prefix[] = "glt_" LIL_ADDON_ABI "_";
    constexpr int head = sizeof(prefix) - 1;
    p = number.ptr;
    if (number.ec != std::errc{} || end - p != 4 + 16 + 1 + head + 16 + 5 ||
        memcmp(p, "|d1|", 4) || p[20] != '|' ||
        memcmp(end - 5, "_ps30", 5))
        return b;
    // 旧包自带像素程序，沿用发布时的寄存器布局和补光方式。
    const bool oldStandard = !memcmp(p+21, "glt_" LIL_LEGACY_ABI "_", head);
    const bool oldPixel = !memcmp(p+21, "glt_" LIL_LEGACY_PIXEL_ABI "_", head);
    const bool oldPair = !memcmp(p+21, "glt_" LIL_LEGACY_PAIR_ABI "_", head);
    b.legacy = oldStandard || oldPixel || oldPair;
    b.paired = oldPair || !memcmp(p+21, "glt_" LIL_PAIR_ABI "_", head);
    const bool pixelOnly = oldPixel || !memcmp(p+21, "glt_" LIL_PIXEL_ABI "_", head);
    if (!oldStandard && !b.paired && !pixelOnly && memcmp(p+21, prefix, head))
        return b;
    b.main.pixel = b.pre.pixel = pixelOnly;
    auto field = [](const char *s, int &value) {
        auto r = std::from_chars(s, s + 4, value, 16);
        return r.ec == std::errc{} && r.ptr == s + 4 && value >= 0;
    };
    if (!field(p + 4, b.main.logical) || !field(p + 8, b.main.slot) ||
        !field(p + 12, b.pre.logical) || !field(p + 16, b.pre.slot))
        return b;
    for (const char *q = end - 21; q < end - 5; ++q)
        if (!(*q >= '0' && *q <= '9') && !(*q >= 'a' && *q <= 'f'))
            return b;
    b.name = p + 21;
    b.invalid = false;
    return b;
}
// Registry owns the mounted-file check. Never call it from the draw loop.
int comboCount(const char *name, const char *shader);
inline bool valid(const Binding &b, int limit) {
    if (b.invalid || !b.name)
        return false;
    const char *shader = b.shader();
    const int count = comboCount(b.name, shader);
    if (b.paired && (count % 2 != 1 || b.main.slot % 2 != 1 ||
                     (b.pre.slot && b.pre.slot % 2 != 1)))
        return false;
    const int reserved = shader == b.name ? 0 : 2 * OutlineCount;
    return b.main.logical < limit && b.main.slot > reserved && b.main.slot < count &&
           ((b.pre.logical == 65535 && b.pre.slot == 0) ||
            (b.pre.logical < limit && b.pre.slot > reserved && b.pre.slot < count));
}
} // namespace Addon

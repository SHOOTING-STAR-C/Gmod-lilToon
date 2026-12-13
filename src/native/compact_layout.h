#pragma once
#include "style_layout.h"

// Sparse layers are a fallback only. Compile-time first fit, no PS indirection.
// s0/s1, s9 and s11..15 stay fixed. Other groups are allocated in order.
namespace Compact {
constexpr int FirstPS = CharacterStyle::candidates.program[CharacterStyle::Count];
struct Plan {
    int caps, reflection, detail, masks;
    int maskSlots[4], detailSlots[4];
};
constexpr Plan allocate(int caps, int reflection, int detail, int masks) {
    Plan p = {caps, reflection, detail, masks};
    int next = 2 + 2 * caps;
    for (int j = 0; j < 8; ++j) {
        if (j < 4 ? !(masks & (1 << j)) : !(detail & (1 << ((j - 4) / 2))))
            continue;
        if (next == 9)
            ++next;
        if (next > 10 || (reflection && next >= 6))
            throw "sampler overflow";
        if (j < 4)
            p.maskSlots[j] = next++;
        else
            p.detailSlots[j - 4] = next++;
    }
    return p;
}
#define NONE(c, r, d) allocate(c, r, d, 0),
#define ALL(c, r, d) allocate(c, r, d, 15),
#define PAIRS(c, r, d)                                                                                            \
    allocate(c, r, d, 3), allocate(c, r, d, 5), allocate(c, r, d, 9), allocate(c, r, d, 6),                       \
        allocate(c, r, d, 10), allocate(c, r, d, 12),
constexpr Plan plans[] = {
#include "compact_profiles.inc"
};
#undef PAIRS
#undef NONE
#undef ALL
constexpr int Count = sizeof(plans) / sizeof(plans[0]);
constexpr int key(int caps, bool reflection, int detail, int masks) {
    return (((caps * 2 + int(reflection)) * 4 + detail) * 16 + masks);
}
struct Lookup {
    unsigned short ids[3 * 2 * 4 * 16] = {};
    constexpr Lookup() {
        for (int i = 0; i < Count; ++i) {
            const auto &p = plans[i];
            for (int mask = 0; mask < 16; ++mask) {
                if (mask & ~p.masks)
                    continue;
                auto &id = ids[key(p.caps, p.reflection, p.detail, mask)];
                if (!id)
                    id = i + 1;
            }
        }
    }
};
constexpr Lookup lookup{};
inline const Plan *select(int caps, bool reflection, bool adjust, bool second, int masks) {
    const int id = lookup.ids[key(caps, reflection, int(adjust) + 2 * int(second), masks)];
    return id ? &plans[id - 1] : nullptr;
}
inline int program(const Plan *p, bool glitter) {
    return FirstPS + 2 * int(p - plans) + int(glitter);
}
constexpr int JointFirst = FirstPS + 2 * Count;
constexpr int OutlineExtended = JointFirst + Count;
// This sentinel is only used with a sparse layout. A single live semantic
// owns s9. Its color space is determined by the semantic in SHADOW_STATE.
constexpr CharacterStyle::Profile single = {0, 0, 0, 4, {9, 9, 9, 9, 9, 9, 9, 9, 9}};
inline bool attach(CharacterStyle::Binding &style, const Plan *p, bool glitter) {
    if (!p || style.selected() || !style.needed || glitter || (style.maps & (style.maps - 1u)))
        return false;
    style.profile = &single;
    style.index = JointFirst + int(p - plans);
    return true;
}
// One row per mask of occupied 2D layers, opacity and glitter. Free slots
// prefer opacity and glitter, then inactive layer slots. Never borrow a cube or a live layer.
constexpr int MultiFirst = OutlineExtended + 1, RegularCount = 6;
// Only the detail bank and hull programs are mirrored. Keep the fast programs
// free of VPOS, texkill and extra constant uploads.
constexpr int CoverageFirst = MultiFirst + 2 * (RegularCount + Count);
constexpr int CoverageOffset = CoverageFirst - 96;
inline int surfaceIndex(int program, bool effects) {
    return program + (effects ? CoverageOffset : 0);
}
struct FreeSlots {
    unsigned char slots[6] = {};
    unsigned char size = 0;
};
struct Pool {
    FreeSlots rows[64] = {};
    constexpr Pool() {
        constexpr int slots[] = {15, 9, 11, 12, 14, 13};
        constexpr int bits[] = {16, 32, 1, 2, 8, 4};
        for (int i = 0; i < 64; ++i)
            for (int j = 0; j < 6; ++j)
                if (!(i & bits[j]))
                    rows[i].slots[rows[i].size++] = slots[j];
    }
};
constexpr Pool pool{};
// A layered material has at most five free slots. Store only the first five
// semantic indices, but count all requests so overflow fails before binding.
struct Demand {
    unsigned char count = 0, semantic[5] = {};
};
struct Demands {
    Demand rows[512] = {};
    constexpr Demands() {
        for (unsigned mask = 0; mask < 512; ++mask) {
            auto &row = rows[mask];
            for (int j = 0; j < 9; ++j) {
                if (!(mask & (1u << j)))
                    continue;
                if (row.count < 5)
                    row.semantic[row.count] = static_cast<unsigned char>(j);
                ++row.count;
            }
        }
    }
};
constexpr Demands demands{};
inline const FreeSlots &available(int layers, bool opacity, bool glitter) {
    return pool.rows[layers | (opacity ? 16 : 0) | (glitter ? 32 : 0)];
}
constexpr int multiIndex(int layout, const Plan *p, bool glitter) {
    int i = p ? RegularCount + int(p - plans) : layout - 1;
    return MultiFirst + 2 * i + int(glitter);
}
inline bool attachMulti(CharacterStyle::Binding &style, int layout, const Plan *p, int layers, bool opacity,
                        bool glitter) {
    if (style.selected() || !style.needed || layout < 1 || layout > RegularCount || layers < 1 || layers > 15 ||
        (style.maps & ~511u))
        return false;
    const auto &free = available(layers, opacity, glitter);
    const auto &request = demands.rows[style.maps];
    if (request.count > free.size)
        return false;
    for (auto &slot : style.routes)
        slot = 0;
    for (int i = 0; i < request.count; ++i)
        style.routes[request.semantic[i]] = free.slots[i];
    style.routed = true;
    style.index = multiIndex(layout, p, glitter);
    return true;
}
} // namespace Compact

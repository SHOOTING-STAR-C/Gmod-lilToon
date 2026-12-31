#pragma once
#include <intrin.h>

// The compiler reads this exact table, including order. Zero means no sampler.
namespace CharacterStyle {
constexpr int OutlineVS = 8, OutlinePS = 216, FirstPS = 217;
struct Profile {
    int caps, reflection, extra, layout;
    int slots[9];
};
#define STYLE(cap, refl, detail, layout, ...) {cap, refl, detail, layout, {__VA_ARGS__}},
constexpr Profile profiles[] = {
#include "style_profiles.inc"
};
#undef STYLE

constexpr int Count = sizeof(profiles) / sizeof(profiles[0]);
constexpr int Words = (Count + 63) / 64;
constexpr int key(int caps, bool reflection, bool extra, bool layers, bool masks, bool glitter) {
    return caps * 32 + 16 * int(reflection) + 8 * int(extra) + 4 * int(layers) + 2 * int(masks) + int(glitter);
}
// Bit i represents profile i. Keep the first matching profile, including
// layouts that borrow s9 when glitter is off. No allocations or linear scans during draw.
struct Candidates {
    unsigned long long state[96][Words] = {};
    unsigned long long maps[512][Words] = {};
    int program[Count + 1] = {};
    constexpr Candidates() {
        program[0] = FirstPS;
        for (int i = 0; i < Count; ++i) {
            const auto &p = profiles[i];
            int available = 0;
            bool borrows = false;
            for (int j = 0; j < 9; ++j) {
                if (p.slots[j])
                    available |= 1 << j;
                borrows |= p.slots[j] == 9;
            }
            program[i + 1] = program[i] + (borrows ? 1 : 2);
            const auto bit = 1ull << (i % 64);
            for (int sub = available;; sub = (sub - 1) & available) {
                maps[sub][i / 64] |= bit;
                if (!sub)
                    break;
            }
            for (int flags = 0; flags < 16; ++flags) {
                if (((flags & 8) && !p.extra) || bool(flags & 4) != bool(p.layout) ||
                    ((flags & 2) && p.layout > 3) || ((flags & 1) && borrows))
                    continue;
                state[p.caps * 32 + p.reflection * 16 + flags][i / 64] |= bit;
            }
        }
    }
};
constexpr Candidates candidates{};

struct Binding {
    const Profile *profile = nullptr;
    int index = 0;
    int ids[9] = {};
    bool active[9] = {};
    bool anisotropy = false;
    bool needed = false;
    unsigned maps = 0;
    bool routed = false;
    unsigned char routes[9] = {};
    bool selected() const { return profile || routed; }
    int slot(int j) const { return routed ? routes[j] : profile->slots[j]; }
    float flag(int j) const { return routed ? float(routes[j]) : float(active[j]); }

    void choose(int caps, bool reflection, bool extra, bool layers, bool masks, bool glitter) {
        profile = nullptr;
        routed = false;
        index = 0;
        maps = 0;
        for (int j = 0; j < 9; ++j)
            maps |= int(active[j]) << j;
        const int state = key(caps, reflection, extra, layers, masks, glitter);
        for (int w = 0; w < Words; ++w) {
            unsigned long first;
            if (_BitScanForward64(&first, candidates.state[state][w] & candidates.maps[maps][w])) {
                const int id = w * 64 + int(first);
                profile = &profiles[id];
                index = candidates.program[id] + int(glitter);
                return;
            }
        }
    }
};
} // namespace CharacterStyle

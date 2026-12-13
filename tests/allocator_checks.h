#pragma once
#include "multi_checks.h"
#include "field_checks.h"

// The original first-match policy serves as an independent oracle for the index.
static void checkAllocators() {
    checkMulti();
    FieldTest::check();
    using namespace CharacterStyle;
    for (auto &p : Compact::plans) {
        for (unsigned mask = 0; mask < 512; ++mask)
            for (int glitter = 0; glitter < 2; ++glitter) {
                Binding style;
                style.needed = true;
                style.maps = mask;
                bool selected = Compact::attach(style, &p, glitter);
                if (selected != (!glitter && (mask & (mask - 1u)) == 0))
                    std::exit(19);
                if (selected &&
                    (style.index != Compact::JointFirst + (&p - Compact::plans) || style.profile->slots[0] != 9))
                    std::exit(20);
            }
    }
    auto read = [](const char *s) { return OutlineOptions::read(nullptr, s); };
    if (read("0.025").bias != .025f || read("0").extended || !read("0|v1|uv=1,2,3,4").extended ||
        read("0|v1|uv=1,2,3,4").uv[3] != 4 || read("0|v1|lit=1,1,1,2").valid ||
        read("0|v1|hsvg=0,1,1,nan").valid || read("0|v1|uv=0,0,0,0|uv=1,1,0,0").valid || read("0|v2").valid ||
        read("0|v1|unknown=1").valid || read("0|v1|motion=0").valid)
        std::exit(21);
    int added = 0;
    for (int k = 0; k < 96; ++k) {
        int caps = k / 32;
        bool reflection = k & 16, extra = k & 8, layers = k & 4, masks = k & 2, glitter = k & 1;
        Binding actual;
        for (int request = 0; request < 512; ++request) {
            for (int j = 0; j < 9; ++j)
                actual.active[j] = request & (1 << j);
            actual.choose(caps, reflection, extra, layers, masks, glitter);
            const Profile *expected = nullptr;
            for (const auto &p : profiles) {
                if (p.caps != caps || p.reflection != int(reflection) || (extra && !p.extra) ||
                    bool(p.layout) != layers || (layers && masks && p.layout > 3))
                    continue;
                bool fits = true;
                for (int j = 0; j < 9; ++j)
                    if ((actual.active[j] && !p.slots[j]) || (glitter && p.slots[j] == 9))
                        fits = false;
                if (fits) {
                    expected = &p;
                    break;
                }
            }
            int program = FirstPS;
            if (expected) {
                for (auto p = profiles; p < expected; ++p) {
                    bool borrowed = false;
                    for (auto slot : p->slots)
                        borrowed |= slot == 9;
                    program += borrowed ? 1 : 2;
                }
                if (program >= 292)
                    ++added;
            }
            if (actual.profile != expected || (expected && actual.index != program + glitter))
                std::exit(10);
        }
    }
    int before = 0, after = 0;
    for (int k = 0; k < 384; ++k) {
        int caps = k / 128, masks = k % 16;
        bool reflection = k & 64, adjust = k & 16, second = k & 32;
        bool prior = LayerLayout::select(caps > 0, reflection, masks != 0, adjust || second) != 0;
        int cost = 2 * caps + 4 * int(reflection) + 2 * int(adjust) + 2 * int(second);
        for (int j = 0; j < 4; ++j)
            cost += (masks >> j) & 1;
        auto p = Compact::select(caps, reflection, adjust, second, masks);
        if ((prior || p) != (cost <= 8) ||
            (p && (p->caps != caps || p->reflection != int(reflection) ||
                   p->detail != int(adjust) + 2 * int(second) || (masks & ~p->masks))))
            std::exit(11);
        before += prior;
        after += prior || p;
    }
    std::printf("49152 style requests checked, %d newly supported. Layer keys %d -> %d of 384, all fitting keys "
                "covered.\n",
                added, before, after);
}

template <typename Read> static void checkRegisterMap(Read read) {
    if (read() != Compact::FirstPS || read() != Compact::Count)
        std::exit(12);
    for (const auto &p : Compact::plans) {
        if (read() != p.caps || read() != p.reflection || read() != p.detail || read() != p.masks)
            std::exit(12);
        for (int slot : p.maskSlots)
            if (read() != slot)
                std::exit(12);
        for (int slot : p.detailSlots)
            if (read() != slot)
                std::exit(12);
    }
}

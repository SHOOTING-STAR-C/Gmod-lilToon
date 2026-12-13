#pragma once
#include <bitset>
static void checkMulti() {
    using namespace Compact;
    for (int plan = 0; plan < RegularCount + Count; ++plan)
        for (int layers = 1; layers < 16; ++layers)
            for (int flags = 0; flags < 4; ++flags)
                for (unsigned maps = 0; maps < 512; ++maps) {
                    const Plan *sparse = plan >= RegularCount ? &plans[plan - RegularCount] : nullptr;
                    int layout = sparse ? 4 : plan + 1;
                    bool opacity = flags & 1, glitter = flags & 2;
                    CharacterStyle::Binding style;
                    style.needed = true;
                    style.maps = maps;
                    bool ok = attachMulti(style, layout, sparse, layers, opacity, glitter);
                    std::bitset<16> available;
                    for (int i = 0; i < 4; ++i)
                        available[11 + i] = !(layers & (1 << i));
                    available[15] = !opacity;
                    available[9] = !glitter;
                    if (ok != (std::bitset<9>(maps).count() <= available.count()))
                        std::exit(31);
                    if (!ok) {
                        if (style.selected())
                            std::exit(32);
                        continue;
                    }
                    if (!style.selected() || style.index != MultiFirst + plan * 2 + glitter)
                        std::exit(33);
                    for (int i = 0; i < 9; ++i) {
                        int slot = style.slot(i);
                        if (bool(slot) != bool(maps & (1 << i)) || style.flag(i) != slot)
                            std::exit(34);
                        if (slot) {
                            if (slot > 15 || !available[slot])
                                std::exit(35);
                            available[slot] = false;
                        }
                    }
                }
    std::printf("Checked %d independent layer/opacity/glitter/style requests.\n",
                (RegularCount + Count) * 15 * 4 * 512);
    using namespace Packed;
    auto l = read<Lighting>(nullptr, "0.2|v2|minimum=0.3|maximum=2|tint=1,1.2,1");
    if (!l.extended || l.bias != .2f || l.tint[1] != 1.2f || l.mono.get(.45f) != .45f)
        std::exit(36);
    for (auto s : {"0.3|v2|minimum=2|maximum=1", "0.3|v1|mono=1", "0.3|v2|tint=1,1", "0.3|v2|mono=1|bad=1",
                   "0.3|v2|lift=2", "0.3|v2|mono=nan", "0.3|v2|mono=1|mono=0"}) {
        auto bad = read<Lighting>(nullptr, s);
        if (bad.valid || bad.extended || bad.bias != .3f || bad.mono.present)
            std::exit(37);
    }
    if (read<Shadow>(nullptr, "1|v2|border=0.6|blur3=0.2").border[0] != .6f ||
        read<Fiber>(nullptr, "-1|v2|shift=-0.2|width=0.5").shift[0] != -.2f ||
        read<Fiber>(nullptr, "1|v2|width=-0.5").valid)
        std::exit(38);
}

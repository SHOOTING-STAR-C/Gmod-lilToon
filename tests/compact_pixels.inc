// Exercise all sparse variants. Turn on one logical layer at a time and
// black out only its assigned mask. Missing mask slots must behave as white.
for (int i = 0; i < 2 * Compact::Count; ++i) {
    const auto &plan = Compact::plans[i / 2];
    CHECK(dev->SetPixelShader(compactPS[i].Get()));
    for (int s = 2; s <= 10; ++s)
        CHECK(dev->SetTexture(s, nullptr));
    for (int slot : plan.maskSlots)
        if (slot)
            texture(slot, 0xffffffff, 0xffffffff);
    if (plan.detail & 1)
        texture(plan.detailSlots[0], 0xffffffff, 0xffffffff);
    for (int j = 0; j < 4; ++j) {
        p[33] = {float(j == 0), float(j == 1), float(j == 2), float(j == 3)};
        int slot = plan.maskSlots[j];
        if (slot)
            texture(slot, 0xff000000, 0xff000000);
        const DWORD open[] = {0x8000ff00, 0x800000ff, 0x80ffff00, 0x80ff00ff};
        expect("compact mask route", slot ? 0x80ff0000 : open[j]);
        if (slot) {
            texture(slot, 0xffffffff, 0xffffffff);
            expect("compact white mask", open[j]);
        }
    }
    if (plan.detail & 2) {
        p[33] = {};
        p[79] = {0, 0, 1, 1};
        p[118].z = 1;
        texture(plan.detailSlots[2], 0xffff8080, 0xff8080ff);
        texture(plan.detailSlots[3], 0xffffffff, 0xffffffff);
        expect("compact tilted normal", 0x80000000);
        texture(plan.detailSlots[3], 0xff000000, 0xff000000);
        expect("compact zero normal strength", 0x80ff0000);
        p[79] = {};
        p[118].z = 0;
    }
    if (plan.detail & 1) {
        p[33] = {};
        p[79].x = 1;
        p[74] = {1.0f / 3, 1, 1, 1};
        expect("compact HSVG", 0x8000ff00);
        p[79].x = 0;
    }
}
p[33] = {1, 0, 0, 0};

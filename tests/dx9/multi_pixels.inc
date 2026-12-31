{
    V4 savedP[148];
    std::memcpy(savedP, p, sizeof(p));
    ComPtr<IDirect3DBaseTexture9> savedT[16];
    for (int j = 0; j < 16; ++j)
        CHECK(dev->GetTexture(j, &savedT[j]));
    p[132] = {1, 1, 1, 0};
    p[141] = p[33] = p[66] = p[117] = {};
    p[65] = {1, 1, 1, 1};
    p[118].z = p[75].w = 1;
    texture(0, 0x80ffffff, 0x80ffffff);
    texture(1, 0xffff8080, 0xffff8080);
    for (int i = 0; i < multiCount; ++i) {
        CHECK(dev->SetPixelShader(multiPS[i].Get()));
        // Verify that the mask and color are sampled independently. Rotate
        // through every available register, including the non-glitter path.
        const int colors[] = {9, 11, 12, 13, 14};
        int slot = colors[i % 5];
        if (slot == 9 && (i & 1))
            slot = 14;
        p[135] = {15, 0, 0, 0};
        p[136] = {float(slot), 0, 0, 0};
        texture(slot, 0xff0000ff, 0xff0000ff);
        texture(15, 0xffffffff, 0xffffffff);
        expect("routed shadow color", 0x800000ff);
        texture(15, 0xff000000, 0xff000000);
        expect("routed strength mask", 0x80ffffff);
    }
    // A real live layer plus five independently routed maps. Exercise the
    // native plan, keeping s11 for the paint and varying each shadow band.
    CharacterStyle::Binding active;
    active.needed = true;
    active.maps = 0x3b;
    if (!Compact::attachMulti(active, 4, nullptr, 1, false, false))
        std::exit(50);
    CHECK(dev->SetPixelShader(multiPS[active.index - Compact::MultiFirst].Get()));
    p[33].x = 1;
    texture(11, 0xffffffff, 0xffffffff);
    p[135] = {active.flag(0), active.flag(1), 0, 0};
    p[136] = {active.flag(3), active.flag(4), active.flag(5), 0};
    texture(active.slot(0), 0xffffffff, 0xffffffff);
    texture(active.slot(1), 0xff000000, 0xff000000);
    texture(active.slot(3), 0xffff0000, 0xffff0000);
    texture(active.slot(4), 0xff00ff00, 0xff00ff00);
    texture(active.slot(5), 0xff0000ff, 0xff0000ff);
    p[75].w = 0;
    p[133] = {1, 0, 1, 0};
    p[134] = {1, 0, 0, 0};
    p[67] = {.8f, .05f, .8f, .05f};
    p[118] = {.8f, .05f, 1, 0};
    expect("five maps: first shadow", 0x80ff0000);
    p[66] = {1, 1, 1, 1};
    expect("five maps: second shadow", 0x8000ff00);
    p[117] = {1, 1, 1, 1};
    expect("five maps: third shadow", 0x800000ff);
    texture(active.slot(1), 0xffffffff, 0xffffffff);
    expect("five maps: white AO", 0x80ffffff);
    // Keep glitter and alpha bound, loan only s12..14.
    CharacterStyle::Binding shared;
    shared.needed = true;
    shared.maps = 0x0b;
    if (!Compact::attachMulti(shared, 4, nullptr, 1, true, true))
        std::exit(51);
    CHECK(dev->SetPixelShader(multiPS[shared.index - Compact::MultiFirst].Get()));
    p[135] = {shared.flag(0), shared.flag(1), 0, 0};
    p[136] = {shared.flag(3), 0, 0, 0};
    p[66] = p[117] = {};
    texture(shared.slot(0), 0xffffffff, 0xffffffff);
    texture(shared.slot(1), 0xff000000, 0xff000000);
    texture(shared.slot(3), 0xff00ff00, 0xff00ff00);
    texture(9, 0xff000000, 0xff000000);
    texture(15, 0xff400000, 0xff400000);
    p[75].x = 2;
    expect("glitter slot reserved and live opacity", 0x2000ff00);
    std::memcpy(p, savedP, sizeof(p));
    for (int j = 0; j < 16; ++j)
        CHECK(dev->SetTexture(j, savedT[j].Get()));
}

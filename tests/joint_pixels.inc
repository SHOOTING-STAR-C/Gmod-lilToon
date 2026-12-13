{
    const auto old132 = p[132], old135 = p[135], old136 = p[136], old141 = p[141];
    p[132] = {1, 1, 1, 0};
    p[135] = {1, 0, 0, 0};
    p[136] = p[141] = {};
    p[118].z = 1;
    p[33] = {};
    for (int i = 0; i < Compact::Count; ++i) {
        CHECK(dev->SetPixelShader(jointPS[i].Get()));
        texture(9, 0xff000000, 0xff000000);
        expect("combined sampler cancels shadow", 0x80ff0000);
        p[75].w = 1;
        texture(1, 0xffff8080, 0xffff8080);
        expect("combined mask on tilted normal", 0x80ff0000);
        texture(9, 0xffffffff, 0xffffffff);
        expect("combined mask restores shadow", 0x80000000);
        p[75].w = 0;
    }
    p[132] = old132;
    p[135] = old135;
    p[136] = old136;
    p[141] = old141;
    p[33] = {1, 0, 0, 0};
    p[118].z = 0;
}

{
    V4 original[148];
    std::memcpy(original, p, sizeof(p));
    ComPtr<IDirect3DBaseTexture9> saved[4];
    for (int i = 0; i < 4; ++i)
        CHECK(dev->GetTexture(i + 2, &saved[i]));
    CHECK(dev->SetPixelShader(layerPS[4].Get()));
    p[32] = {0, 0, 1, 0};
    p[68] = p[93] = {1, 0, 0, 0};
    p[91] = p[92] = {1, 1, 1, 1};
    p[124] = p[126] = p[127] = {1, 1, 0, 0};
    texture(2, 0xffff0000, 0xffff0000);
    texture(3, 0xffffffff, 0);
    texture(4, 0xff0000ff, 0xff0000ff);
    texture(5, 0xffffffff, 0xffffffff);
    p[144] = {0, 0, 1, 1};
    expect("front cap", 0xffff0000);
    p[73] = {0, 0, .65f, 0};
    p[87] = {};
    p[112].x = .05f;
    expect("关闭受光的材质球在暗处保留颜色", 0xffff0000);
    p[68].z = 1;
    expect("材质球遵循光照下限", 0xff0d0000);
    p[68].z = .5f;
    expect("材质球混合部分受光", 0xff860000);
    p[68].z = 0;
    p[73] = original[73];
    p[87] = original[87];
    p[112] = original[112];
    p[147].z = .5f;
    expect("independent first MatCap mask", 0xffffffff);
    p[147].z = 0;
    std::swap(mesh[1], mesh[2]);
    expect("mask first cap on back", 0xffffffff);
    p[32].w = 1;
    expect("mask both caps on back", 0xffffffff);
    p[144].w = 0;
    expect("keep second cap on back", 0xff0000ff);
    std::swap(mesh[1], mesh[2]);
    std::memcpy(p, original, sizeof(p));
    for (int i = 0; i < 4; ++i)
        CHECK(dev->SetTexture(i + 2, saved[i].Get()));
}

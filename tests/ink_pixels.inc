{
    CHECK(dev->SetPixelShader(inkPS.Get()));
    p[136] = {1, 1, 0, 0};
    p[137] = {1, 0, 0, 0};
    p[138] = {0, 1, 1, 1};
    p[139] = {};
    p[140] = {};
    texture(1, 0xffff0000, 0xff0000ff);
    expect("packed outline neutral", 0xffff0000);
    p[136].z = .5f;
    expect("independent outline UV", 0xff0000ff);
    p[136].z = 0;
    p[137].z = .5f;
    expect("independent outline scroll", 0xff0000ff);
    p[137].z = 0;
    p[138].x = 1.f / 3;
    p[140].w = 1;
    expect("outline HSVG hue", 0xff00ff00);
    p[139] = {0, 0, 1, 1};
    p[140] = {0, 1, 0, 1};
    expect("outline lit color", 0xff0000ff);
    p[140].z = 1;
    expect("outline lit texture", 0xff000000);
    p[139] = {};
    p[140] = {};
    texture(1, 0xff4080ff, 0);
    CHECK(dev->SetPixelShader(outlinePS.Get()));
}

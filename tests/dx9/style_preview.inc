// Optional visual fixture. Render three identical UV spheres with real packed SM3 shaders.
// No game assets or application window. The viewport and lighting are fixed across columns.
constexpr int width = 1152, height = 384;
ComPtr<IDirect3DSurface9> sheet, pixels, depth;
CHECK(dev->CreateRenderTarget(width, height, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &sheet, nullptr));
CHECK(dev->CreateOffscreenPlainSurface(width, height, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &pixels, nullptr));
CHECK(dev->CreateDepthStencilSurface(width, height, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, FALSE, &depth, nullptr));
CHECK(dev->SetRenderTarget(0, sheet.Get()));
CHECK(dev->SetDepthStencilSurface(depth.Get()));
CHECK(dev->SetRenderState(D3DRS_ZENABLE, TRUE));
CHECK(dev->SetRenderState(D3DRS_ZWRITEENABLE, TRUE));
CHECK(dev->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL));
CHECK(dev->SetRenderState(D3DRS_SRGBWRITEENABLE, TRUE));
CHECK(dev->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xffe6e8ee, 1, 0));
std::vector<Vertex> sphere;
auto pointAt = [](int x, int y) {
    float u = x / 96.f, v = y / 64.f;
    float phi = (u - .5f) * 6.2831853f, theta = (v - .5f) * 3.14159265f;
    float nx = sinf(phi) * cosf(theta), ny = sinf(theta), nz = cosf(phi) * cosf(theta);
    Vertex a = {{nx, ny, nz, 1}};
    a.normal = {nx, ny, nz, 0};
    a.tangent = {cosf(phi), 0, -sinf(phi), 1};
    a.uv = {u, v, 0, 0};
    return a;
};
for (int j = 0; j < 64; ++j)
    for (int i = 0; i < 96; ++i) {
        Vertex a = pointAt(i, j), b = pointAt(i + 1, j), c = pointAt(i, j + 1), d = pointAt(i + 1, j + 1);
        sphere.insert(sphere.end(), {a, c, b, b, c, d});
    }
CharacterStyle::Binding combined;
combined.active[1] = combined.active[3] = true;
combined.choose(0, true, false, false, false, false);
if (!combined.profile)
    return 8;
for (auto &reg : p)
    reg = {};
v[8] = {.80f, 0, 0, 0};
v[9] = {0, .80f, 0, 0};
v[10] = {0, 0, -.4f, .5f};
v[234] = {.031f, 0, 0, 0};
p[132] = {1, 1, 1, 0};
p[133] = p[134] = {1, 0, 1, 0};
p[135] = {0, 1, 0, 0};
p[136] = {1, 0, 0, 0};
p[137] = {0, 0, 0, .64f};
p[139] = {1.2f, .84f, -.12f, 0};
p[140] = {.85f, 1.2f, .26f, 0};
p[141] = {1, .34f, 0, 0};
p[64] = {.23f, .35f, .59f, 1};
p[65] = {.67f, .58f, .85f, 0};
p[66] = {.33f, .28f, .62f, .82f};
p[67] = {.62f, .046f, .44f, .035f};
p[69] = {0, 0, 6, 0};
p[72] = {1, .98f, 0, 0};
p[86] = {-.53f, .75f, .39f, 0};
p[87] = {1, .98f, .96f, 0};
p[88] = {1, 0, 0, 0};
p[103] = {1, .86f, .82f, .67f};
p[105] = {0, .39f, 0, 0};
p[106] = {0, 0, 1, 0};
p[112] = {0, 1, 0, 0};
p[117] = {.054f, .05f, .19f, 1};
p[118] = {.28f, .04f, 1, 0};
p[120].z = .08f;
for (int j = 0; j < 16; ++j)
    CHECK(dev->SetTexture(j, nullptr));
texture(0, 0xffffffff, 0xffffffff);
texture(6, 0xffffffff, 0xffffffff);
texture(7, 0xffffffff, 0xffffffff);
texture(combined.profile->slots[3], 0x807473d8, 0x807473d8);
ComPtr<IDirect3DTexture9> borderTex;
CHECK(dev->CreateTexture(128, 128, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &borderTex, nullptr));
D3DLOCKED_RECT area;
CHECK(borderTex->LockRect(0, &area, nullptr, 0));
for (int y = 0; y < 128; ++y)
    for (int x = 0; x < 128; ++x) {
        float u = x / 128.f, v = y / 128.f;
        float wave = sinf((u + .07f * sinf(10 * v)) * 25.f);
        DWORD red = DWORD(244 + 11 * wave), green = DWORD(232 + 23 * wave);
        auto row = reinterpret_cast<DWORD *>(static_cast<char *>(area.pBits) + y * area.Pitch);
        row[x] = 0xff0000ff | (red << 16) | (green << 8);
    }
CHECK(borderTex->UnlockRect(0));
int s = combined.profile->slots[1];
CHECK(dev->SetTexture(s, borderTex.Get()));
CHECK(dev->SetSamplerState(s, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR));
CHECK(dev->SetSamplerState(s, D3DSAMP_MINFILTER, D3DTEXF_LINEAR));
CHECK(dev->BeginScene());
for (int column = 0; column < 3; ++column) {
    D3DVIEWPORT9 viewport = {DWORD(column * height), 0, height, height, 0, 1};
    CHECK(dev->SetViewport(&viewport));
    p[138].x = p[105].z = column > 0 ? 1.f : 0.f;
    CHECK(dev->SetVertexShader(vs.Get()));
    CHECK(dev->SetPixelShader(styles[combined.index - CharacterStyle::FirstPS].Get()));
    CHECK(dev->SetVertexShaderConstantF(0, &v[0].x, 236));
    CHECK(dev->SetPixelShaderConstantF(0, &p[0].x, 148));
    CHECK(dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, UINT(sphere.size() / 3), sphere.data(), sizeof(Vertex)));
    if (column == 2) {
        texture(1, 0xffffffff, 0xffffffff);
        texture(2, 0xffffffff, 0xffffffff);
        V4 ink[4] = {{.018f, .012f, .055f, 1}, {0, 0, 0, 1}, {0, 1, 0, 0}, {1, 1, 0, 0}};
        CHECK(dev->SetVertexShader(outlineVS.Get()));
        CHECK(dev->SetPixelShader(outlinePS.Get()));
        CHECK(dev->SetPixelShaderConstantF(16, &ink[0].x, 4));
        CHECK(dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, UINT(sphere.size() / 3), sphere.data(), sizeof(Vertex)));
    }
}
CHECK(dev->EndScene());
CHECK(dev->GetRenderTargetData(sheet.Get(), pixels.Get()));
D3DLOCKED_RECT frame;
CHECK(pixels->LockRect(&frame, nullptr, D3DLOCK_READONLY));
std::ofstream raw("style.bgra", std::ios::binary);
for (int y = 0; y < height; ++y)
    raw.write(static_cast<char *>(frame.pBits) + y * frame.Pitch, width * 4);
CHECK(pixels->UnlockRect());
if (!raw)
    return 9;

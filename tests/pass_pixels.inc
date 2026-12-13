{
    V4 original[148];
    std::memcpy(original, p, sizeof(p));
    struct Constants {
        V4 *ps;
        void SetPixelShaderConstant(int reg, const float *src, int rows) {
            if (reg < 32 || reg + rows > 148)
                std::exit(62);
            std::memcpy(ps + reg, src, rows * sizeof(V4));
        }
    } api{p};
    const float matrix[] = {1, 0, 0, 0, 0, 1, 0, 0};
    const float st[] = {0.5f, 1, 0, 0}, rotation[] = {1, 0, 0, 0};
    auto face = Packed::read<Packed::Faces>(nullptr, "1|v2|shift=1|cull=0");
    SurfacePass pass{&face, nullptr, nullptr, false, false, false, .5f};
    auto upload = [&](bool first = false) { pass.upload(&api, st, rotation, matrix, first, false); };
    if (!pass.detail() || pass.cull(false) != 0)
        std::exit(52);
    upload();
    expect("back shift leaves front unchanged", 0x80ff0000);
    std::swap(mesh[1], mesh[2]);
    expect("shift U before main ST", 0x800000ff);
    face = Packed::read<Packed::Faces>(nullptr, "0|v2|back=0,1,0,0.5|cull=1");
    upload();
    expect("back light tint preserves alpha", 0x80808000);
    std::swap(mesh[1], mesh[2]);
    expect("cull front", 0x12345678);
    face = Packed::read<Packed::Faces>(nullptr, "0|v2|smooth=1|cut=0.501960784");
    pass.cutout = true;
    upload();
    expect("derivative cutout at threshold", 0x80ff0000);
    face = Packed::read<Packed::Faces>(nullptr, "0|v2|dither=1");
    upload();
    expect("dither Bayer row one", 0xffff0000);
    int covered = 0;
    D3DLOCKED_RECT all;
    CHECK(readback->LockRect(&all, nullptr, D3DLOCK_READONLY));
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            auto value = reinterpret_cast<const DWORD *>(static_cast<const char *>(all.pBits) + y * all.Pitch)[x];
            covered += bool(value >> 24);
        }
    CHECK(readback->UnlockRect());
    if (covered != 8)
        std::exit(53);
    face = Packed::read<Packed::Faces>(nullptr, "0|v2|dither=1|row1=12,15,14,6");
    upload();
    expect("custom dither threshold", 0x00ff0000);
    face = Packed::read<Packed::Faces>(nullptr, "0|v2|cut=0.6");
    pass.cutout = false;
    pass.transparent = true;
    upload();
    expect("transparent cutoff without alpha test", 0x12345678);
    auto pre = Packed::read<Packed::Prepass>(nullptr, "0.3|v2|color=0.5,1,0,0.5|output=2");
    pass.pre = &pre;
    upload(true);
    expect("flat prepass retains cutout", 0x12345678);
    pre = Packed::read<Packed::Prepass>(nullptr, "0.2|v2|color=0.5,1,0,0.5|output=2");
    upload(true);
    expect("flat prepass output", 0x8080ff00);
    pre = Packed::read<Packed::Prepass>(nullptr, "0.2|v2|color=0.5,1,0,0.5|output=1");
    upload(true);
    expect("textured prepass output", 0x40800000);
    pass.pre = nullptr;
    pass.face = nullptr;
    upload();
    expect("no leaked state after prepass", 0x80ff0000);
    std::memcpy(p, original, sizeof(p));
}

// Offscreen SM3 regression test. No model, game window or installed addon required.
#include <windows.h>
#include <d3d9.h>
#include <wrl/client.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>
#include <string>
#include <cstring>
#include "../src/native/layer_layout.h"
#include "../src/native/compact_layout.h"
#include "../src/native/outline_options.h"
#include "../src/native/surface_pass.h"
#include "pass_state.h"
#include "allocator_checks.h"
#include "../src/native/layer_math.h"

using Microsoft::WRL::ComPtr;
#define CHECK(call) check((call), #call, __LINE__)

static void check(HRESULT hr, const char *call, int line) {
    if (FAILED(hr)) {
        std::fprintf(stderr, "D3D9 error %08lx at line %d: %s\n", hr, line, call);
        std::exit(1);
    }
}

static std::vector<DWORD> program(const char *path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    auto bytes = file.tellg();
    if (bytes <= 0 || bytes % 4)
        std::exit(2);
    std::vector<DWORD> data(bytes / 4);
    file.seekg(0);
    if (!file.read(reinterpret_cast<char *>(data.data()), bytes))
        std::exit(2);
    return data;
}

struct V4 {
    float x, y, z, w;
};
struct Vertex {
    V4 position;
    V4 normal = {0, 0, 1, 0}, tangent = {1, 0, 0, 1}, uv = {0.25f, 0.25f, 0, 0};
    V4 flex = {}, flexNormal = {};
};

static void checkLayerControls() {
    // Combinations with >2 resource groups must be rejected instead of aliasing a live sampler.
    for (int bits = 0; bits < 16; ++bits) {
        bool caps = bits & 1, reflection = bits & 2, masks = bits & 4, detail = bits & 8;
        int layout = LayerLayout::select(caps, reflection, masks, detail);
        bool fits = int(caps) + int(reflection) + int(masks) + int(detail) <= 2;
        if (bool(layout) != fits)
            std::exit(3);
        if (!layout)
            continue;
        const int *m = LayerLayout::maskSlots(layout), *d = LayerLayout::detailSlots(layout);
        if ((masks && !m) || (detail && !d) || (m && m == d) ||
            (caps && (m == LayerLayout::A || d == LayerLayout::A)) ||
            (reflection && (m == LayerLayout::B || d == LayerLayout::B)))
            std::exit(3);
    }
    float blink[4] = {1, 0, 3.14159265f, 0};
    if (std::abs(LayerMath::blink(blink, 0) - 0.5f) > 1e-5f || LayerMath::blink(blink, .5f) < .9999f ||
        LayerMath::blink(blink, 1.5f) > .0001f)
        std::exit(4);
    blink[0] = .75f;
    blink[1] = 1;
    if (LayerMath::blink(blink, .25f) != 1 || LayerMath::blink(blink, 1.25f) != .25f)
        std::exit(4);
    float scroll[4] = {-0.25f, 1.25f, 0, 1.57079633f}, row[4];
    LayerMath::motion(row, scroll, 0, 1, false);
    if (std::abs(row[0]) > 1e-5f || row[1] < .9999f || row[2] != .75f || row[3] != .25f)
        std::exit(5);
    LayerMath::motion(row, scroll, 0, 1, true);
    if (row[2] != -.25f || row[3] != 1.25f)
        std::exit(5);
    std::puts("Native layer layout, blink and UV checks passed");
}

int main(int argc, char **argv) {
    StateChecks::check();
    bool pixel = argc > 1 && std::string(argv[argc-1]) == "--pixel";
    bool optIn = !(argc >= 2 && std::string(argv[1]) == "--legacy");
    std::printf("Testing %s surface programs.\n", optIn ? "P1" : "legacy");
    checkLayerControls();
    checkAllocators();
    // The device requires a handle. No window is shown or presented.
    HWND hwnd = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 4, 4, nullptr, nullptr, nullptr, nullptr);
    if (!hwnd)
        return 2;
    ComPtr<IDirect3D9> api;
    api.Attach(Direct3DCreate9(D3D_SDK_VERSION));
    if (!api)
        return 2;
    D3DPRESENT_PARAMETERS pp = {};
    pp.hDeviceWindow = hwnd;
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferWidth = pp.BackBufferHeight = 4;
    ComPtr<IDirect3DDevice9> dev;
    CHECK(api->CreateDevice(0, D3DDEVTYPE_HAL, hwnd, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dev));
    // Ask the driver to validate every compiled combination, including full sampler pressure.
    std::ifstream all("programs.bin", std::ios::binary);
    auto readUint = [&]() {
        DWORD value = 0;
        if (!all.read(reinterpret_cast<char *>(&value), sizeof(value)))
            std::exit(2);
        return value;
    };
    constexpr int multiCount = 2 * (Compact::Count + Compact::RegularCount);
    ComPtr<IDirect3DPixelShader9> multiPS[multiCount];
    ComPtr<IDirect3DPixelShader9> jointPS[Compact::Count], inkPS;
    ComPtr<IDirect3DPixelShader9> compactPS[2 * Compact::Count];
    ComPtr<IDirect3DPixelShader9> layerPS[7], outlinePS;
    ComPtr<IDirect3DVertexShader9> outlineVS;
    ComPtr<IDirect3DPixelShader9> styles[Compact::FirstPS - CharacterStyle::FirstPS];
    for (int stage = 0; stage < 2; ++stage) {
        DWORD count = readUint();
        if (stage && count != Compact::CoverageFirst + Compact::CoverageOffset)
            return 54;
        for (DWORD fileIndex = 0; fileIndex < count; ++fileIndex) {
            DWORD i = fileIndex;
            DWORD size = readUint();
            if (!size || size > 131072 || size % 4)
                return 2;
            std::vector<DWORD> shader(size / 4);
            if (!all.read(reinterpret_cast<char *>(shader.data()), size))
                return 2;
            if (stage == 0) {
                ComPtr<IDirect3DVertexShader9> vertex;
                CHECK(dev->CreateVertexShader(shader.data(), &vertex));
                if (i == CharacterStyle::OutlineVS)
                    outlineVS = vertex;
            } else {
                ComPtr<IDirect3DPixelShader9> pixel;
                CHECK(dev->CreatePixelShader(shader.data(), &pixel));
                if (i >= Compact::CoverageFirst) {
                    if (!optIn)
                        continue;
                    i -= Compact::CoverageOffset;
                }
                if (i == CharacterStyle::OutlinePS)
                    outlinePS = pixel;
                if (i >= Compact::MultiFirst) {
                    if (i >= Compact::MultiFirst + multiCount)
                        return 2;
                    multiPS[i - Compact::MultiFirst] = pixel;
                } else if (i == Compact::OutlineExtended)
                    inkPS = pixel;
                else if (i >= Compact::JointFirst) {
                    if (i >= Compact::OutlineExtended)
                        return 2;
                    jointPS[i - Compact::JointFirst] = pixel;
                } else if (i >= Compact::FirstPS) {
                    if (i >= Compact::FirstPS + 2 * Compact::Count)
                        return 2;
                    compactPS[i - Compact::FirstPS] = pixel;
                } else if (i >= CharacterStyle::FirstPS) {
                    if (i - CharacterStyle::FirstPS >= sizeof(styles) / sizeof(styles[0]))
                        return 6;
                    styles[i - CharacterStyle::FirstPS] = pixel;
                }
                for (int k = 1; k <= 6; ++k)
                    if (i == LayerLayout::program(k, false, false))
                        layerPS[k] = pixel;
            }
        }
        std::printf("D3D9 accepted %lu %s programs\n", count, stage ? "PS" : "VS");
    }
    checkRegisterMap(readUint);
    ComPtr<IDirect3DSurface9> target, readback;
    CHECK(dev->CreateRenderTarget(4, 4, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &target, nullptr));
    CHECK(dev->CreateOffscreenPlainSurface(4, 4, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &readback, nullptr));
    CHECK(dev->SetRenderTarget(0, target.Get()));
    CHECK(dev->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE));
    CHECK(dev->SetRenderState(D3DRS_ZENABLE, FALSE));
    const D3DVERTEXELEMENT9 decl[] = {{0, 0, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_POSITION, 0},
                                      {0, 16, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_NORMAL, 0},
                                      {0, 32, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_TANGENT, 0},
                                      {0, 48, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_TEXCOORD, 0},
                                      {0, 64, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_POSITION, 1},
                                      {0, 80, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_NORMAL, 1},
                                      D3DDECL_END()};
    ComPtr<IDirect3DVertexDeclaration9> layout;
    CHECK(dev->CreateVertexDeclaration(decl, &layout));
    CHECK(dev->SetVertexDeclaration(layout.Get()));
    ComPtr<IDirect3DVertexShader9> vs;
    ComPtr<IDirect3DPixelShader9> ps, normals;
    CHECK(dev->CreateVertexShader(program("main.vs").data(), &vs));
    CHECK(dev->CreatePixelShader(program(optIn ? "coverage.ps" : "main.ps").data(), &ps));
    CHECK(dev->CreatePixelShader(program(optIn ? "coverage_normal.ps" : "normal.ps").data(), &normals));
    CHECK(dev->SetVertexShader(vs.Get()));
    CHECK(dev->SetPixelShader(ps.Get()));

    auto texture = [&](int slot, DWORD left, DWORD right) {
        ComPtr<IDirect3DTexture9> tex;
        CHECK(dev->CreateTexture(2, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, nullptr));
        D3DLOCKED_RECT lock;
        CHECK(tex->LockRect(0, &lock, nullptr, 0));
        auto data = static_cast<DWORD *>(lock.pBits);
        data[0] = left;
        data[1] = right;
        CHECK(tex->UnlockRect(0));
        CHECK(dev->SetTexture(slot, tex.Get()));
    };
    V4 v[236] = {}, p[148] = {};
    v[0] = {0, 1, 2, 0.5f};
    v[8] = v[48] = v[58] = v[233] = {1, 0, 0, 0};
    v[9] = v[49] = v[59] = {0, 1, 0, 0};
    v[10] = v[60] = {0, 0, 1, 0};
    v[11] = {0, 0, 0, 1};
    v[232] = p[76] = p[77] = p[78] = {1, 1, 0, 0};
    p[64] = {1, 1, 1, 1};
    p[73] = p[75] = p[112] = {0, 1, 0, 0};
    p[74] = {0, 1, 1, 1};
    p[86] = {0, 0, 1, 0};
    p[88] = {1, 0, 0, 0};
    Vertex mesh[] = {{{-1, -1, 0, 1}}, {{-1, 3, 0, 1}}, {{3, -1, 0, 1}}};
    int count = 0;
    auto expect = [&](const char *name, DWORD expected) {
        CHECK(dev->SetVertexShaderConstantF(0, &v[0].x, 236));
        CHECK(dev->SetPixelShaderConstantF(0, &p[0].x, 148));
        CHECK(dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0x12345678, 1, 0));
        CHECK(dev->BeginScene());
        CHECK(dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, mesh, sizeof(Vertex)));
        CHECK(dev->EndScene());
        CHECK(dev->GetRenderTargetData(target.Get(), readback.Get()));
        D3DLOCKED_RECT lock;
        CHECK(readback->LockRect(&lock, nullptr, D3DLOCK_READONLY));
        DWORD got = reinterpret_cast<DWORD *>(static_cast<char *>(lock.pBits) + lock.Pitch)[1];
        CHECK(readback->UnlockRect());
        for (int i = 0; i < 32; i += 8) {
            if (std::abs(int((expected >> i) & 255) - int((got >> i) & 255)) > 2) {
                std::fprintf(stderr, "%s: expected %08lx got %08lx\n", name, expected, got);
                std::exit(1);
            }
        }
        ++count;
    };
    texture(0, 0x80ff0000, 0x800000ff);
    texture(11, 0xffffffff, 0);
    texture(12, 0xff808080, 0xff808080);
    texture(13, 0xff400000, 0xffff0000);
    expect("identity", 0x80ff0000);
    if (optIn)
#include "pass_pixels.inc"
        p[64] = {0.5f, 1, 1, 0.5f};
    expect("linear tint and alpha", 0x40800000);
    p[64] = {1, 1, 1, 1};
    p[74].x = 1.0f / 3;
    p[79].x = 1;
    expect("hue", 0x8000ff00);
    if (optIn) {
        p[128].z = .5f;
        expect("independent adjustment mask ST", 0x80ff0000);
        p[128] = {};
    }
    v[232].z = 0.5f;
    expect("adjust mask and main offset", 0x800000ff);
    v[232].z = 0;
    v[233] = {0, 1, 0, 0};
    expect("centered rotation", 0x800000ff);
    v[233] = {1, 0, 0.5f, 0};
    expect("scroll", 0x800000ff);
    v[233].z = 0;
    p[74] = {0, 0, 0.5f, 1};
    expect("desaturate and reduce value", 0x80808080);
    texture(0, 0x80800000, 0x800000ff);
    p[74] = {0, 1, 1, 2};
    expect("gamma", 0x80400000);
    texture(0, 0x80ff0000, 0x800000ff);
    p[79] = {0, 1, 0, 0};
    expect("gradation decode", 0x80373737);
    p[79] = {};
    p[75].x = 1;
    expect("replace", 0x40ff0000);
    p[75].x = 2;
    expect("multiply", 0x20ff0000);
    p[75].x = 3;
    expect("add", 0xc0ff0000);
    p[75].x = 4;
    expect("subtract", 0x40ff0000);
    p[75] = {1, -1, 1, 0};
    expect("mask inversion", 0xbfff0000);
    p[76].z = 0.5f;
    expect("independent mask offset", 0x00ff0000);
    p[75] = {};
    CHECK(dev->SetPixelShader(normals.Get()));
    texture(1, 0xff8080ff, 0xffff8080);
    texture(14, 0xffff8080, 0xff8080ff);
    texture(15, 0xffffffff, 0);
    p[67] = {0.8f, 0.05f, 0, 0};
    p[72] = {1, 1, 0, 0};
    p[118].z = 1;
    p[75].w = 1;
    expect("flat first normal", 0x80ff0000);
    p[77].z = 0.5f;
    expect("first normal offset", 0x80000000);
    p[77].z = 0;
    p[79] = {0, 0, 1, 1};
    expect("double normal", 0x80000000);
    p[75].w = 0;
    expect("second normal alone", 0x80000000);
    p[78].z = 0.5f;
    expect("second normal offset", 0x80ff0000);
    p[78].z = 0;
    v[232].z = 0.5f;
    texture(14, 0xfff080c0, 0xff8080ff);
    expect("strength mask on main UV", 0x800000ff);
    if (optIn) {
        texture(14, 0xffff8090, 0xff8080ff);
        p[129].z = -.5f;
        expect("independent second normal scale mask", 0x80000000);
        p[129] = {};
    }
    texture(15, 0xffffffff, 0xffffffff);
    texture(14, 0xffff8080, 0xff8080ff);
    expect("second normal follows mesh UV0", 0x80000000);
    p[125].w = 1;
    texture(14, 0x80ff80ff, 0xffff80ff);
    expect("DXT5nm flat", 0x800000ff);
    texture(14, 0xffff80ff, 0x80ff80ff);
    expect("DXT5nm tangent", 0x80000000);
    // Use the exact layered bytecode and native sampler allocator, no model fixture.
    v[232].z = 0;
    p[75] = {0, 1, 0, 0};
    p[76] = {1, 1, 0, 0};
    p[79] = {};
    p[125] = {};
    p[118].z = 0;
    p[33] = {1, 0, 0, 0};
    p[34] = p[39] = p[44] = p[50] = {1, 1, 1, 1};
    p[35] = p[40] = p[45] = p[48] = p[51] = p[54] = {1, 1, 0, 0};
    p[36] = p[41] = p[46] = p[49] = p[52] = p[55] = {1, 0, 0, 0};
    p[37] = p[42] = {0, 1, 0, 0};
    p[47] = p[53] = {1, 1, 0, 0};
    texture(11, 0xff00ff00, 0xff0000ff);
    texture(12, 0xff0000ff, 0xff00ff00);
    texture(13, 0xff00ff00, 0xff0000ff);
    texture(14, 0xff0000ff, 0xff00ff00);
    texture(15, 0xff800000, 0xff000000);
#include "compact_pixels.inc"
#include "joint_pixels.inc"
#include "multi_pixels.inc"
    for (int k = 6; k >= 1; --k) {
        CHECK(dev->SetPixelShader(layerPS[k].Get()));
        const int *mask = LayerLayout::maskSlots(k);
        const int *extra = LayerLayout::detailSlots(k);
        for (int j = 2; j <= 10; ++j)
            CHECK(dev->SetTexture(j, nullptr));
        if (mask) {
            for (int j = 0; j < 4; ++j)
                texture(mask[j], 0xffffffff, 0xffffffff);
            texture(mask[0], 0xff800000, 0xff000000);
        }
        expect("layout with main 2", mask ? 0x807f8000 : 0x8000ff00);
        if (optIn && mask) {
            p[130].z = .5f;
            expect("independent layer mask", 0x80ff0000);
            p[130] = {};
        }
        if (extra) {
            texture(extra[0], 0xffffffff, 0xffffffff);
            p[79].x = 1;
            p[74] = {1.0f / 3, 1, 1, 1};
            expect("remapped HSVG mask", 0x8000ff00);
            p[79].x = 0;
        }
    }
    texture(2, 0xffffffff, 0xffffffff);
    p[33].y = 1;
    p[39].w = 0.5f;
    expect("main 3 after main 2", 0x80008080);
    p[33].y = 0;
    p[37].x = 1;
    expect("paint add", 0x80ffff00);
    p[37].x = 2;
    expect("paint screen", 0x80ffff00);
    p[37].x = 3;
    expect("paint multiply", 0x80000000);
    texture(0, 0x80800000, 0x800000ff);
    texture(11, 0xff800000, 0xff0000ff);
    expect("overlap multiply", 0x80400000);
    p[37].x = 2;
    expect("overlap screen", 0x80c00000);
    p[37].x = 1;
    expect("overlap add", 0x80ff0000);
    p[37].x = 0;
    texture(0, 0x80ff0000, 0x800000ff);
    texture(11, 0xffb0f040, 0xff0000ff);
    p[38].y = 1;
    expect("MSDF inside", 0x80ffffff);
    texture(11, 0xff00ff00, 0xff0000ff);
    expect("MSDF outside", 0x80ff0000);
    p[38] = {0, 0, 1, 0};
    expect("copy right half", 0x800000ff);
    p[38].w = 1;
    expect("flip copy", 0x8000ff00);
    p[38] = {};
    p[35].z = 0.5f;
    expect("secondary ST", 0x800000ff);
    p[35].z = 1;
    p[38].x = 1;
    expect("decal clipping", 0x80ff0000);
    p[35].z = 0;
    p[38] = {};
    p[34].w = 0.25f;
    p[37].z = 1;
    expect("opaque ignores layer alpha mode", 0x80bf4000);
    p[32].y = 1;
    expect("cutout takes layer alpha", 0x4000ff00);
    p[75].x = 2;
    expect("alpha mask follows layers", 0x2000ff00);
    p[75].x = 0;
    p[32].y = 0;
    p[37].z = 0;
    p[34].w = 1;
    p[73].y = 0;
    p[87] = {0.25f, 0.25f, 0.25f, 1};
    expect("lit contribution", 0x80004000);
    p[37].y = 0;
    expect("unlit contribution", 0x8000ff00);
    p[37].y = 0.5f;
    expect("split light response", 0x80108f00);
    // 与原版一致，先合并灯光，再逐通道限幅。旧绑定数值不改变新版亮度。
    p[33] = {};
    p[73] = {0, 0, .65f, 0};
    p[112].x = .05f;
    p[87] = {};
    expect("全黑保留材质下限", 0x800d0000);
    p[33].x = 1;
    p[37].y = 0;
    expect("不受光图层在暗处保留颜色", 0x8000ff00);
    p[33] = {};
    p[73].z = 0;
    p[87] = {.025f, .025f, .025f, 1};
    expect("弱光保持下限", 0x800d0000);
    p[87] = {.05f, .05f, .05f, 1};
    expect("下限处连续", 0x800d0000);
    p[87] = {.25f, .25f, .25f, 1};
    expect("中间亮度不做增益", 0x80400000);
    p[87] = {3, .25f, 0, 1};
    p[73].x = 1;
    expect("逐通道限幅后单色化", 0x806f0000);
    p[73].y = .5f;
    expect("单色化后混合不受光比例", 0x80b70000);
    p[73] = {};
    p[112].y = .6f;
    expect("强光受材质上限约束", 0x80990000);
    p[112].y = 1;
    p[87] = {.01f, .01f, .01f, 1};
    v[217] = {0, 0, -1, 0};
    v[218] = {.09f, .09f, .09f, 0};
    if (pixel) {
        // 与运行时一致，第一盏平行补光的聚光指数为 0。负数表示禁用。
        p[87].w = 0;
        p[61] = {1, 0, 0, 0};
        p[90].z = p[90].w = -1;
    } else {
        v[50].x = 1;
        v[219] = {1, 0, 0, 0};
    }
    expect("背向补光并入主光再限幅", 0x801a0000);
    v[218] = {0, .24f, 0, 0};
    p[73].x = 1;
    expect("彩色补光参与单色化", 0x801e0000);
    p[73].y = .5f;
    expect("补光遵循部分不受光设置", 0x808e0000);
    p[73] = {};
    v[218] = {.09f, .09f, .09f, 0};
    v[217] = {-.5f, .5f, 1, 1};
    if (pixel) {
        p[61] = {0, 0, 1, 1.1f};
        expect("逐像素补光覆盖三角形内部", 0x801a0000);
        p[61].w = .9f;
        expect("超出补光范围", 0x800d0000);
        p[61].w = 0;
        p[87].w = 2;
        v[219].z = 10;
        v[218].w = -9;
        expect("聚光灯轴心", 0x801a0000);
        v[219].z = -10;
        expect("聚光锥外", 0x800d0000);
        v[217] = v[218] = v[219] = {};
        p[62] = p[63] = {1, 0, 0, 0};
        v[220] = v[223] = {0, 0, 1, 0};
        v[221] = v[224] = {.045f, .045f, .045f, 0};
        p[90].z = p[90].w = 0;
        expect("第二和第三盏补光", 0x801a0000);
        p[90].z = p[90].w = -1;
        expect("忽略已禁用补光", 0x800d0000);
        v[220] = v[221] = v[223] = v[224] = {};
    } else {
        v[219] = {0, 0, 1, 1.1f};
        expect("顶点补光只采样三角形顶点", 0x800d0000);
        v[50] = v[217] = v[218] = v[219] = {};
    }
    p[87] = {};
    p[33].z = 1;
    expect("自发光与暗处底色相加", 0x800dff00);
    p[112].x = 0;
    expect("明确指定零下限时保留自发光", 0x8000ff00);
    p[73].y = 1;
    expect("unlit surface remains visible", 0x80ffff00);
    p[87] = {.25f, .25f, .25f, 1};
    p[73].z = 0;
    p[112].x = 0;
    p[73].y = 1;
    p[33] = {0, 0, 1, 0};
    expect("emission add", 0x80ffff00);
    p[33].w = 1;
    expect("two emissions", 0x80ffffff);
    p[33].w = 0;
    p[32].x = 1;
    expect("transparent emission", 0x80ff8000);
    p[32].x = 0;
    texture(4, 0x80808080, 0);
    expect("RGBA emission mask", 0x80ff4000);
    texture(4, 0xffffffff, 0xffffffff);
    p[47].w = 1;
    expect("emission times albedo", 0x80ff0000);
    p[47].w = 0;
    p[47].z = 1;
    expect("fluorescence in full light", 0x80ff0000);
    p[47].z = 0;
    p[46].z = 0.5f;
    expect("scroll emission", 0x80ff00ff);
    p[46].z = 0;
    p[33] = {0, 0, 1, 0};
    texture(4, 0xff000000, 0xffffffff);
    p[49].z = .5f;
    expect("emission mask scroll", 0x80ffff00);
    p[49].z = 0;
    expect("emission mask black", 0x80ff0000);
    texture(4, 0xffffffff, 0xffffffff);
    p[33] = {1, 1, 1, 1};
    p[37].y = 1;
    p[47].y = 0.25f;
    p[53].y = 0.25f;
    expect("all four extra layers", 0x8000bfbf);
    // Verify the compiled profiles against the allocation used by the DLL.
    for (auto &reg : p)
        reg = {};
    for (int slot = 0; slot < 16; ++slot)
        CHECK(dev->SetTexture(slot, nullptr));
    texture(0, 0xffffffff, 0xffffffff);
    p[132] = p[64] = {1, 1, 1, 1};
    p[132].w = 0;
    p[133] = p[134] = {1, 0, 1, 0};
    p[65] = {.25f, .25f, .25f, 0};
    p[66] = p[117] = {1, 1, 1, 0};
    p[67] = {.6f, .1f, .6f, .1f};
    p[118] = {.6f, .1f, 1, 0};
    p[72] = p[73] = p[112] = {0, 1, 0, 0};
    p[86] = {0, 0, -1, 0};
    p[87] = {1, 1, 1, 0};
    p[88] = {1, 0, 0, 0};
    p[76] = p[77] = p[78] = {1, 1, 0, 0};
    // The nine-map hair case uses the glitter sampler only when glitter is disabled.
    CharacterStyle::Binding full, blocked;
    for (int j = 0; j < 9; ++j)
        full.active[j] = blocked.active[j] = true;
    full.choose(0, true, false, false, false, false);
    blocked.choose(0, true, false, false, false, true);
    if (!full.profile || full.profile->slots[8] != 9 || blocked.profile)
        return 8;
    CharacterStyle::Binding layeredHair;
    layeredHair.active[0] = layeredHair.active[6] = layeredHair.active[7] = layeredHair.active[8] = true;
    layeredHair.choose(0, true, false, true, false, true);
    if (!layeredHair.profile || layeredHair.profile->layout != 4)
        return 8;

    // Draw every new compiled PS at least once, including the maximum sampler layout.
    // The check color is independent of the effect configuration when optional maps are off.
    p[86] = {0, 0, 1, 0};
    p[118].z = 0;
    p[108] = {32, 32, .1f, 2};
    p[111] = {1, 0, 0, 0};
    p[70] = {1, 0, 0, 0};
    p[71] = {0, 1, 0, 0};
    p[69] = {0, 0, 5, 0};
    if (optIn)
#include "cap_pixels.inc"
        for (auto &stylePS : styles) {
            if (!stylePS)
                continue;
            CHECK(dev->SetPixelShader(stylePS.Get()));
            expect("style layout baseline", 0xffffffff);
        }
    p[118].z = 1;
    p[86] = {0, 0, -1, 0};
    // Dense layouts may borrow s9 only with glitter disabled.
    CharacterStyle::Binding dense;
    dense.active[0] = true;
    dense.choose(2, true, true, false, false, false);
    if (!dense.profile || dense.profile->slots[0] != 9)
        return 9;
    CHECK(dev->SetPixelShader(styles[dense.index - CharacterStyle::FirstPS].Get()));
    p[135].x = 1;
    texture(9, 0xff000000, 0xff000000);
    expect("borrowed s9 shadow mask", 0xffffffff);
    texture(9, 0xffffffff, 0xffffffff);
    expect("borrowed s9 full shadow", 0xff404040);
    p[135].x = 0;
    dense.choose(2, true, true, false, false, true);
    if (dense.profile)
        return 9;
    CharacterStyle::Binding shade;
    for (int j = 0; j < 6; ++j)
        shade.active[j] = true;
    shade.choose(0, false, false, false, false, false);
    if (!shade.profile)
        return 6;
    CHECK(dev->SetPixelShader(styles[shade.index - CharacterStyle::FirstPS].Get()));
    const int *slots = shade.profile->slots;
    expect("shadow tint fallback", 0xff404040);
    texture(slots[0], 0xff800000, 0xff800000);
    p[135].x = 1;
    expect("shadow strength red", 0xff9f9f9f);
    p[135].x = 0;
    p[65] = {1, 1, 1, 0};
    texture(slots[3], 0x80ff0000, 0);
    p[136].x = 1;
    expect("first shadow texture alpha", 0xffff7f7f);
    texture(slots[4], 0xff00ff00, 0);
    p[136].y = p[66].w = 1;
    expect("second shadow texture", 0xff00ff00);
    texture(slots[5], 0xff0000ff, 0);
    p[136].z = p[117].w = 1;
    expect("third shadow texture", 0xff0000ff);
    p[86].z = 1;
    expect("lit surface", 0xffffffff);
    p[135].y = 1;
    texture(slots[1], 0xff00ffff, 0);
    expect("border red", 0xffff7f7f);
    texture(slots[1], 0xff0000ff, 0);
    expect("border green", 0xff00ff00);
    texture(slots[1], 0xff000000, 0);
    expect("border blue", 0xff0000ff);
    p[133].y = 1;
    expect("AO bias", 0xffffffff);
    p[133].y = 0;
    p[132].w = 1;
    texture(slots[1], 0xff80ffff, 0);
    expect("post AO", 0xffffbfbf);
    p[132].w = 0;
    expect("pre AO", 0xffff7f7f);
    p[135] = {0, 0, 1, 0};
    p[86] = {1, 0, 0, 0};
    p[67] = {.55f, .4f, .1f, .1f};
    p[118].x = .1f;
    texture(slots[2], 0xff00ffff, 0);
    expect("blur mask red", 0xffff7f7f);
    p[135].z = 0;
    expect("soft border", 0xffffafaf);

    CharacterStyle::Binding hair;
    hair.active[6] = hair.active[7] = hair.active[8] = true;
    hair.choose(0, true, false, false, false, false);
    if (!hair.profile)
        return 7;
    CHECK(dev->SetPixelShader(styles[hair.index - CharacterStyle::FirstPS].Get()));
    const int *fiber = hair.profile->slots;
    for (int j = 1; j < 16; ++j)
        CHECK(dev->SetTexture(j, nullptr));
    texture(6, 0xffffffff, 0xffffffff);
    texture(7, 0xffffffff, 0xffffffff);
    p[136] = {0, 0, 0, 1};
    p[64] = {0, 0, 0, 1};
    p[69] = {-.5f, .5f, 2, 0};
    p[86] = {0, 0, 1, 0};
    p[103] = {1, 1, 1, 1};
    p[105] = {0, 0, 1, 0};
    p[106] = {0, 0, 1, 0};
    p[120].z = 1;
    p[137] = {0, 0, 0, .2f};
    p[138] = {1, 0, 0, 0};
    p[139] = p[140] = {1, 1, 0, 0};
    p[141] = {1, 0, 0, 0};
    expect("GGX tangent lobe", 0xff424242);
    p[105].y = .2f;
    expect("smoothness controls GGX", 0xffa2a2a2);
    p[105].y = 0;
    p[141].y = 1;
    expect("GGX two lobes", 0xff858585);
    p[140].x = 2;
    expect("independent width", 0xff646464);
    p[141].y = 0;
    texture(fiber[7], 0xff000000, 0);
    p[137].y = 1;
    expect("zero anisotropy scale mask", 0xff404040);
    p[137].y = 0;
    p[139].w = 2;
    p[137].z = 1;
    texture(fiber[8], 0xff808080, 0);
    expect("centered shift noise", 0xff424242);
    texture(fiber[8], 0xffffffff, 0);
    expect("shifted lobe", 0xff0f0f0f);
    p[139].w = 0;
    p[137].w = .5f;
    p[86] = {.8f, 0, .6f, 0};
    auto referenceHighlight = [](float amount) {
        float rough = (1.2f - std::abs(amount)) * (1.2f - std::abs(amount));
        float wt = rough * (1 + amount), wb = rough * (1 - amount);
        float d = .2f / (wt * wt) + .8f;
        float lambda = .6f + std::sqrt(.64f * wt * wt + .36f);
        int level = int(std::round(255 * .6f * .5f / (lambda * wt * wb * d * d)));
        return 0xff000000u + level * 0x10101;
    };
    expect("off-axis tangent", referenceHighlight(.5f));
    p[137].w = -.5f;
    expect("off-axis bitangent", referenceHighlight(-.5f));
    p[137] = {1, 0, 0, .5f};
    texture(fiber[6], 0xff80ff80, 0);
    expect("flow map turns tangent", referenceHighlight(-.5f));

    // All sixteen sampler slots occupied, including both halves of a split cube.
    CHECK(dev->SetPixelShader(styles[full.index - CharacterStyle::FirstPS].Get()));
    const int *busy = full.profile->slots;
    ComPtr<IDirect3DCubeTexture9> darkCube;
    CHECK(dev->CreateCubeTexture(2, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &darkCube, nullptr));
    for (int side = 0; side < 6; ++side) {
        auto face = static_cast<D3DCUBEMAP_FACES>(side);
        D3DLOCKED_RECT pixels;
        CHECK(darkCube->LockRect(face, 0, &pixels, nullptr, 0));
        for (int y = 0; y < 2; ++y)
            std::memset(static_cast<char *>(pixels.pBits) + y * pixels.Pitch, 0, 8);
        CHECK(darkCube->UnlockRect(face, 0));
    }
    CHECK(dev->SetTexture(8, darkCube.Get()));
    CHECK(dev->SetTexture(10, darkCube.Get()));
    texture(1, 0xff8080ff, 0);
    texture(13, 0xff800000, 0);
    for (int j = 0; j < 9; ++j)
        texture(busy[j], 0xffffffff, 0);
    texture(busy[6], 0xff80ff80, 0);
    texture(busy[8], 0xff808080, 0);
    p[135] = {1, 1, 1, 0};
    p[136] = {1, 1, 1, 1};
    p[137] = {1, 1, 1, .5f};
    p[139].w = .08f;
    p[73].w = 2;
    p[120].w = 1;
    p[104] = {1, 1, 1, 1};
    p[75] = {1, 1, 0, 1};
    p[72].x = 0;
    p[118].z = 1;
    DWORD targetHighlight = referenceHighlight(-.5f) & 0x00ffffff;
    expect("16 active samplers with split HDR", 0x80000000 | targetHighlight);
    p[105].z = 0;
    p[64] = {1, 1, 1, 1};
    p[86] = {0, 0, -1, 0};
    texture(busy[5], 0xff0000ff, 0);
    expect("16 active samplers shadow color 3", 0x800000ff);
    p[73].w = 0;
    p[120].w = 0;
    p[75] = {};
    p[86].z = 1;
    CHECK(dev->SetTexture(8, nullptr));
    CHECK(dev->SetTexture(10, nullptr));
    // Lit hair with a separate emission and a per-pixel shadow-strength map.
    CHECK(dev->SetPixelShader(styles[layeredHair.index - CharacterStyle::FirstPS - 1].Get()));
    p[135] = {1, 0, 0, 0};
    p[136] = {0, 0, 0, 1};
    p[137] = {0, 0, 0, .2f};
    p[139].w = 0;
    p[64] = {0, 0, 0, 1};
    p[105].z = 1;
    texture(13, 0xff00ff00, 0);
    p[33] = {0, 0, 1, 0};
    p[44] = {1, 1, 1, 1};
    p[45] = {1, 1, 0, 0};
    p[46] = {1, 0, 0, 0};
    p[47] = {1, .5f, 0, 0};
    expect("layered hair and emission", 0xff42c242);
    CHECK(dev->SetVertexShader(outlineVS.Get()));
    CHECK(dev->SetPixelShader(outlinePS.Get()));
    texture(0, 0x80ffffff, 0);
    texture(1, 0xff4080ff, 0);
    texture(2, 0xff800000, 0);
    p[132] = {1, 1, 1, 1};
    p[133] = {0, 0, 0, 1};
    p[134] = {0, 1, 0, 0};
    p[135] = {1, 1, 0, 0};
    v[234] = {.05f, 0, 0, 0};
    v[235] = {0, 0, 2, 0};
    expect("outline rejects front", 0x12345678);
    std::swap(mesh[1], mesh[2]);
    expect("outline backface ink", 0xff4080ff);
#include "ink_pixels.inc"
    p[133].y = 1;
    p[134].x = 2;
    expect("outline alpha mask", 0x404080ff);
    if (optIn) {
        p[145] = {3, .3f, 0, 0};
        expect("outline transparent cutoff", 0x12345678);
        p[145] = {2, 0, 0, 0};
        p[58].y = .2f;
        expect("outline dither covered", 0xff4080ff);
        p[58].y = .3f;
        expect("outline dither uncovered", 0x004080ff);
        p[145] = p[58] = {};
    }
    CHECK(dev->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE));
    CHECK(dev->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL));
    CHECK(dev->SetRenderState(D3DRS_ALPHAREF, 128));
    expect("outline rejects cutout hole", 0x12345678);
    CHECK(dev->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE));
    p[133].z = 1;
    expect("outline premultiply", 0x40102040);
    p[133] = {1, 0, 0, 1};
    p[134].x = 0;
    p[87] = {};
    for (int i = 80; i < 86; ++i)
        p[i] = {.5f, .5f, .5f, 0};
    expect("描边使用相同的环境光", 0xff204080);
    p[112].w = 1;
    expect("描边跟随材质不受光设置", 0xff4080ff);
    p[112].w = 0;
    for (int i = 80; i < 86; ++i)
        p[i] = {};
    p[133].x = 0;
    for (auto &vertex : mesh)
        vertex.normal = {1, 0, 0, 0};
    v[234].x = .75f;
    expect("hull moves silhouette", 0x12345678);
    v[234].y = 1;
    expect("near width correction", 0xff4080ff);
    if (argc >= 2 && std::string(argv[1]) == "--preview") {
#include "style_preview.inc"
    }
    std::printf("DX9: %d offscreen pixel checks passed\n", count);
    return 0;
}

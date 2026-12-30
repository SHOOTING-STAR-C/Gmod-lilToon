#include <cassert>
#include <cstring>
#include <string>
#define MATERIAL_VAR_TYPE_STRING 1
struct IMaterialVar {
    std::string value;
    int GetType() const { return MATERIAL_VAR_TYPE_STRING; }
    const char *GetStringValue() const { return value.c_str(); }
};
#include "../src/native/addon.h"
#include "../src/native/compact_layout.h"
namespace Diag {
void program(int, int) {}
void warning(const char*, ...) { assert(false); }
}
struct IShaderDynamicAPI {
    int slot = -1;
    float constants[32][4] = {};
    void SetPixelShaderIndex(int index) { slot = index; }
    void SetPixelShaderConstant(int first, const float* data, int n) {
        assert(first >= 0 && first + n <= 29 && (first > 12 || first + n <= 12));
        memcpy(constants[first], data, n * sizeof(constants[0]));
    }
};
#include "../src/native/pixel_block.h"
static int count = 5;
int Addon::comboCount(const char*,const char*) { return count; }

static Addon::Binding read(const char* abi, const char* slots="002b0001002b0003") {
    static IMaterialVar v;
    v.value = std::string("0.65|d1|") + slots + "|glt_" + abi + "_1234567890abcdef_ps30";
    return Addon::read(&v);
}

int main() {
    const char* versions[]={LIL_ADDON_ABI,LIL_PIXEL_ABI,LIL_PAIR_ABI,
                            "93aeadd5a85a","d1c7eec7928f","8c630916855e"};
    for (int version=0; version<6; ++version) {
        const int mode=version%3;
        auto binding=read(versions[version]);
        assert(binding.legacy==(version>=3));
        assert(binding.flashlightSlot()==int(version>=3));
        assert(binding.widenBands()==(version==5));
        for (int k=0; k<4; ++k) {
            auto outline=binding.outline(216, k&1, k&2);
            assert(outline.logical==216 && outline.legacy==binding.legacy && !outline.pixel);
            assert(outline.slot==1+k+4*int(version>=3));
        }
        assert(Addon::valid(binding,926));
        for (int i=0; i<=3; ++i) {
            for(int depth=0; depth<2; ++depth) {
                auto route=binding.pass(depth!=0,i);
                assert(route.legacy==binding.legacy);
                assert(route.logical==43);
                assert(route.pixel==(mode==1 || (mode==2 && i>0)));
                assert(route.slot==1+depth*2+int(mode==2 && i>0));
            }
        }
    }
    // 同一帧连续交替绘制，不能从上一份材质继承版本。
    auto current=read(LIL_PAIR_ABI);
    auto old=read("8c630916855e");
    assert(current.flashlightSlot()==0 && old.flashlightSlot()==1);
    assert(current.outline(216,false,false).slot==1 && old.outline(216,false,false).slot==5);
    assert(current.pass(false,1).slot==2 && !current.pass(false,1).legacy);
    assert(old.pass(true,1).slot==4 && old.pass(true,1).legacy);
    PixelBlock pixels{};
    for (int i=0; i<148; ++i)
        pixels.rows[i][0]=float(i);
    IShaderDynamicAPI api;
    for (const auto& b : {current, old, current}) {
        pixels.submit(&api, 216, b.outline(216,false,false));
        assert(api.slot==(b.legacy ? 5 : 1));
        assert(api.constants[8][0]==(b.legacy ? 112 : 88));
        pixels.submitFlashlight(&api,b.flashlightSlot());
        assert(api.slot==int(b.legacy));
        assert(api.constants[0][0]==80 && api.constants[21][0]==(b.legacy ? 125 : 118));
    }
    assert(!Addon::valid(read("000000000000"),926));
    assert(!Addon::valid(read(LIL_PAIR_ABI,"002b0002002b0003"),926));
    assert(!Addon::valid(read(LIL_PAIR_ABI,"002b0001002b0004"),926));
    assert(Addon::valid(read(LIL_PAIR_ABI,"002b0001ffff0000"),926));
    count=4;
    assert(!Addon::valid(read(LIL_PAIR_ABI),926));
    assert(Addon::valid(read(LIL_ADDON_ABI),926));
}

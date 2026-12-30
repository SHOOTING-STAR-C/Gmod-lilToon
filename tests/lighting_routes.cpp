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
        assert(Addon::valid(binding,926));
        for (int i=0; i<=3; ++i) {
            for(int depth=0; depth<2; ++depth) {
                auto route=binding.pass(depth!=0,i);
                assert(route.logical==43);
                assert(route.pixel==(mode==1 || (mode==2 && i>0)));
                assert(route.slot==1+depth*2+int(mode==2 && i>0));
            }
        }
    }
    assert(!Addon::valid(read("000000000000"),926));
    assert(!Addon::valid(read(LIL_PAIR_ABI,"002b0002002b0003"),926));
    assert(!Addon::valid(read(LIL_PAIR_ABI,"002b0001002b0004"),926));
    assert(Addon::valid(read(LIL_PAIR_ABI,"002b0001ffff0000"),926));
    count=4;
    assert(!Addon::valid(read(LIL_PAIR_ABI),926));
    assert(Addon::valid(read(LIL_ADDON_ABI),926));
}

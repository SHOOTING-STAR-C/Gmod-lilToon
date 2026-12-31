#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <limits>
#include <thread>
using std::numeric_limits;
using std::thread;

namespace Diag {
char message[512]{};
void info(const char* format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
}
}
#include "rtx_liltoon_probe.h"
#include "rtx_liltoon_hull.h"
using liltoon::WidthMask;
using liltoon::width;
using liltoon::shiftDepth;

static void checkWidth() {
    const uint8_t mask[] = {0, 255, 255, 0};
    WidthMask map{mask, 2, 2, 1, 2};
    assert(width(0, 0, 0, {}, 10, 0) == 1);
    assert(width(0, 0, 2, {}, 10, 0) == 0);
    assert(width(510, 0, 2, {}, 10, 0) == 1);
    assert(width(510.25f, .25f, 2, map, 10, 0) == 0);
    assert(width(.75f, .25f, 0, map, 10, 0) == 1);
    assert(width(.5f, .5f, 0, map, 10, 0) == .5f);
    assert(width(-.25f, .25f, 0, map, 10, 1) == 10*.0254f);
    float point[] = {1, 2, 3};
    const float column[] = {0, 0, 1, 0};
    shiftDepth(point, column, .25f);
    assert(point[0] == 1 && point[1] == 2 && point[2] == 3.25f);
    const float singular[] = {1, 0, 1, -1};
    shiftDepth(point, singular, 1);
    assert(point[0] == 1 && point[2] == 3.25f);
}

static void checkQuery(HMODULE module) {
    static_assert(sizeof(rtxliltoon_Info) == 24 && offsetof(rtxliltoon_Info, capabilities) == 8);
    auto query = reinterpret_cast<rtxliltoon_GetInfoV1Fn>(GetProcAddress(module, "rtxliltoon_GetInfoV1"));
    assert(query && query(nullptr) == RTXLILTOON_E_ARGUMENT);
    rtxliltoon_Info info{sizeof(info) - 1, RTXLILTOON_ABI_VERSION, 99, 99, 99};
    auto original = info;
    assert(query(&info) == RTXLILTOON_E_ARGUMENT && !memcmp(&info, &original, sizeof(info)));
    info.structSize++;
    info.abiVersion++;
    original = info;
    assert(query(&info) == RTXLILTOON_E_VERSION && !memcmp(&info, &original, sizeof(info)));
    struct Extended { rtxliltoon_Info info; unsigned char tail[16]; } extended;
    memset(&extended, 0x5a, sizeof(extended));
    extended.info.structSize = sizeof(extended);
    extended.info.abiVersion = RTXLILTOON_ABI_VERSION;
    assert(query(&extended.info) == RTXLILTOON_OK);
    assert(extended.info.structSize == sizeof(extended) && extended.info.abiVersion == RTXLILTOON_ABI_VERSION);
    assert(extended.info.capabilities & RTXLILTOON_CAP_EXPERIMENTAL_DRAW);
    assert(extended.info.parameterSchema == RTXLILTOON_PARAMETER_SCHEMA && extended.info.reserved == 0);
    for (auto byte : extended.tail) assert(byte == 0x5a);
}

int main(int argc, char** argv) {
    checkWidth();
    assert(argc == 2);
    assert(GetModuleHandleW(L"d3d9.dll") == nullptr);
    reportRtxLilToon();
    assert(!rtxToonEnabled());
    assert(GetModuleHandleW(L"d3d9.dll") == nullptr);
    const HMODULE module = LoadLibraryExA(argv[1], nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    assert(module);
    checkQuery(module);
    SetEnvironmentVariableW(L"LILSOURCE_RTX", nullptr);
    reportRtxLilToon();
    assert(strstr(Diag::message, "ABI=1 schema=1 capabilities=32"));
    assert(!rtxToonEnabled());
    SetEnvironmentVariableW(L"LILSOURCE_RTX", L"1");
    reportRtxLilToon();
    assert(rtxToonEnabled());
    rtxliltoon_Draw data{sizeof(rtxliltoon_Draw), 1, 1, 1};
    static_assert(sizeof(data) == 2384);
    assert(beginToon(nullptr) == RTXLILTOON_E_ARGUMENT);
    data.structSize--;
    assert(!beginRtxToon(data));
    data.structSize++;
    data.abiVersion++;
    assert(!beginRtxToon(data));
    data.abiVersion--;
    data.textureMask = 0;
    assert(!beginRtxToon(data));
    data.textureMask = 0x10001;
    assert(!beginRtxToon(data));
    data.textureMask = 1;
    data.parameterSchema++;
    assert(!beginRtxToon(data));
    data.parameterSchema--;
    data.rows[147][3] = numeric_limits<float>::infinity();
    assert(!beginRtxToon(data));
    data.rows[147][3] = 1;
    assert(beginRtxToon(data));
    assert(!beginRtxToon(data));
    thread other([&] {
        assert(beginRtxToon(data));
        endRtxToon();
    });
    other.join();
    assert(!beginRtxToon(data));
    endRtxToon();
    assert(beginRtxToon(data));
    endRtxToon();
    assert(FreeLibrary(module));
    reportRtxLilToon();
    assert(!rtxToonEnabled());
}

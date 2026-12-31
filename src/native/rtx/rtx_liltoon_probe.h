#pragma once
#include "rtx_liltoon_api.h"

static rtxliltoon_BeginDrawV1Fn beginToon;
static rtxliltoon_EndDrawV1Fn endToon;

bool rtxToonEnabled() { return beginToon && endToon; }
bool beginRtxToon(const rtxliltoon_Draw &data) {
    return rtxToonEnabled() && beginToon(&data) == RTXLILTOON_OK;
}
void endRtxToon() { endToon(); }

inline void clearRtxLilToon() {
    beginToon = nullptr;
    endToon = nullptr;
}
inline void reportRtxLilToon() {
    clearRtxLilToon();
    const HMODULE renderer = GetModuleHandleW(L"d3d9.dll");
    const auto query = renderer ? reinterpret_cast<rtxliltoon_GetInfoV1Fn>(
        GetProcAddress(renderer, "rtxliltoon_GetInfoV1")) : nullptr;
    if (!query) {
        Diag::info("RTX lilToon: draw API unavailable");
        return;
    }
    rtxliltoon_Info info{sizeof(rtxliltoon_Info), RTXLILTOON_ABI_VERSION, 0, 0, 0};
    const int result = query(&info);
    if (result != RTXLILTOON_OK || info.structSize < sizeof(info) ||
        info.abiVersion != RTXLILTOON_ABI_VERSION || info.parameterSchema != RTXLILTOON_PARAMETER_SCHEMA) {
        Diag::info("RTX lilToon: incompatible draw API, result=%d", result);
        return;
    }
    wchar_t value[2]{};
    if ((info.capabilities & RTXLILTOON_CAP_EXPERIMENTAL_DRAW) &&
        GetEnvironmentVariableW(L"LILSOURCE_RTX", value, 2) == 1 && value[0] == L'1') {
        beginToon = reinterpret_cast<rtxliltoon_BeginDrawV1Fn>(GetProcAddress(renderer, "rtxliltoon_BeginDrawV1"));
        endToon = reinterpret_cast<rtxliltoon_EndDrawV1Fn>(GetProcAddress(renderer, "rtxliltoon_EndDrawV1"));
    }
    Diag::info("RTX lilToon: ABI=%u schema=%u capabilities=%llu enabled=%d", info.abiVersion,
               info.parameterSchema, static_cast<unsigned long long>(info.capabilities), rtxToonEnabled());
}

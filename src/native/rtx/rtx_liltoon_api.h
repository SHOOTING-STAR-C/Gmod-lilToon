/* SPDX-License-Identifier: MIT */
#ifndef RTX_LILTOON_API_H
#define RTX_LILTOON_API_H
#include <stdint.h>

/* Shared with the runtime. Leaves the rtxmaterial callback available. */
#define RTXLILTOON_ABI_VERSION 1u
#define RTXLILTOON_PARAMETER_SCHEMA 1u
#define RTXLILTOON_CAP_EXPERIMENTAL_DRAW UINT64_C(32)

/* Rows 0..15 hold transforms, sampler slots and flags, 16..30 hold fill lights,
   31 holds ink options, and 32..147 mirror PixelBlock. The cutoff is in 14.w.
   Row 15 holds hull and width settings. Rows 57..60 carry the dither grid,
   and 61..63 are reserved for cube face indices. Hull draws reuse 136..142
   for outline parameters. Pair each successful Begin with End on the same thread. */
typedef struct rtxliltoon_Draw {
    uint32_t structSize, abiVersion, parameterSchema, textureMask;
    float rows[148][4];
} rtxliltoon_Draw;

enum {
    RTXLILTOON_OK = 0,
    RTXLILTOON_E_ARGUMENT = 1,
    RTXLILTOON_E_VERSION = 2,
    RTXLILTOON_E_UNAVAILABLE = 3
};

typedef struct rtxliltoon_Info {
    uint32_t structSize;
    uint32_t abiVersion;
    uint64_t capabilities;
    uint32_t parameterSchema;
    uint32_t reserved;
} rtxliltoon_Info;

/* Set structSize and abiVersion before querying. Failure leaves the output unchanged. */
#if defined(_WIN32)
#define RTXLILTOON_CALL __stdcall
#else
#define RTXLILTOON_CALL
#endif
typedef int (RTXLILTOON_CALL *rtxliltoon_GetInfoV1Fn)(rtxliltoon_Info* info);
typedef int (RTXLILTOON_CALL *rtxliltoon_BeginDrawV1Fn)(const rtxliltoon_Draw* draw);
typedef void (RTXLILTOON_CALL *rtxliltoon_EndDrawV1Fn)(void);
#endif

#pragma once

#include "layer_math.h"

// Flattened c32..56 in layers.hlsl. Build per pass, then upload as a block.
struct LayerConstants {
    float rows[25][4] = {};
    IMaterialVar **params;
    float time;

    void read(int row, int id) { params[id]->GetVecValue(rows[row], 4); }
    float scalar(int id) const { return params[id]->GetFloatValue(); }

    void set(int row, float x, float y, float z, float w) {
        float *v = rows[row];
        v[0] = x;
        v[1] = y;
        v[2] = z;
        v[3] = w;
    }

    // Offsets are wrapped for regular tiling. Decal boundaries must continue moving off the mesh.
    bool motion(int row, int id, int angleId = -1, bool decal = false) {
        float v[4];
        params[id]->GetVecValue(v, 4);
        LayerMath::motion(rows[row], v, angleId < 0 ? v[2] : scalar(angleId), time, decal);
        return v[0] != 0 || v[1] != 0 || v[2] != 0 || v[3] != 0;
    }

    void paint(int row, int color, int st, int scroll, int angle, int mode, int lit, int alpha, int cull,
               int decal, int msdf, int copy, int flip) {
        read(row, color);
        read(row + 1, st);
        motion(row + 2, scroll, angle, scalar(decal) || scalar(copy) || scalar(flip));
        set(row + 3, clamp(scalar(mode), 0.f, 3.f), clamp(scalar(lit), 0.f, 1.f), clamp(scalar(alpha), 0.f, 4.f),
            scalar(cull));
        set(row + 4, scalar(decal), scalar(msdf), scalar(copy), scalar(flip));
    }

    void emission(int row, int color, int st, int scroll, int mode, int blend, int blink, int fluorescence,
                  int albedo, int maskST, int maskScroll) {
        read(row, color);
        read(row + 1, st);
        motion(row + 2, scroll);
        float b[4];
        params[blink]->GetVecValue(b, 4);
        set(row + 3, clamp(scalar(mode), 0.f, 3.f), scalar(blend) * LayerMath::blink(b, time),
            scalar(fluorescence), scalar(albedo));
        read(row + 4, maskST);
        rows[24][row == 12 ? 0 : 1] = motion(row + 5, maskScroll);
    }
};

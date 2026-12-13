#pragma once
#include "packed_params.h"

// Shared by shadow state, constant uploads and the synthetic DX9 tests.
struct SurfacePass {
    const Packed::Faces *face;
    const Packed::Prepass *pre;
    const Packed::Masks *masks;
    bool transparent, cutout, noCull;
    float cutoff;
    int cull(bool first) const {
        if (first)
            return pre ? int(pre->cull[0]) : 2;
        return face && face->cull.present ? int(face->cull[0]) : (noCull ? 0 : 2);
    }
    bool atoc() const { return face && cutout && face->atoc[0] != 0 && !face->dither[0]; }
    // The fixed alpha test already handles a neutral lit prepass and a one-step cutoff.
    bool plainPrepass() const {
        return pre && pre->output[0] == 0 && pre->color[0] == 1 && pre->color[1] == 1 &&
               pre->color[2] == 1 && pre->color[3] == 1;
    }
    bool tinyCut() const {
        return transparent && !cutout && face && face->cut.present && face->cut[0] > 0 &&
               face->cut[0] <= 1.f / 255.f;
    }
    int mode(bool first) const {
        if (first)
            return pre && pre->extended && !plainPrepass() ? 3 : 0;
        if (!face)
            return 0;
        if (cutout) {
            if (face->dither[0])
                return 2;
            if (face->smooth[0] || atoc())
                return 1;
        }
        return transparent && face->cut.present && !tinyCut() ? 3 : 0;
    }
    float threshold() const { return face ? face->cut.get(cutoff) : cutoff; }
    bool detail(bool first = false, bool hull = false) const {
        if (hull)
            return face && (face->shift[0] || mode(false));
        if (first && mode(true))
            return true;
        return (masks && masks->extended) || (face && (face->back[3] || face->shift[0] || face->cap[0] ||
                                                       face->cap2[0] || cull(first) == 1 || mode(first)));
    }
    template <class API>
    void upload(API *api, const float *st, const float *rotation, const float *matrix, bool first,
                bool hull) const {
        float data[5][4] = {};
        const int test = mode(first);
        if (face) {
            for (int i = 0; i < 4; ++i)
                data[0][i] = face->back[i];
            if (face->shift[0]) {
                // Translate U by one before Source's transform, Unity ST, then rotation.
                float x = matrix[0] * st[0], y = matrix[4] * st[1];
                data[1][0] = x * rotation[0] - y * rotation[1];
                data[1][1] = x * rotation[1] + y * rotation[0];
            }
            data[1][2] = face->cap[0];
            data[1][3] = face->cap2[0];
            if (test == 2) {
                float grid[4][4];
                const Packed::Field *rows[] = {&face->row0, &face->row1, &face->row2, &face->row3};
                const float scale = 1.f / (face->top[0] + 2);
                for (int y = 0; y < 4; ++y)
                    for (int x = 0; x < 4; ++x)
                        grid[y][x] = ((*rows[y])[x] + 1) * scale;
                api->SetPixelShaderConstant(57, &grid[0][0], 4);
            }
        }
        data[2][0] = float(test);
        data[2][1] = first && pre ? pre->bias : threshold();
        data[2][2] = !hull && cull(first) == 1;
        if (first && test == 3) {
            data[2][3] = pre->output[0] + 1;
            for (int i = 0; i < 4; ++i)
                data[3][i] = pre->color[i];
        }
        if (!hull) {
            float delta[4][4] = {};
            if (masks) {
                auto copyST = [](float *out, const Packed::Field &field) {
                    for (int i = 0; i < 4; ++i)
                        out[i] = field[i] - (i < 2 ? 1.f : 0.f);
                };
                copyST(delta[0], masks->adjust);
                copyST(delta[1], masks->strength);
                copyST(delta[2], masks->layer2);
                copyST(delta[3], masks->layer3);
                copyST(data[4], masks->matcap);
            }
            api->SetPixelShaderConstant(128, &delta[0][0], 4);
        }
        api->SetPixelShaderConstant(143, &data[0][0], hull ? 3 : 5);
    }
};

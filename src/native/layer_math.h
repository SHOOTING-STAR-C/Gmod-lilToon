#pragma once

#include <cmath>

namespace LayerMath {
inline float blink(const float *settings, float time) {
    float pulse = 0.5f + 0.5f * sinf(time * settings[2] + settings[3]);
    if (settings[1] > 0.5f)
        pulse = pulse > 0.5f ? 1.f : 0.f;
    return 1 + settings[0] * (pulse - 1);
}

inline void motion(float *out, const float *settings, float angle, float time, bool decal) {
    angle += time * settings[3];
    out[0] = cosf(angle);
    out[1] = sinf(angle);
    for (int i = 0; i < 2; ++i) {
        float offset = time * settings[i];
        out[2 + i] = decal ? offset : offset - floorf(offset);
    }
}
} // namespace LayerMath

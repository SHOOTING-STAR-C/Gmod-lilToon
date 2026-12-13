#pragma once

// Layered materials keep s0, s1, s9 and reserve s11..15 for four maps and opacity.
// Bank A = s2..5, B = s6,s7,s8,s10. Each bank can hold one resource group.
namespace LayerLayout {
constexpr int FirstProgram = 192;
constexpr int A[4] = {2, 3, 4, 5};
constexpr int B[4] = {6, 7, 8, 10};

constexpr int select(bool caps, bool reflection, bool masks, bool detail) {
    if (int(caps) + int(reflection) + int(masks) + int(detail) > 2)
        return 0;
    if (caps)
        return reflection ? 4 : detail ? 5 : 2;
    if (reflection)
        return detail ? 6 : 3;
    return 1;
}

constexpr const int *maskSlots(int layout) {
    return layout == 2 ? B : (layout == 1 || layout == 3) ? A : nullptr;
}
constexpr const int *detailSlots(int layout) {
    return layout == 6 ? A : (layout == 1 || layout == 5) ? B : nullptr;
}
constexpr int program(int layout, bool glitter, bool edges) {
    return FirstProgram + 4 * (layout - 1) + int(glitter) + 2 * int(edges);
}
} // namespace LayerLayout

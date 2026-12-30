#pragma once
// Exercise the same field lookup and constant upload helpers as SHADER_DRAW.
namespace FieldTest {
enum {
    ASUNLIT,
    SHADOWSTRENGTH,
    ANISOTROPYSCALE,
    MATERIAL_VAR_TYPE_STRING
};
struct IMaterialVar {
    const char *text;
    int GetType() const { return text ? MATERIAL_VAR_TYPE_STRING : 0; }
    const char *GetStringValue() const {
        if (!text)
            std::exit(40);
        return text;
    }
};
namespace Diag {
inline void warning(const char *, const char *) {}
} // namespace Diag
struct Shader {
#include "../src/native/packed_inputs.inc"
};
inline void check() {
    IMaterialVar plain{}, sun{"0.1|v2|minimum=0.4|vertex=0.75|lift=0.2|tint=1,0.5,1"},
        shadow{"0.8|v2|border=0.6|blur3=0.2|tint=0.5,1,1"}, fiber{"-0.7|v2|shift2=0.2|power2=0.3|across=0.6"};
    IMaterialVar *params[] = {&sun, &shadow, &fiber};
    Shader::SurfaceFields fields(params, true);
    float v[4] = {1, 2, 3, 4};
    fields.adjust(112, v);
    if (v[0] != .4f || v[1] != 2)
        std::exit(41);
    fields.adjust(87, v);
    if (v[1] != 1)
        std::exit(42);
    fields.adjust(73, v);
    if (v[0] != .4f || v[1] != .1f || v[2] != .2f || fields.vertexLightStrength() != .75f)
        std::exit(43);
    fields.adjust(67, v);
    fields.tint(65, v);
    fields.adjust(72, v);
    if (v[0] != .3f || v[1] != .8f || v[3] != 4)
        std::exit(44);
    fields.adjust(118, v);
    if (v[1] != .2f)
        std::exit(45);
    float rows[10][4] = {};
    rows[8][1] = .7f;
    fields.applyFiber(rows);
    if (rows[5][3] != -.7f || rows[7][1] != .6f || rows[8][1] != .7f || rows[8][2] != .2f ||
        rows[9][1] != fields.secondPower(0) || rows[9][1] != .3f)
        std::exit(46);
    // Same material variable, new contents, then fallback to ordinary floats.
    sun.text = "0.5|v2|lift=0.4|bad=1";
    params[1] = params[2] = &plain;
    Shader::SurfaceFields changed(params, false);
    v[2] = .7f;
    changed.adjust(73, v);
    if (v[2] != .7f || v[1] != .5f || changed.shade || changed.fiber)
        std::exit(47);
    std::string huge = "0.25|v2|mono=" + std::string(512, '0');
    auto &invalid = Packed::read<Packed::Lighting>(nullptr, huge.c_str());
    if (invalid.valid || invalid.bias != .25f)
        std::exit(48);
}
} // namespace FieldTest

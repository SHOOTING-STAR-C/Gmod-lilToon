#pragma once
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace Packed {
constexpr unsigned Capacity = 512;
inline bool number(const char *&p, const char *end, float &out) {
    auto r = std::from_chars(p, end, out);
    p = r.ptr;
    return r.ec == std::errc{} && std::isfinite(out);
}
struct Field {
    float v[4];
    bool present = false;
    float operator[](int i) const { return v[i]; }
    float get(float fallback) const { return present ? v[0] : fallback; }
    bool decode(const char *&p, const char *end, const char *types) {
        if (present)
            return false;
        for (int i = 0; types[i]; ++i) {
            if (i >= 4 || (i && (p == end || *p++ != ',')) || !number(p, end, v[i]))
                return false;
            const float x = v[i];
            switch (types[i]) {
            case 'f':
                break;
            case 'u':
                if (x < 0 || x > 1)
                    return false;
                break;
            case 'b':
                if (x != 0 && x != 1)
                    return false;
                break;
            case 'p':
                if (x <= 0)
                    return false;
                break;
            case 'n':
                if (x < 0)
                    return false;
                break;
            case 't':
            case 'o':
            case 'z':
            case 'l':
            case 'r': {
                const int limit = types[i] == 't'   ? 2
                                  : types[i] == 'o' ? 4
                                  : types[i] == 'z' ? 8
                                  : types[i] == 'l' ? 10
                                                    : 255;
                if (x < 0 || x > limit || x != int(x))
                    return false;
                break;
            }
            case 'm':
                if (x != 0 && x != 1 && x != 14 && x != 15)
                    return false;
                break;
            case 's':
                if (x < -1 || x > 1)
                    return false;
                break;
            default:
                return false;
            }
        }
        present = true;
        return true;
    }
};
#define P0_GROUP(group, carrier, source, initial)                                                                 \
    struct group {                                                                                                \
        float bias = initial;                                                                                     \
        bool extended = false, valid = true;                                                                      \
        bool set(const char *&p, const char *end);
#define P0_FIELD(key, source, types, ...) Field key = {{__VA_ARGS__}};
#define P0_END()                                                                                                  \
    }                                                                                                             \
    ;
#include "packed_fields.inc"
#undef P0_GROUP
#undef P0_FIELD
#undef P0_END
#define P0_GROUP(group, carrier, source, initial) inline bool group::set(const char *&p, const char *end) {
#define P0_FIELD(key, source, types, ...)                                                                         \
    if (size_t(end - p) >= sizeof(#key) && !std::memcmp(p, #key "=", sizeof(#key))) {                             \
        p += sizeof(#key);                                                                                        \
        return key.decode(p, end, #types);                                                                        \
    }
#define P0_END()                                                                                                  \
    return false;                                                                                                 \
    }
#include "packed_fields.inc"
#undef P0_GROUP
#undef P0_FIELD
#undef P0_END

template <class T> inline bool validate(const T &) {
    return true;
}
inline bool validate(const Faces &v) {
    return v.dst[0] != 9 && v.dstA[0] != 9;
}
inline bool validate(const Prepass &v) {
    return v.dst[0] != 9 && v.dstA[0] != 9;
}
inline bool validate(const Lighting &v) {
    return !v.minimum.present || !v.maximum.present || v.minimum[0] <= v.maximum[0];
}
template <class T> inline bool decode(const char *p, const char *end, T &v) {
    if (p == end)
        return true;
    if (!number(p, end, v.bias))
        return false;
    if (p == end)
        return true;
    if (end - p < 4 || p[0] != '|' || p[1] != 'v' || p[3] != '|')
        return false;
    if (p[2] != '2' && !(std::is_same_v<T, Outline> && p[2] == '1'))
        return false;
    p += 3;
    do {
        if (*p++ != '|' || !v.set(p, end))
            return false;
    } while (p != end);
    v.extended = true;
    return validate(v);
}
// Cache by carrier and compare bytes on hit. No allocations or cross-thread
// references. An invalid suffix is discarded atomically, preserving the scalar.
template <class T> inline const T &read(const void *owner, const char *text) {
    struct Entry {
        char key[Capacity];
        T data;
        bool cached;
    };
    static thread_local Entry cache[16] = {};
    auto ptr = reinterpret_cast<std::uintptr_t>(owner);
    auto &e = cache[((ptr >> 5) ^ (ptr >> 12)) & 15];
    if (!text)
        text = "";
    if (e.cached && !std::strncmp(e.key, text, Capacity))
        return e.data;
    const auto n = strnlen(text, Capacity);
    T tmp;
    if (n == Capacity || !decode(text, text + n, tmp)) {
        T fallback;
        float scalar;
        const char *p = text;
        if (number(p, text + n, scalar) && (p == text + n || *p == '|'))
            fallback.bias = scalar;
        fallback.valid = false;
        tmp = fallback;
    }
    e.cached = n < Capacity;
    if (e.cached)
        std::memcpy(e.key, text, n + 1);
    e.data = tmp;
    return e.data;
}
} // namespace Packed

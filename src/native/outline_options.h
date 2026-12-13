#pragma once
#include "packed_params.h"

namespace OutlineOptions {
using Settings = Packed::Outline;
inline const Settings &read(const void *owner, const char *text) {
    return Packed::read<Settings>(owner, text);
}
} // namespace OutlineOptions

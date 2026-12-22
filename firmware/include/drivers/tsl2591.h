#pragma once

#include <stdint.h>

namespace nir {
namespace tsl2591 {

struct Ambient {
    uint16_t ch0, ch1;
};

// Nominal 100 ms integration plus margin. The caller can cancel while waiting.
constexpr uint32_t readAfterMs = 120;
// Each successful start must be paired with disable(), even on read errors.
const char *startAmbient();
const char *readAmbient(Ambient &result);
const char *disable();

} // namespace tsl2591
} // namespace nir

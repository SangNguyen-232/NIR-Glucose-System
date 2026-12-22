#pragma once

#include <stdint.h>

namespace nir {

// Software intervals only. No electrical settling time is inferred from them.
constexpr uint32_t ledOnMs = 30000;
constexpr uint32_t optSettleMs = 20;
constexpr uint32_t optIntervalMs = 1000;

// Sample batch sizes for averaged optical capture and ADC diagnostic commands.
constexpr uint8_t optAverageSamples = 8;
constexpr uint8_t diagnosticSamples = 100;

} // namespace nir

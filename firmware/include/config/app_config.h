#pragma once

#include <stdint.h>

namespace nir {

// Software intervals only. No electrical settling time is inferred from them.
constexpr uint32_t ledOnMs = 30000;
constexpr uint32_t optSettleMs = 20;
constexpr uint32_t sampleIntervalMs = 1000;
// Ignore brief HWCDC SOF/TX blips before treating USB CDC as disconnected.
constexpr uint32_t usbDisconnectGraceMs = 1000;

} // namespace nir

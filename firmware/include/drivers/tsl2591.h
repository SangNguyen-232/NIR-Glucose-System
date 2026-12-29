#pragma once

#include <stdint.h>

namespace nir {
namespace tsl2591 {

struct Ambient {
    uint16_t ch0, ch1;

    // DS000338 v3, CONTROL. ATIME=0 (100 ms) has a lower ceiling than longer exposures.
    bool saturated() const { return ch0 >= 36863 || ch1 >= 36863; }
};

// A single integration on J7. Stop after completion, cancellation or a GPIO fault.
class Measurement {
  public:
    const char *start();
    bool active() const { return checkAfterMs != 0; }
    // False while waiting. On completion only use the reading when error is null.
    bool poll(Ambient &result, const char *&error);
    const char *stop();

  private:
    const char *disable();
    bool disablePending = false;
    uint32_t startedMs = 0;
    uint32_t checkAfterMs = 0;
};

} // namespace tsl2591
} // namespace nir

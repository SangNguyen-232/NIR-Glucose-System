#pragma once

#include "drivers/ads1115_format.h"
#include <math.h>
#include <stdint.h>

namespace nir {

struct Opt101Reading {
    int16_t raw;
    double volts() const { return raw * ads1115::voltsPerCount; }
};

struct Opt101Stats {
    double meanRaw;
    double stddevRaw;
    int16_t minRaw;
    int16_t maxRaw;
    double volts() const { return meanRaw * ads1115::voltsPerCount; }
};

// Keep the variance numerator exact for up to 255 signed 16-bit samples.
class Samples {
  public:
    bool add(int16_t raw)
    {
        if (count == UINT8_MAX) return false;
        if (raw < lowest) lowest = raw;
        if (raw > highest) highest = raw;
        sum += raw;
        squares += static_cast<int64_t>(raw) * raw;
        ++count;
        return true;
    }

    bool summarize(Opt101Stats &out) const
    {
        if (count < 2) return false;
        const double variance = static_cast<double>(count * squares - sum * sum) / (count * (count - 1));
        out = {static_cast<double>(sum) / count, sqrt(variance), lowest, highest};
        return true;
    }

  private:
    int64_t sum = 0, squares = 0;
    int16_t lowest = INT16_MAX, highest = INT16_MIN;
    uint8_t count = 0;
};

} // namespace nir

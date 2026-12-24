#pragma once

#include "drivers/ads1115_format.h"
#include <stdint.h>

namespace nir {

struct Opt101Reading {
    int16_t raw;
    double volts() const { return raw * ads1115::voltsPerCount; }
};

} // namespace nir

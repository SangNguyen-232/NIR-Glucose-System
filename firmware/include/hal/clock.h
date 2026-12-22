#pragma once

#include <stdint.h>

namespace nir {
namespace hal {

uint32_t nowMs();
void waitMs(uint32_t ms);

} // namespace hal
} // namespace nir

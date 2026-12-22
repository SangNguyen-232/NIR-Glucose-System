#pragma once

#include <stdint.h>

namespace nir {
namespace tsl2591 {

bool present();
bool readAmbient(uint16_t &ch0, uint16_t &ch1);

} // namespace tsl2591
} // namespace nir

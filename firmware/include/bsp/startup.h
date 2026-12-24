#pragma once

#include <stdint.h>

namespace nir {

// Disable the built-in RGB pixel before optical work, then check D13 readback.
void darkenPixel();
uint8_t blinkAtStartup();
const char *resetReason();

} // namespace nir

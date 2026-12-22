#pragma once

#include <stdint.h>

namespace nir {
namespace hal {

bool beginI2c();
bool sdaHigh();
bool sclHigh();
const char *i2cLineError();

// Preserve the bus status code so callers can distinguish NACK from timeout.
uint8_t ping(uint8_t address);

// A repeated START follows pointer selection unless a diagnostic requests STOP.
bool readBytes(uint8_t address, uint8_t reg, uint8_t *out, uint8_t length, bool sendStop = false);
bool readWordBE(uint8_t address, uint8_t reg, uint16_t &value, bool sendStop = false);
bool writeByte(uint8_t address, uint8_t reg, uint8_t value);
bool writeWordBE(uint8_t address, uint8_t reg, uint16_t value);

} // namespace hal
} // namespace nir

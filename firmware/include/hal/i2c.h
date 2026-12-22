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

// A NACK (2) is a valid negative answer when probing addresses.
inline const char *probeError(uint8_t code)
{
    if (code == 0 || code == 2) return nullptr;
    return code == 5 ? "i2c_timeout" : "i2c_bus";
}

inline const char *checkDevice(uint8_t address, const char *missing)
{
    if (const char *error = i2cLineError()) return error;
    const uint8_t code = ping(address);
    return code == 2 ? missing : probeError(code);
}

// A repeated START follows pointer selection unless a diagnostic requests STOP.
bool readBytes(uint8_t address, uint8_t reg, uint8_t *data, uint8_t size);
bool writeByte(uint8_t address, uint8_t reg, uint8_t value);
bool readWordBE(uint8_t address, uint8_t reg, uint16_t &value, bool sendStop = false);
bool writeWordBE(uint8_t address, uint8_t reg, uint16_t value);

} // namespace hal
} // namespace nir

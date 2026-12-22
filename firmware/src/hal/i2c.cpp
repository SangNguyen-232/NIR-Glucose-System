#include "hal/i2c.h"
#include "config/yolo_uno.h"

#include <Arduino.h>
#include <Wire.h>

namespace nir {
namespace hal {

bool beginI2c()
{
    if (!Wire.begin(sda, scl, i2cFrequencyHz)) return false;
    Wire.setTimeOut(i2cTimeoutMs);
    return true;
}

bool sdaHigh()
{
    return digitalRead(sda) == HIGH;
}

bool sclHigh()
{
    return digitalRead(scl) == HIGH;
}

const char *i2cLineError()
{
    // The MCU is the only master. Both lines must be released between transfers.
    if (!sclHigh()) return "i2c_scl_low";
    if (!sdaHigh()) return "i2c_sda_low";
    return nullptr;
}

uint8_t ping(uint8_t address)
{
    Wire.beginTransmission(address);
    return Wire.endTransmission();
}

static bool readRegister(uint8_t address, uint8_t reg, uint8_t *data, uint8_t size, bool sendStop)
{
    Wire.beginTransmission(address);
    const bool selected = Wire.write(reg) == 1;
    if (Wire.endTransmission(sendStop || !selected) != 0 || !selected) return false;
    if (Wire.requestFrom(address, size) != size) return false;
    for (uint8_t i = 0; i < size; ++i) {
        const int byte = Wire.read();
        if (byte < 0) return false;
        data[i] = static_cast<uint8_t>(byte);
    }
    return true;
}

bool readBytes(uint8_t address, uint8_t reg, uint8_t *data, uint8_t size)
{
    return readRegister(address, reg, data, size, false);
}

bool readWordBE(uint8_t address, uint8_t reg, uint16_t &value, bool sendStop)
{
    uint8_t bytes[2];
    if (!readRegister(address, reg, bytes, sizeof(bytes), sendStop)) return false;
    value = static_cast<uint16_t>((bytes[0] << 8) | bytes[1]);
    return true;
}

static bool writeRegister(uint8_t address, const uint8_t *bytes, size_t size)
{
    Wire.beginTransmission(address);
    const size_t written = Wire.write(bytes, size);
    return Wire.endTransmission() == 0 && written == size;
}

bool writeByte(uint8_t address, uint8_t reg, uint8_t value)
{
    const uint8_t bytes[] = {reg, value};
    return writeRegister(address, bytes, sizeof(bytes));
}

bool writeWordBE(uint8_t address, uint8_t reg, uint16_t value)
{
    const uint8_t bytes[] = {reg, static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value)};
    return writeRegister(address, bytes, sizeof(bytes));
}

} // namespace hal
} // namespace nir

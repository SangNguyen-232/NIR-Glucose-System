#include "hal/i2c.h"
#include "board/yolo_uno.h"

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

bool readBytes(uint8_t address, uint8_t reg, uint8_t *out, uint8_t length, bool sendStop)
{
    if (!out || !length) return false;
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(sendStop) != 0 || Wire.requestFrom(address, length) != length) return false;
    for (uint8_t i = 0; i < length; ++i)
        out[i] = Wire.read();
    return true;
}

bool readWordBE(uint8_t address, uint8_t reg, uint16_t &value, bool sendStop)
{
    uint8_t bytes[2];
    if (!readBytes(address, reg, bytes, 2, sendStop)) return false;
    value = (bytes[0] << 8) | bytes[1];
    return true;
}

bool writeByte(uint8_t address, uint8_t reg, uint8_t value)
{
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool writeWordBE(uint8_t address, uint8_t reg, uint16_t value)
{
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(static_cast<uint8_t>(value >> 8));
    Wire.write(static_cast<uint8_t>(value));
    return Wire.endTransmission() == 0;
}

} // namespace hal
} // namespace nir

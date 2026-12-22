#pragma once

#include <stdint.h>

namespace nir {

// Channel order in the firmware. Wiring and LED wavelengths require separate checks.
constexpr uint8_t ledPins[] = {18, 21}; // D9 and D10, active LOW.
constexpr uint8_t ledCount = sizeof(ledPins) / sizeof(ledPins[0]);
constexpr uint8_t statusLed = 48;
constexpr uint8_t pixelPin = 45;
constexpr uint32_t serialBaud = 115200;

// Pin assignment for I2C4 on the Yolo UNO.
constexpr uint8_t sda = 11;
constexpr uint8_t scl = 12;
constexpr uint32_t i2cFrequencyHz = 100000;
constexpr uint16_t i2cTimeoutMs = 20;
constexpr uint8_t adsAddress = 0x49; // U1 ADDR tied to 3V3.
constexpr uint8_t tmpAddress = 0x48; // J6 TMP117, ADD0 tied to GND on the module.
constexpr uint8_t tslAddress = 0x29; // J7 TSL2591, primary address.

static_assert(adsAddress != tmpAddress && adsAddress != tslAddress && tmpAddress != tslAddress,
              "Each I2C device needs a distinct address");
static_assert(ledCount == 2 && ledPins[0] != ledPins[1], "J2 requires two distinct GPIOs");
static_assert(sda != scl && ledPins[0] != sda && ledPins[0] != scl && ledPins[1] != sda && ledPins[1] != scl,
              "LED outputs must be separate from I2C");

} // namespace nir

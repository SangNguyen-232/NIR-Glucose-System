#pragma once

#include <stdint.h>

namespace nir {
namespace ads1115 {

// SBAS444E, tables 7-1 and 8-3. Single-ended, ±4.096 V, 128 SPS, single-shot.
constexpr uint16_t os = 0x8000;
constexpr uint16_t singleShot = 0x0100;
constexpr uint16_t range4096 = 0x0200;
constexpr uint16_t rate128 = 0x0080;
constexpr uint16_t comparatorOff = 0x0003;
constexpr double voltsPerCount = 4.096 / 32768;

constexpr uint16_t configFor(uint8_t input)
{
    return input <= 3 && input != 1
               ? (os | ((4 + input) << 12) | range4096 | singleShot | rate128 | comparatorOff)
               : 0;
}

constexpr int16_t decode(uint16_t word)
{
    return word < 0x8000 ? static_cast<int16_t>(word)
                         : static_cast<int16_t>(static_cast<int32_t>(word) - 65536);
}

// Only take over the reset configuration, words written by this driver or the
// AIN0 ready-pin configuration found in earlier module register logs.
enum class ConfigState { Invalid, Busy, Ready, CheckThresholds };

inline ConfigState classify(uint16_t word)
{
    const uint16_t idle = word | os;
    const bool readyPin = idle == (configFor(0) & ~comparatorOff);
    if (idle != 0x8583 && idle != configFor(0) && idle != configFor(2) && idle != configFor(3) && !readyPin)
        return ConfigState::Invalid;
    if (!(word & os)) return ConfigState::Busy;
    return readyPin ? ConfigState::CheckThresholds : ConfigState::Ready;
}

constexpr bool readyThresholds(uint16_t low, uint16_t high)
{
    return low == 0x0000 && high == 0x8000;
}

} // namespace ads1115
} // namespace nir

#pragma once

#include <stdint.h>

namespace nir {
namespace hal {

struct LedOutputs {
    bool led1On;
    bool led2On;
    bool allOff() const { return !led1On && !led2On; }
};

void initLeds();
LedOutputs readLedOutputs();
bool ledsOff();
bool disableLeds();
// Read both pins before and after asserting a channel. A failure drives both HIGH.
bool enableChannel(uint8_t channel);
bool channelMatchesPins(uint8_t channel);

} // namespace hal
} // namespace nir

#pragma once

#include <stdint.h>

namespace nir {
namespace ads1115 {

struct Registers {
    uint16_t config, lowThreshold, highThreshold, configRepeat, configStop;
};

// A null error denotes success. The optional CONFIG word aids diagnosis.
const char *checkReady(uint16_t *observedConfig = nullptr);
const char *readRegisters(Registers &out);

// ±4.096 V single input with an explicit readiness check for each read.
const char *readInput(uint8_t input, int16_t &raw, uint16_t *observedConfig = nullptr);

// ±2.048 V paired acquisition. Call checkReady() before the first conversion.
bool convert(uint8_t input, int16_t &raw);

} // namespace ads1115
} // namespace nir

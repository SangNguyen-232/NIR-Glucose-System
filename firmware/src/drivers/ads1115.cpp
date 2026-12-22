#include "drivers/ads1115.h"
#include "drivers/ads1115_format.h"
#include "config/yolo_uno.h"
#include "hal/clock.h"
#include "hal/i2c.h"

namespace nir {
namespace ads1115 {
namespace {

constexpr uint8_t conversionReg = 0x00;
constexpr uint8_t configReg = 0x01;
constexpr uint8_t lowThresholdReg = 0x02;
constexpr uint8_t highThresholdReg = 0x03;
constexpr uint16_t conversionTimeoutMs = 25;

bool readThresholds(uint16_t &low, uint16_t &high)
{
    return hal::readWordBE(adsAddress, lowThresholdReg, low) &&
           hal::readWordBE(adsAddress, highThresholdReg, high);
}

const char *convert(uint16_t config, int16_t &result, uint16_t *observed)
{
    if (!hal::writeWordBE(adsAddress, configReg, config)) return "ads1115_write";
    const uint32_t started = hal::nowMs();
    do {
        hal::waitMs(1);
        uint16_t state;
        if (!hal::readWordBE(adsAddress, configReg, state)) return "ads1115_read";
        if (observed) *observed = state;
        if ((state | os) != config) return "ads1115_config";
        if (hal::nowMs() - started >= conversionTimeoutMs) break;
        if (state & os) {
            uint16_t word;
            if (!hal::readWordBE(adsAddress, conversionReg, word)) return "ads1115_read";
            result = decode(word);
            return nullptr;
        }
    } while (hal::nowMs() - started < conversionTimeoutMs);
    return "ads1115_timeout";
}

} // namespace

const char *checkReady(uint16_t *observedConfig)
{
    if (const char *error = hal::checkDevice(adsAddress, "ads1115_missing")) return error;
    uint16_t config;
    if (!hal::readWordBE(adsAddress, configReg, config)) return "ads1115_read";
    if (observedConfig) *observedConfig = config;
    switch (classify(config)) {
        case ConfigState::Ready: return nullptr;
        case ConfigState::Busy: return "ads1115_busy";
        case ConfigState::Invalid: return "ads1115_config";
        case ConfigState::CheckThresholds: {
            uint16_t low, high;
            if (!readThresholds(low, high)) return "ads1115_read";
            return readyThresholds(low, high) ? nullptr : "ads1115_config";
        }
    }
    return "ads1115_config";
}

const char *readRegisters(Registers &out)
{
    if (const char *error = hal::checkDevice(adsAddress, "ads1115_missing")) return error;
    // Compare repeated START with STOP without writing any register data.
    if (!hal::readWordBE(adsAddress, configReg, out.config) ||
        !readThresholds(out.lowThreshold, out.highThreshold) ||
        !hal::readWordBE(adsAddress, configReg, out.configRepeat) ||
        !hal::readWordBE(adsAddress, configReg, out.configStop, true))
        return "ads1115_read";
    return nullptr;
}

const char *readInput(uint8_t input, int16_t &raw, uint16_t *observedConfig)
{
    const uint16_t config = configFor(input);
    if (!config) return "ads1115_input";
    if (const char *error = checkReady(observedConfig)) return error;
    return convert(config, raw, observedConfig);
}

} // namespace ads1115
} // namespace nir

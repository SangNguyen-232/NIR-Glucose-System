#include "drivers/ads1115.h"
#include "board/yolo_uno.h"
#include "hal/clock.h"
#include "hal/i2c.h"

namespace nir {
namespace ads1115 {
namespace {

constexpr uint8_t conversionReg = 0x00;
constexpr uint8_t configReg = 0x01;
constexpr uint8_t lowThresholdReg = 0x02;
constexpr uint8_t highThresholdReg = 0x03;
constexpr uint16_t range2048 = 0x0400;
constexpr uint16_t range4096 = 0x0200;
constexpr uint16_t adsOs = 0x8000; // Write: start. Read: idle.
constexpr uint16_t singleShot = 0x0100;
constexpr uint16_t comparatorOff = 0x0003;
constexpr uint16_t rate128 = 0x0080;
constexpr uint16_t conversionTimeoutMs = 25;

const char *checkBus()
{
    if (const char *error = hal::i2cLineError()) return error;
    const uint8_t result = hal::ping(adsAddress);
    if (result == 5) return "i2c_timeout";
    if (result != 0) return result == 2 ? "ads1115_missing" : "i2c_bus";
    return nullptr;
}

bool readThresholds(uint16_t &low, uint16_t &high)
{
    return hal::readWordBE(adsAddress, lowThresholdReg, low) &&
           hal::readWordBE(adsAddress, highThresholdReg, high);
}

bool convertAtRange(uint8_t input, int16_t &result, uint16_t pga)
{
    // MUX 4..7 selects AIN0..AIN3 against GND. U1 ALERT/RDY is not wired.
    if (input > 3) return false;
    const uint16_t config = adsOs | ((4 + input) << 12) | pga | singleShot | rate128 | comparatorOff;
    if (!hal::writeWordBE(adsAddress, configReg, config)) return false;

    const uint32_t started = hal::nowMs();
    do {
        hal::waitMs(1);
        uint16_t state, raw;
        if (!hal::readWordBE(adsAddress, configReg, state)) return false;
        if (state & adsOs) {
            if (state != config || !hal::readWordBE(adsAddress, conversionReg, raw)) return false;
            result = static_cast<int16_t>(raw);
            return true;
        }
    } while (hal::nowMs() - started < conversionTimeoutMs);
    return false;
}

} // namespace

const char *checkReady(uint16_t *observedConfig)
{
    if (const char *error = checkBus()) return error;
    // Older designs used 0x49 for a TMP117. An ACK alone cannot identify an ADS1115.
    uint16_t config;
    if (!hal::readWordBE(adsAddress, configReg, config)) return "ads1115_read";
    if (observedConfig) *observedConfig = config;
    if (config == 0xFFFF || !(config & singleShot)) return "ads1115_config";
    if ((config & comparatorOff) != comparatorOff) {
        // U1 can retain A0 single-shot with ALERT/RDY enabled across an MCU
        // reset (0xC380). Confirm the ready thresholds before taking over.
        constexpr uint16_t a0Ready = 0x4000 | range4096 | singleShot | rate128;
        if ((config & ~adsOs) != a0Ready) return "ads1115_config";
        uint16_t low, high;
        if (!readThresholds(low, high)) return "ads1115_read";
        if (low != 0x0000 || high != 0x8000) return "ads1115_config";
    }
    // A start request during a conversion is ignored. Never reuse a stale result.
    return (config & adsOs) ? nullptr : "ads1115_busy";
}

const char *readRegisters(Registers &out)
{
    if (const char *error = checkBus()) return error;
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
    if (const char *error = checkReady(observedConfig)) return error;
    return convertAtRange(input, raw, range4096) ? nullptr : "ads1115_read";
}

bool convert(uint8_t input, int16_t &raw)
{
    return convertAtRange(input, raw, range2048);
}

} // namespace ads1115
} // namespace nir

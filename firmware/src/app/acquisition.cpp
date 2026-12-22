#include "app/acquisition.h"
#include "app/led_controller.h"
#include "drivers/ads1115.h"
#include "drivers/tmp117.h"
#include "drivers/tsl2591.h"
#include "hal/clock.h"
#include "hal/i2c.h"
#include "hal/leds.h"

#include <math.h>

namespace nir {

bool begin()
{
    initLedController();
    return hal::beginI2c();
}

Devices probe()
{
    return {hal::ping(adsAddress) == 0, tmp117::present(), tsl2591::present()};
}

const char *scanBus(BusScan &scan)
{
    // Only probe ADS1115 address options and the other devices on J1.
    constexpr uint8_t candidates[] = {adsAddress, tmpAddress, 0x4A, 0x4B, tslAddress};
    static_assert(sizeof(candidates) == sizeof(scan.addresses), "Incorrect scan capacity");
    scan = {hal::sdaHigh(), hal::sclHigh(), {}, 0};
    if (activeLedPhase() || !hal::ledsOff()) return "led_test_busy";
    if (const char *error = hal::i2cLineError()) return error;
    for (uint8_t address : candidates) {
        const uint8_t result = hal::ping(address);
        if (result == 0)
            scan.addresses[scan.count++] = address;
        else if (result != 2)
            return result == 5 ? "i2c_timeout" : "i2c_bus";
    }
    return nullptr;
}

namespace {
constexpr uint16_t settleMs = 5; // Initial bench setting, still to be measured.

bool lightMatches(int ledIndex)
{
    return ledIndex < 0 ? hal::ledsOff() : hal::channelMatchesPins(ledIndex);
}

const char *readPair(Reading &reading, int ledIndex)
{
    const char *failure = ledIndex < 0 ? "ads1115_dark" : "ads1115_lit";
    if (!ads1115::convert(0, reading.opt101)) return failure;
    if (!lightMatches(ledIndex)) return gpioFault();
    return ads1115::convert(1, reading.reference) ? nullptr : failure;
}

// The caller supplies a fixed group size (8 or 100). Keep fractional counts
// and form the variance numerator exactly, even at the limits of int16_t.
static_assert(optAverageSamples >= 2 && diagnosticSamples >= 2, "Sample SD requires at least two readings");
const char *readOptStats(Opt101Stats &stats, uint8_t count, int ledIndex)
{
    int64_t sum = 0, squares = 0;
    int16_t lowest = INT16_MAX, highest = INT16_MIN;
    for (uint8_t i = 0; i < count; ++i) {
        int16_t raw;
        const char *error = ads1115::readInput(0, raw);
        if (!lightMatches(ledIndex)) return gpioFault();
        if (error) return error;
        if (raw < lowest) lowest = raw;
        if (raw > highest) highest = raw;
        sum += raw;
        squares += static_cast<int64_t>(raw) * raw;
    }
    const double variance = static_cast<double>(count * squares - sum * sum) / (count * (count - 1));
    stats = {static_cast<double>(sum) / count, sqrt(variance), lowest, highest};
    return nullptr;
}

// Use the same break-before-make and readback checks for every dark/J8/J9 sequence.
template <typename FrameType, typename Read>
const char *captureChannels(FrameType &frame, uint32_t settle, Read read)
{
    if (currentLedState() == LedState::Running) return "led_test_busy";
    if (!hal::ledsOff()) return gpioFault();
    hal::waitMs(settle);
    if (!hal::ledsOff()) return gpioFault();
    const char *darkError = read(frame.dark, -1);
    if (!hal::ledsOff()) return gpioFault();
    if (darkError) return darkError;
    for (uint8_t i = 0; i < ledCount; ++i) {
        if (!hal::enableChannel(i)) return gpioFault();
        hal::waitMs(settle);
        if (!hal::channelMatchesPins(i)) return gpioFault();
        const char *error = read(frame.lit[i], i);
        const bool valid = hal::channelMatchesPins(i);
        const bool off = hal::disableLeds();
        if (!valid || !off) return gpioFault();
        if (error) return error;
    }
    return nullptr;
}

} // namespace

const char *readOpt101(Opt101Reading &reading, uint16_t *observedConfig)
{
    if (const char *error = checkLedOutputs()) return error;
    const char *adcError = ads1115::readInput(0, reading.raw, observedConfig);
    if (const char *error = checkLedOutputs()) return error;
    return adcError;
}

const char *diagnoseAds1115(AdsDiagnostic &result)
{
    if (currentLedState() == LedState::Running) return "led_test_busy";
    if (!hal::ledsOff()) return gpioFault();
    hal::waitMs(optSettleMs);
    if (const char *error = readOptStats(result.a0, diagnosticSamples, -1)) return error;
    if (const char *error = ads1115::readInput(2, result.a2Raw)) return error;
    if (const char *error = ads1115::readInput(3, result.a3Raw)) return error;
    return hal::ledsOff() ? nullptr : gpioFault();
}

const char *captureOpt101(Opt101Frame &frame)
{
    // captureChannels controls and verifies its own temporary dark/J8/J9 sequence.
    return captureChannels(frame, optSettleMs,
                           [](Opt101Reading &reading, int) { return ads1115::readInput(0, reading.raw); });
}

const char *captureOpt101(Opt101AvgFrame &frame)
{
    return captureChannels(frame, optSettleMs, [](Opt101Stats &stats, int ledIndex) {
        return readOptStats(stats, optAverageSamples, ledIndex);
    });
}

const char *capture(Frame &frame)
{
    if (currentLedState() == LedState::Running) return "led_test_busy";
    if (!hal::ledsOff()) return gpioFault();
    // Check the TMP117 identity before writing ADC configuration: the old
    // proposal exchanged the addresses of these two parts.
    const Devices devices = probe();
    if (!devices.ads1115Ack) return "ads1115_missing";
    if (!devices.tmp117) return "tmp117_id";
    if (!devices.tsl2591) return "tsl2591_id";
    if (!tsl2591::readAmbient(frame.ch0, frame.ch1)) return "tsl2591_read";
    if (!tmp117::readTemperature(frame.temperatureC)) return "tmp117_read";
    if (!hal::ledsOff()) return gpioFault();
    if (ads1115::checkReady()) return "ads1115_dark";
    return captureChannels(frame, settleMs, readPair);
}

} // namespace nir

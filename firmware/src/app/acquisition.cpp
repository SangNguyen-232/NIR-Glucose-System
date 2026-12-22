#include "app/acquisition.h"
#include "app/commands.h"
#include "app/led_controller.h"
#include "config/app_config.h"
#include "drivers/ads1115.h"
#include "drivers/tsl2591.h"
#include "hal/clock.h"
#include "hal/i2c.h"
#include "hal/leds.h"

namespace nir {

bool begin()
{
    initLedController();
    return hal::beginI2c();
}

const char *scanBus(BusScan &scan)
{
    constexpr uint8_t candidates[] = {tslAddress, tmpAddress, adsAddress, 0x4A, 0x4B};
    static_assert(sizeof(candidates) <= sizeof(scan.addresses), "Scan buffer too small");
    scan = {hal::sdaHigh(), hal::sclHigh(), {}, 0};
    if (const char *error = hal::i2cLineError()) return error;
    for (uint8_t address : candidates) {
        const uint8_t result = hal::ping(address);
        if (result == 0)
            scan.addresses[scan.count++] = address;
        else if (const char *error = hal::probeError(result))
            return error;
    }
    return nullptr;
}

const char *readOpt101(Opt101Reading &reading, uint16_t &observedConfig)
{
    if (const char *error = checkLedOutputs()) return error;
    if (schedule().settling(hal::nowMs())) return "led_settling";
    const char *adcError = ads1115::readInput(0, reading.raw, &observedConfig);
    if (const char *error = checkLedOutputs()) return error;
    if (adcError && schedule().streaming()) {
        if (const char *fault = stopStream()) return fault;
    }
    return adcError;
}

namespace {

CapturePlan plan;
Samples samples;
Reply frame;
uint32_t phaseStart;
bool pendingEnable;

bool pinsMatch()
{
    return plan.phase() ? hal::channelMatchesPins(plan.phase() - 1) : hal::ledsOff();
}

bool finish(Reply &out, const char *error)
{
    plan.cancel();
    if (!hal::disableLeds()) error = gpioFault();
    frame.error = error;
    frame.leds = ledStatus();
    out = frame;
    return true;
}

template <typename Sample> Sample &group(OpticalFrame<Sample> &values, uint8_t phase)
{
    return phase ? values.lit[phase - 1] : values.dark;
}

} // namespace

bool capturing()
{
    return plan.active();
}

const char *startCapture(const Reply &request)
{
    if (request.command == Command::Tsl2591) {
        if (const char *error = tsl2591::startAmbient()) return error;
    }
    frame = request;
    samples = Samples{};
    pendingEnable = false;
    plan.begin(request.command);
    phaseStart = hal::nowMs();
    return nullptr;
}

const char *cancelCapture()
{
    const bool ambient = plan.active() && frame.command == Command::Tsl2591;
    plan.cancel();
    const char *fault = stopStream();
    const char *error = ambient ? tsl2591::disable() : nullptr;
    return fault ? fault : error;
}

bool pollCapture(Reply &out)
{
    if (!plan.active()) return false;
    if (frame.command == Command::Tsl2591) {
        const char *fault = checkLedOutputs();
        if (!fault && hal::nowMs() - phaseStart < tsl2591::readAfterMs) return false;
        const char *error = fault ? fault : tsl2591::readAmbient(frame.ambient);
        if (const char *failure = tsl2591::disable()) error = failure;
        if (const char *failure = checkLedOutputs()) error = failure;
        return finish(out, error);
    }
    // Return to the USB loop after the previous conversion before asserting
    // the next output. A pending Stop or disconnect can cancel in between.
    if (pendingEnable) {
        if (!hal::enableChannel(plan.phase() - 1)) return finish(out, gpioFault());
        phaseStart = hal::nowMs();
        pendingEnable = false;
        return false;
    }
    if (!pinsMatch()) return finish(out, gpioFault());
    if (hal::nowMs() - phaseStart < optSettleMs) return false;

    const uint8_t input = plan.input();
    const uint8_t phase = plan.phase();
    int16_t raw;
    const char *error = ads1115::readInput(input, raw);
    if (!pinsMatch()) return finish(out, gpioFault());
    if (error) return finish(out, error);

    if (input == 2)
        frame.diagnostic.a2Raw = raw;
    else if (input == 3)
        frame.diagnostic.a3Raw = raw;
    else if (frame.command == Command::OptMeasure)
        group(frame.optical, phase).raw = raw;
    else if (!samples.add(raw))
        return finish(out, "sample_count");

    if (!plan.advance()) return false;
    if (!hal::disableLeds()) return finish(out, gpioFault());
    if (!input && frame.command != Command::OptMeasure) {
        auto &stats = frame.command == Command::Diagnose ? frame.diagnostic.a0 : group(frame.average, phase);
        if (!samples.summarize(stats)) return finish(out, "sample_count");
        samples = Samples{};
    }
    if (!plan.active()) return finish(out, nullptr);
    pendingEnable = plan.phase() != 0;
    return false;
}

} // namespace nir

#include "app/led_controller.h"
#include "drivers/ads1115.h"
#include "hal/clock.h"
#include "hal/leds.h"

namespace nir {
namespace {
Schedule timer;
}

void initLedController()
{
    hal::initLeds();
    if (!hal::ledsOff()) gpioFault();
}

const Schedule &schedule()
{
    return timer;
}

const char *gpioFault()
{
    hal::disableLeds();
    timer.stop(false);
    return "led_gpio_readback";
}

const char *stopStream()
{
    timer.stop(hal::disableLeds());
    return timer.state() == LedState::Fault ? "led_gpio_readback" : nullptr;
}

const char *checkLedOutputs()
{
    const uint8_t phase = timer.phase();
    const bool valid = phase ? hal::channelMatchesPins(phase - 1) : hal::ledsOff();
    if (!valid) return gpioFault();
    return timer.state() == LedState::Fault ? "led_gpio_readback" : nullptr;
}

const char *startStream(bool watch)
{
    if (const char *error = checkLedOutputs()) return error;
    if (timer.state() == (watch ? LedState::Watching : LedState::Running)) return nullptr;
    if (!hal::disableLeds()) return gpioFault();
    if (const char *error = ads1115::checkReady()) {
        if (const char *fault = stopStream()) return fault;
        return error;
    }
    if (!watch && !hal::enableChannel(0)) return gpioFault();
    timer.start(hal::nowMs(), watch);
    return checkLedOutputs();
}

bool updateStream()
{
    const auto previous = timer.state();
    if (checkLedOutputs()) return previous != LedState::Fault;
    if (!timer.phaseDue(hal::nowMs())) return false;
    if (!hal::disableLeds()) {
        gpioFault();
        return true;
    }
    timer.advance(hal::nowMs());
    if (timer.phase() && !hal::enableChannel(timer.phase() - 1)) gpioFault();
    return true;
}

bool takeOpt101Slot()
{
    return timer.takeSlot(hal::nowMs());
}

} // namespace nir

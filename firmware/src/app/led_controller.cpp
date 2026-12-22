#include "app/led_controller.h"
#include "board/yolo_uno.h"
#include "hal/clock.h"
#include "hal/leds.h"

namespace nir {
namespace {

LedState ledState = LedState::Idle;
uint64_t phase = 0;
uint32_t phaseStart = 0;
constexpr uint32_t optIntervalMs = 1000;
uint32_t nextOptMs = 0;

LedState finishTest(LedState result)
{
    ledState = hal::disableLeds() ? result : LedState::Fault;
    return ledState;
}

LedState startPhase()
{
    if (!hal::enableChannel(phase % ledCount)) return finishTest(LedState::Fault);
    phaseStart = hal::nowMs();
    nextOptMs = phaseStart + optSettleMs;
    ledState = LedState::Running;
    return ledState;
}

} // namespace

void initLedController()
{
    hal::initLeds();
    ledState = hal::ledsOff() ? LedState::Idle : LedState::Fault;
    phase = 0;
    phaseStart = 0;
    nextOptMs = 0;
}

const char *gpioFault()
{
    finishTest(LedState::Fault);
    return "led_gpio_readback";
}

int activeLedPin()
{
    return ledState == LedState::Running ? ledPins[phase % ledCount] : -1;
}

uint64_t activeLedPhase()
{
    return ledState == LedState::Running ? phase + 1 : 0;
}

LedState currentLedState()
{
    return ledState;
}

LedState startLedTest()
{
    if (ledState == LedState::Running) return ledState;
    phase = 0;
    return startPhase();
}

LedState startOptWatch()
{
    if (ledState == LedState::Watching) return ledState;
    finishTest(LedState::Watching);
    nextOptMs = hal::nowMs() + optSettleMs;
    return ledState;
}

const char *checkLedOutputs()
{
    // Idle, stopped and background monitoring all require both pins HIGH.
    const bool valid =
        ledState == LedState::Running ? hal::channelMatchesPins(phase % ledCount) : hal::ledsOff();
    return valid ? nullptr : gpioFault();
}

LedState updateLedTest()
{
    if (checkLedOutputs() || ledState != LedState::Running) return ledState;
    if (static_cast<uint32_t>(hal::nowMs() - phaseStart) < ledOnMs) return ledState;

    if (!hal::disableLeds()) return finishTest(LedState::Fault);
    ++phase;
    return startPhase();
}

LedState stopLedTest()
{
    return finishTest(LedState::Stopped);
}

bool takeOpt101Slot()
{
    if (ledState != LedState::Running && ledState != LedState::Watching) return false;
    const uint32_t now = hal::nowMs();
    if (ledState == LedState::Running && now - phaseStart >= ledOnMs) return false;
    // Keep the 1 Hz schedule across hal::nowMs() wrap. Skip missed slots after
    // a long command instead of sending a burst or shifting later samples.
    const int32_t lateMs = static_cast<int32_t>(now - nextOptMs);
    if (lateMs < 0) return false;
    nextOptMs += (lateMs / optIntervalMs + 1) * optIntervalMs;
    return true;
}

} // namespace nir

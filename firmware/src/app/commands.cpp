#include "app/commands.h"
#include "app/led_controller.h"
#include "drivers/tmp117.h"
#include "hal/clock.h"
#include "hal/i2c.h"
#include "hal/leds.h"

namespace nir {
namespace {

void snapshot(Reply &reply)
{
    const auto outputs = hal::readLedOutputs();
    const uint8_t phase = schedule().phase();
    const int pin = phase ? ledPins[phase - 1] : -1;
    reply.leds = {schedule().state(), outputs.led1On, outputs.led2On, pin, phase};
    reply.optRunning = optRunning();
    reply.tslRunning = tslRunning();
}

void handleFault(Reply &reply)
{
    stopOpt();
    reply.tslError = stopTsl();
    reply.error = "led_gpio_readback";
}

const char *switchLeds(bool start)
{
    const uint8_t previous = schedule().phase();
    if (const char *error = start ? startStream() : stopStream()) return error;
    return previous == schedule().phase() ? nullptr : onLedChange();
}

void startAll(BootInfo boot, Reply &reply)
{
    reply.startupInfo = true;
    reply.bootBlinks = boot.blinks;
    if (!boot.busReady) {
        reply.error = "i2c_init";
        return;
    }
    // Retain the ADC check before automatic illumination. Only Start LED bypasses it.
    const bool alreadyMeasuringTsl = tslRunning();
    reply.error = startOpt(reply.adsConfig);
    if (!reply.error) {
        reply.error = switchLeds(true);
    } else if (schedule().streaming()) {
        reply.tslError = switchLeds(false);
    }
    if (schedule().state() == LedState::Fault) return;
    if (!alreadyMeasuringTsl) {
        if (reply.error) reply.tslError = startTsl();
        else reply.error = startTsl();
    }
    if (!hal::i2cLineError() && hal::ping(tmpAddress) == 0) {
        reply.hasTemperature = true;
        reply.temperatureError = tmp117::readTemperature(reply.temperatureC);
    }
}

} // namespace

const char *stopAll()
{
    const char *fault = stopStream();
    stopOpt();
    const char *error = stopTsl();
    return fault ? fault : error;
}

Reply ledReport()
{
    Reply reply{};
    reply.type = Report::Led;
    reply.uptimeMs = hal::nowMs();
    snapshot(reply);
    return reply;
}

void execute(Command command, BootInfo boot, Reply &reply)
{
    reply = Reply{};
    reply.type = Report::Led;
    reply.uptimeMs = hal::nowMs();
    switch (command) {
        case Command::Stop: reply.error = stopAll(); break;
        case Command::StopLed: reply.error = switchLeds(false); break;
        case Command::StopOpt: stopOpt(); break;
        case Command::StopTsl: reply.error = stopTsl(); break;
        case Command::Unknown:
            reply.type = Report::None;
            reply.error = "unknown_command";
            return;
        default:
            if (const char *fault = checkLedOutputs()) {
                reply.error = fault;
            } else if (command == Command::Start) {
                startAll(boot, reply);
            } else if (command == Command::StartLed) {
                reply.error = switchLeds(true);
            } else if (!boot.busReady) {
                reply.error = "i2c_init";
            } else if (command == Command::StartTsl) {
                reply.error = startTsl();
            } else if (!optRunning()) {
                reply.error = startOpt(reply.adsConfig);
            }
    }
    if (schedule().state() == LedState::Fault) handleFault(reply);
    snapshot(reply);
}

bool pollStream(Reply &reply)
{
    if (updateStream()) {
        reply = Reply{};
        reply.type = Report::Led;
        reply.uptimeMs = hal::nowMs();
        if (schedule().state() == LedState::Fault) handleFault(reply);
        else reply.error = onLedChange();
    } else {
        if (!pollSensors(reply)) return false;
        if (checkLedOutputs()) {
            handleFault(reply);
        } else if (reply.type == Report::Opt101 && reply.error && schedule().streaming()) {
            // An unexpected ADC failure ends illumination. An explicit Stop OPT does not.
            reply.tslError = switchLeds(false);
            if (schedule().state() == LedState::Fault) handleFault(reply);
        }
    }
    snapshot(reply);
    return true;
}

} // namespace nir

#include "app/commands.h"
#include "app/led_controller.h"
#include "drivers/tmp117.h"
#include "hal/clock.h"
#include "hal/i2c.h"
#include "hal/leds.h"

namespace nir {

LedStatus ledStatus()
{
    const auto outputs = hal::readLedOutputs();
    const uint8_t phase = schedule().phase();
    const int active = phase ? ledPins[phase - 1] : -1;
    return {schedule().state(), outputs.led1On, outputs.led2On, active, phase};
}

bool execute(Command command, BootInfo boot, Reply &reply)
{
    reply = Reply{};
    reply.command = command;
    reply.uptimeMs = hal::nowMs();
    reply.boot = boot;

    if (command == Command::Stop) {
        reply.error = capturing() ? cancelCapture() : stopStream();
    } else if (capturing()) {
        // No partial capture or invented stream status in the rejection.
        reply.command = Command::Unknown;
        reply.error = "capture_busy";
    } else if (command == Command::Unknown) {
        reply.error = "unknown_command";
    } else if (const char *fault = checkLedOutputs()) {
        reply.error = fault;
    } else if (!boot.busReady && command != Command::LedStatus) {
        reply.error = "i2c_init";
    } else if (isCapture(command)) {
        if (schedule().streaming()) {
            reply.error = "led_test_busy";
        } else {
            reply.error = startCapture(reply);
            if (!reply.error) return false;
        }
    } else {
        switch (command) {
            case Command::LedStatus: break; // Readback already checked. Keep the phase unchanged.
            case Command::Start:
            case Command::Watch: reply.error = startStream(command == Command::Watch); break;
            case Command::Opt101: reply.error = readOpt101(reply.sample, reply.registers.config); break;
            case Command::Registers: reply.error = ads1115::readRegisters(reply.registers); break;
            case Command::Tmp117:
                reply.error =
                    schedule().streaming() ? "led_test_busy" : tmp117::readTemperature(reply.temperatureC);
                break;
            case Command::Scan:
                reply.error = schedule().phase() ? "led_test_busy" : scanBus(reply.scan);
                break;
            case Command::Status:
                reply.error = hal::i2cLineError();
                if (!reply.error) {
                    const uint8_t code = hal::ping(adsAddress);
                    reply.ads1115Ack = code == 0;
                    reply.error = hal::probeError(code);
                }
                break;
            default: reply.error = "unknown_command"; break;
        }
        const bool lostAdc = (command == Command::Status && !reply.ads1115Ack) ||
                             (command == Command::Scan && !schedule().phase() &&
                              (reply.error || !reply.scan.ackAt(adsAddress)));
        if (schedule().streaming() && (lostAdc || (command == Command::Registers && reply.error))) {
            if (const char *fault = stopStream()) reply.error = fault;
        }
    }
    reply.leds = ledStatus();
    return true;
}

} // namespace nir

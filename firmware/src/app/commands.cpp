#include "app/commands.h"
#include "hal/clock.h"
#include "hal/leds.h"

namespace nir {

LedStatus ledStatus()
{
    const auto outputs = hal::readLedOutputs();
    return {currentLedState(), outputs.led1On, outputs.led2On, activeLedPin(), activeLedPhase()};
}

Reply execute(Command command, BootInfo boot)
{
    Reply reply{};
    reply.command = command;
    reply.uptimeMs = hal::nowMs();
    reply.boot = boot;
    // GPIO control, including Stop, stays available if the I2C bus failed at startup.
    switch (command) {
        case Command::Start: startLedTest(); break;
        case Command::Stop: stopLedTest(); break;
        case Command::Watch: startOptWatch(); break;
        case Command::LedStatus: updateLedTest(); break;
        case Command::Opt101:
            reply.error = boot.busReady ? readOpt101(reply.sample, &reply.registers.config) : "i2c_init";
            break;
        case Command::OptMeasure:
            reply.error = boot.busReady ? captureOpt101(reply.optical) : "i2c_init";
            break;
        case Command::OptAverage:
            reply.error = boot.busReady ? captureOpt101(reply.average) : "i2c_init";
            break;
        case Command::Diagnose:
            reply.error = boot.busReady ? diagnoseAds1115(reply.diagnostic) : "i2c_init";
            break;
        case Command::Registers:
            reply.error = boot.busReady ? ads1115::readRegisters(reply.registers) : "i2c_init";
            break;
        case Command::Scan: reply.error = boot.busReady ? scanBus(reply.scan) : "i2c_init"; break;
        case Command::Status:
            if (boot.busReady)
                reply.devices = probe();
            else
                reply.error = "i2c_init";
            break;
        case Command::Measure: reply.error = boot.busReady ? capture(reply.frame) : "i2c_init"; break;
        case Command::Unknown: reply.error = boot.busReady ? "unknown_command" : "i2c_init"; break;
    }
    reply.leds = ledStatus();
    return reply;
}

} // namespace nir

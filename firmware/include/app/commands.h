#pragma once

#include "app/acquisition.h"
#include "drivers/ads1115.h"
#include "drivers/tsl2591.h"

namespace nir {

struct BootInfo {
    bool busReady;
    uint8_t blinks;
};

struct LedStatus {
    LedState state;
    bool led1On;
    bool led2On;
    int activePin;
    uint8_t phase;

    bool allOff() const { return !led1On && !led2On; }
};

struct Reply {
    Command command;
    uint32_t uptimeMs;
    const char *error;
    LedStatus leds;
    BootInfo boot;
    bool ads1115Ack;
    float temperatureC;
    tsl2591::Ambient ambient;
    BusScan scan;
    ads1115::Registers registers;
    Opt101Reading sample;
    Opt101Frame optical;
    Opt101AvgFrame average;
    AdsDiagnostic diagnostic;
};

// False defers the response to pollCapture(). Stop drops any pending group.
bool execute(Command command, BootInfo boot, Reply &reply);
LedStatus ledStatus();

} // namespace nir

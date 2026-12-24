#pragma once

#include "app/acquisition.h"
#include "app/command.h"
#include "app/schedule.h"
#include "drivers/tsl2591.h"
#include "services/samples.h"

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
    Report type;
    uint32_t uptimeMs;
    const char *error;
    const char *tslError;
    LedStatus leds;
    bool optRunning, tslRunning;
    Opt101Reading sample;
    tsl2591::Ambient ambient;
    uint16_t adsConfig;
    bool startupInfo, hasTemperature;
    uint8_t bootBlinks;
    const char *temperatureError;
    float temperatureC;
};

void execute(Command command, BootInfo boot, Reply &reply);
const char *stopAll();
Reply ledReport();
bool pollStream(Reply &reply);

} // namespace nir

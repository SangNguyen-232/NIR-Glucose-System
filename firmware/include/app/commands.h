#pragma once

#include "app/acquisition.h"
#include "app/led_controller.h"
#include "drivers/ads1115.h"

namespace nir {

enum class Command : uint8_t {
    Start,
    Stop,
    Watch,
    LedStatus,
    Opt101,
    OptMeasure,
    OptAverage,
    Diagnose,
    Registers,
    Scan,
    Status,
    Measure,
    Unknown
};

struct BootInfo {
    bool busReady;
    uint8_t blinks;
};

struct LedStatus {
    LedState state;
    bool led1On;
    bool led2On;
    int activePin;
    uint64_t phase;

    bool allOff() const { return !led1On && !led2On; }
};

// One bounded, value-initialized reply per command. Only consume the selected
// payload on success. No JSON, heap allocation or transport in the application.
struct Reply {
    Command command;
    uint32_t uptimeMs;
    const char *error;
    LedStatus leds;
    BootInfo boot;
    Devices devices;
    BusScan scan;
    ads1115::Registers registers;
    Opt101Reading sample;
    Opt101Frame optical;
    Opt101AvgFrame average;
    AdsDiagnostic diagnostic;
    Frame frame;
};

LedStatus ledStatus();
Reply execute(Command command, BootInfo boot);

} // namespace nir

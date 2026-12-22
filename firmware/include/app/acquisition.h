#pragma once

#include "board/yolo_uno.h"

namespace nir {

struct Devices {
    bool ads1115Ack; // No device ID register on the ADS1115.
    bool tmp117;
    bool tsl2591;
};

struct Reading {
    int16_t opt101;    // AIN0, raw signed ADC counts
    int16_t reference; // AIN1, J11
};

constexpr double optVoltsPerCount = 0.000125; // ±4.096 V, 125 µV/count
constexpr uint8_t optAverageSamples = 8;
constexpr uint8_t diagnosticSamples = 100;

struct Opt101Reading {
    int16_t raw;
    double volts() const { return raw * optVoltsPerCount; }
};

struct Opt101Stats {
    double meanRaw;
    double stddevRaw; // Sample standard deviation in ADC counts.
    int16_t minRaw;
    int16_t maxRaw;
    double volts() const { return meanRaw * optVoltsPerCount; }
    bool over2V() const { return maxRaw * optVoltsPerCount > 2.0; }
};

template <typename Sample> struct OpticalFrame {
    Sample dark;
    Sample lit[ledCount]; // J8, then J9 on the same AIN0 input.
};
using Opt101Frame = OpticalFrame<Opt101Reading>;
using Opt101AvgFrame = OpticalFrame<Opt101Stats>;

struct AdsDiagnostic {
    Opt101Stats a0;
    int16_t a2Raw, a3Raw; // Both tied to GND at U1 on this PCB.
};

struct Frame {
    Reading dark;
    Reading lit[ledCount]; // Same order as ledPins.
    float temperatureC;
    uint16_t ch0;
    uint16_t ch1;
};

struct BusScan {
    bool sdaHigh, sclHigh;
    uint8_t addresses[5];
    uint8_t count;
};

// Initializes both LED GPIOs even if the I2C bus is unavailable.
bool begin();
Devices probe();
const char *scanBus(BusScan &scan);
// One J4/AIN0 sample in the current light state, independent of J6/J7.
// On ads1115_config or ads1115_busy, observedConfig holds the rejected word.
const char *readOpt101(Opt101Reading &reading, uint16_t *observedConfig = nullptr);
// Require an idle LED test. Discard the result on any non-null error.
const char *diagnoseAds1115(AdsDiagnostic &result);
const char *captureOpt101(Opt101Frame &frame);
const char *captureOpt101(Opt101AvgFrame &frame);
// Call only after begin() succeeds. Discard the frame on any non-null error.
const char *capture(Frame &frame);

} // namespace nir

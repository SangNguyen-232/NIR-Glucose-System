#pragma once

#include "app/command.h"
#include "app/schedule.h"
#include "config/app_config.h"
#include "services/samples.h"

namespace nir {

struct BusScan {
    bool sdaHigh, sclHigh;
    uint8_t addresses[5];
    uint8_t count;

    bool ackAt(uint8_t address) const
    {
        for (uint8_t i = 0; i < count; ++i)
            if (addresses[i] == address) return true;
        return false;
    }
};

template <typename Sample> struct OpticalFrame {
    Sample dark;
    Sample lit[ledCount];
};
using Opt101Frame = OpticalFrame<Opt101Reading>;
using Opt101AvgFrame = OpticalFrame<Opt101Stats>;

struct AdsDiagnostic {
    Opt101Stats a0;
    int16_t a2Raw, a3Raw;
};

// One step per completed conversion. No I/O or sampling data in this cursor.
class CapturePlan {
  public:
    bool active() const { return isCapture(kind); }
    void cancel() { kind = Command::Unknown; }
    void begin(Command command)
    {
        kind = command;
        group = 0;
        index = 0;
    }

    uint8_t phase() const { return !active() || kind == Command::Diagnose ? 0 : group; }
    uint8_t input() const { return kind == Command::Diagnose && group ? group + 1 : 0; }

    // Returns true at the end of each group, including the final one.
    bool advance()
    {
        if (!active()) return false;
        uint8_t size = 1;
        if (kind == Command::OptAverage) size = optAverageSamples;
        if (kind == Command::Diagnose && group == 0) size = diagnosticSamples;
        if (++index < size) return false;
        index = 0;
        if (kind == Command::Tsl2591 || ++group == 3) cancel(); // One ambient pair or three ADC groups.
        return true;
    }

  private:
    Command kind = Command::Unknown;
    uint8_t group = 0, index = 0;
};

struct Reply;
bool begin();
const char *scanBus(BusScan &scan);
const char *readOpt101(Opt101Reading &reading, uint16_t &observedConfig);

bool capturing();
const char *startCapture(const Reply &request);
const char *cancelCapture();
// True only on completion or error. The caller must discard interrupted groups.
bool pollCapture(Reply &out);

} // namespace nir

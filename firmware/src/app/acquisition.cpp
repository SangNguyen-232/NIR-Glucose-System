#include "app/acquisition.h"
#include "app/commands.h"
#include "app/led_controller.h"
#include "config/app_config.h"
#include "drivers/ads1115.h"
#include "drivers/tsl2591.h"
#include "hal/clock.h"
#include "hal/i2c.h"

namespace nir {
namespace {

// One clock per sensor. A delayed loop skips missed slots, including at millis() wrap.
struct SampleClock {
    bool running = false;
    uint32_t next = 0;

    bool take(uint32_t now)
    {
        const uint32_t late = now - next;
        if (!running || late >= 0x80000000u) return false;
        next += (late / sampleIntervalMs + 1) * sampleIntervalMs;
        return true;
    }
};

SampleClock opt, tsl;
tsl2591::Measurement ambient;

} // namespace

bool begin()
{
    initLedController();
    return hal::beginI2c();
}

bool optRunning() { return opt.running; }
bool tslRunning() { return tsl.running; }

const char *startOpt(uint16_t &config)
{
    // Recheck the ADC before a global Start, even after a successful Start OPT.
    if (const char *error = ads1115::checkReady(&config)) {
        stopOpt();
        return error;
    }
    if (opt.running) return nullptr;
    opt.running = true;
    opt.next = hal::nowMs() + optSettleMs;
    return nullptr;
}

void stopOpt()
{
    opt.running = false;
}

const char *startTsl()
{
    if (tsl.running) return nullptr;
    if (const char *error = ambient.start()) return error;
    tsl.running = true;
    tsl.next = hal::nowMs() + sampleIntervalMs;
    return nullptr;
}

const char *stopTsl()
{
    tsl.running = false;
    return ambient.stop();
}

const char *onLedChange()
{
    if (opt.running) opt.next = hal::nowMs() + optSettleMs;
    if (!tsl.running) return nullptr;
    if (const char *error = stopTsl()) return error;
    return startTsl();
}

bool pollSensors(Reply &out)
{
    const uint32_t now = hal::nowMs();
    if (opt.take(now)) {
        out = Reply{};
        out.type = Report::Opt101;
        out.uptimeMs = now;
        out.error = ads1115::readInput(0, out.sample.raw, &out.adsConfig);
        if (out.error) stopOpt();
        return true;
    }

    if (!tsl.running) return false;
    const char *error = nullptr;
    tsl2591::Ambient reading{};
    if (ambient.active()) {
        if (!ambient.poll(reading, error)) return false;
        if (const char *failure = ambient.stop()) error = failure;
    } else {
        if (!tsl.take(now)) return false;
        error = ambient.start();
        if (!error) return false;
    }
    if (error) tsl.running = false;
    out = Reply{};
    out.type = Report::Tsl2591;
    out.uptimeMs = now;
    out.error = error;
    out.ambient = reading;
    return true;
}

} // namespace nir

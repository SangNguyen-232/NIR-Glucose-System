#pragma once

#include "config/app_config.h"
#include "config/yolo_uno.h"

namespace nir {

enum class LedState : uint8_t { Idle, Running, Watching, Stopped, Fault };

class Schedule {
  public:
    LedState state() const { return mode; }
    uint8_t phase() const { return channelPhase; }
    bool streaming() const { return mode == LedState::Running || mode == LedState::Watching; }

    void stop(bool offConfirmed)
    {
        mode = offConfirmed ? LedState::Stopped : LedState::Fault;
        channelPhase = 0;
    }

    void start(uint32_t now, bool watch)
    {
        if (mode == LedState::Fault) return;
        const auto requested = watch ? LedState::Watching : LedState::Running;
        if (mode == requested) return;
        mode = requested;
        channelPhase = watch ? 0 : 1;
        resetClock(now);
    }

    bool phaseDue(uint32_t now) const { return mode == LedState::Running && now - began >= ledOnMs; }

    // Caller first sets both outputs HIGH and verifies readback.
    void advance(uint32_t now)
    {
        if (!phaseDue(now)) return;
        if (channelPhase == ledCount) {
            stop(true);
            return;
        }
        ++channelPhase;
        resetClock(now);
    }

    bool settling(uint32_t now) const { return streaming() && now - began < optSettleMs && first; }

    bool takeSlot(uint32_t now)
    {
        if (!streaming() || phaseDue(now)) return false;
        const uint32_t late = now - next;
        if (late >= 0x80000000u) return false; // Deadline ahead, including across millis() wrap.
        next += (late / optIntervalMs + 1) * optIntervalMs;
        first = false;
        return true;
    }

  private:
    void resetClock(uint32_t now)
    {
        began = now;
        next = now + optSettleMs;
        first = true;
    }

    LedState mode = LedState::Idle;
    uint8_t channelPhase = 0; // 0 background, 1..ledCount one pass.
    uint32_t began = 0, next = 0;
    bool first = false;
};

} // namespace nir

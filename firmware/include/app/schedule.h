#pragma once

#include "config/app_config.h"
#include "config/yolo_uno.h"

namespace nir {

enum class LedState : uint8_t { Idle, Running, Stopped, Fault };

class Schedule {
  public:
    LedState state() const { return mode; }
    uint8_t phase() const { return channelPhase; }
    bool streaming() const { return mode == LedState::Running; }

    void stop(bool offConfirmed)
    {
        mode = offConfirmed ? LedState::Stopped : LedState::Fault;
        channelPhase = 0;
    }

    void start(uint32_t now)
    {
        if (mode == LedState::Fault || streaming()) return;
        mode = LedState::Running;
        channelPhase = 1;
        began = now;
    }

    bool phaseDue(uint32_t now) const { return mode == LedState::Running && now - began >= ledOnMs; }

    // Caller first sets both outputs HIGH and verifies readback.
    void advance(uint32_t now)
    {
        if (!phaseDue(now)) return;
        channelPhase = channelPhase == ledCount ? 1 : channelPhase + 1;
        began = now;
    }

  private:
    LedState mode = LedState::Idle;
    uint8_t channelPhase = 0; // 0 when off, otherwise repeat channels 1..ledCount.
    uint32_t began = 0;
};

} // namespace nir

#pragma once

#include <stdint.h>

class SerialLink {
  public:
    enum class State : uint8_t { Disconnected, Grace, Connected };

    explicit SerialLink(uint32_t graceMs) : gracePeriodMs(graceMs) {}

    State state() const { return current; }

    template <typename Port> State update(Port &port, uint32_t now)
    {
        // HWCDC::operator bool() clears the CDC connection latch when SOF is
        // absent. During a short gap, count the outage without clearing it.
        // Once disconnected, let HWCDC probe for a new session as usual.
        const bool probe = current == State::Disconnected || port.isPlugged();
        return update(probe && static_cast<bool>(port), now);
    }

    State update(bool ready, uint32_t now)
    {
        if (ready) {
            current = State::Connected;
            return current;
        }
        if (current == State::Connected) {
            if (gracePeriodMs == 0) {
                current = State::Disconnected;
                return current;
            }
            current = State::Grace;
            droppedAtMs = now;
            return current;
        }
        if (current == State::Grace && now - droppedAtMs >= gracePeriodMs) {
            current = State::Disconnected;
        }
        return current;
    }

  private:
    uint32_t gracePeriodMs;
    uint32_t droppedAtMs = 0;
    State current = State::Disconnected;
};

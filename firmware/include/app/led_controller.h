#pragma once

#include <stdint.h>

namespace nir {

// A running test alternates channels. Watching only schedules dark samples.
constexpr uint32_t ledOnMs = 30000;
constexpr uint32_t optSettleMs = 20;
enum class LedState { Idle, Running, Watching, Stopped, Fault };

void initLedController();
const char *gpioFault();
// Check the current phase without advancing its timer during a conversion.
const char *checkLedOutputs();
int activeLedPin();        // -1 while idle
uint64_t activeLedPhase(); // One-based 30 s interval, or 0 outside a test.
LedState currentLedState();
LedState startLedTest();
LedState startOptWatch(); // Stream AIN0 with both LED outputs off.
LedState updateLedTest();
LedState stopLedTest();
// Sample once per second, starting 20 ms after each light change.
bool takeOpt101Slot();

} // namespace nir

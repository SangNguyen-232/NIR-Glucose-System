#pragma once

#include "app/schedule.h"

namespace nir {

void initLedController();
const Schedule &schedule();
const char *gpioFault();
const char *checkLedOutputs();
const char *startStream(bool watch);
const char *stopStream();
bool updateStream(); // Publish a state change when true.
bool takeOpt101Slot();

} // namespace nir

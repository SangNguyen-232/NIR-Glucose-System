#pragma once

#include "app/schedule.h"

namespace nir {

void initLedController();
const Schedule &schedule();
const char *gpioFault();
const char *checkLedOutputs();
const char *startStream();
const char *stopStream();
bool updateStream(); // Publish a state change when true.

} // namespace nir

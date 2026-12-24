#pragma once

#include <stdint.h>

namespace nir {

struct Reply;

bool begin();
bool optRunning();
bool tslRunning();
const char *startOpt(uint16_t &config);
void stopOpt();
const char *startTsl();
const char *stopTsl();
// Allow OPT101 to settle and discard an integration spanning two LED phases.
const char *onLedChange();
bool pollSensors(Reply &out);

} // namespace nir

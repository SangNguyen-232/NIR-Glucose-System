#pragma once

#include "app/commands.h"

namespace serial_protocol {

nir::Command parse(const char *command);
void send(const nir::Reply &reply);
void reportLedStatus(const nir::LedStatus &status);

} // namespace serial_protocol

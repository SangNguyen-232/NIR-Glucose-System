#pragma once

#include "app/commands.h"
#include <ArduinoJson.h>

namespace serial_protocol {

nir::Command parse(const char *command);
void encode(const nir::Reply &reply, JsonDocument &doc);

} // namespace serial_protocol

#pragma once

#include "app/commands.h"
#include <ArduinoJson.h>

namespace serial_protocol {

// Keep the cause until a status report can reach the host, even if Stop is queued.
struct LinkEvents {
    const char *resetReason;
    bool usbStopped;
    uint32_t usbStopMs;
    const char *usbStopError;
};

nir::Command parse(const char *command);
void encode(const nir::Reply &reply, JsonDocument &doc, const LinkEvents &events = {});

} // namespace serial_protocol

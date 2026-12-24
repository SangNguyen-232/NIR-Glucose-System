#pragma once

#include <stdint.h>

namespace nir {

enum class Command : uint8_t {
    Start, Stop, StartLed, StopLed, StartOpt, StopOpt, StartTsl, StopTsl, Unknown
};
enum class Report : uint8_t { None, Led, Opt101, Tsl2591 };

} // namespace nir

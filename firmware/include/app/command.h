#pragma once

#include <stdint.h>

namespace nir {

enum class Command : uint8_t {
    Start,
    Stop,
    Watch,
    LedStatus,
    Opt101,
    OptMeasure,
    OptAverage,
    Diagnose,
    Registers,
    Tmp117,
    Tsl2591,
    Scan,
    Status,
    Unknown
};

constexpr bool isCapture(Command command)
{
    return command == Command::OptMeasure || command == Command::OptAverage || command == Command::Diagnose ||
           command == Command::Tsl2591;
}

} // namespace nir

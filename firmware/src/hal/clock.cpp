#include "hal/clock.h"

#include <Arduino.h>

namespace nir {
namespace hal {

uint32_t nowMs()
{
    return millis();
}
void waitMs(uint32_t ms)
{
    delay(ms);
}

} // namespace hal
} // namespace nir

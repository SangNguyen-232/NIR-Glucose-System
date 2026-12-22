#include "drivers/tmp117.h"
#include "board/yolo_uno.h"
#include "hal/i2c.h"

namespace nir {
namespace tmp117 {

bool present()
{
    uint16_t id;
    return hal::readWordBE(tmpAddress, 0x0F, id) && (id & 0x0FFF) == 0x0117;
}

bool readTemperature(float &temperatureC)
{
    // The power-up value is invalid until the first conversion completes.
    uint16_t raw;
    if (!hal::readWordBE(tmpAddress, 0x00, raw) || raw == 0x8000) return false;
    temperatureC = static_cast<int16_t>(raw) / 128.0f;
    return true;
}

} // namespace tmp117
} // namespace nir

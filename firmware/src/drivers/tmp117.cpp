#include "drivers/tmp117.h"
#include "config/yolo_uno.h"
#include "hal/i2c.h"

namespace nir {
namespace tmp117 {

const char *readTemperature(float &temperatureC)
{
    if (const char *error = hal::checkDevice(tmpAddress, "tmp117_missing")) return error;
    uint16_t id;
    if (!hal::readWordBE(tmpAddress, 0x0F, id)) return "tmp117_read";
    if ((id & 0x0FFF) != 0x0117) return "tmp117_id"; // Upper four bits are the revision.

    uint16_t raw;
    if (!hal::readWordBE(tmpAddress, 0x00, raw)) return "tmp117_read";
    if (raw == 0x8000) return "tmp117_not_ready"; // Reset value before the first conversion.
    const int32_t counts = raw < 0x8000 ? raw : static_cast<int32_t>(raw) - 65536;
    temperatureC = counts / 128.0f;
    return nullptr;
}

} // namespace tmp117
} // namespace nir

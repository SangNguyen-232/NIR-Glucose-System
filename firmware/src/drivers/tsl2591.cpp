#include "drivers/tsl2591.h"
#include "config/yolo_uno.h"
#include "hal/i2c.h"

namespace nir {
namespace tsl2591 {
namespace {
// Normal command prefix (0xA0) with sequential register access.
constexpr uint8_t enableReg = 0xA0;
constexpr uint8_t controlReg = 0xA1;
constexpr uint8_t idReg = 0xB2;
constexpr uint8_t statusReg = 0xB3;
constexpr uint8_t channelReg = 0xB4;
} // namespace

const char *disable()
{
    return hal::writeByte(tslAddress, enableReg, 0) ? nullptr : "tsl2591_disable";
}

const char *startAmbient()
{
    if (const char *error = hal::checkDevice(tslAddress, "tsl2591_missing")) return error;
    uint8_t id;
    if (!hal::readBytes(tslAddress, idReg, &id, 1)) return "tsl2591_read";
    if (id != 0x50) return "tsl2591_id";

    // Start a fresh cycle at low gain, 100 ms. PON and AEN enable both ADCs.
    if (const char *error = disable()) return error;
    if (!hal::writeByte(tslAddress, controlReg, 0)) return "tsl2591_write";
    if (!hal::writeByte(tslAddress, enableReg, 0x03)) {
        if (const char *error = disable()) return error;
        return "tsl2591_write";
    }
    return nullptr;
}

const char *readAmbient(Ambient &result)
{
    uint8_t status;
    if (!hal::readBytes(tslAddress, statusReg, &status, 1)) return "tsl2591_read";
    if (!(status & 0x01)) return "tsl2591_not_ready"; // AVALID

    // Read both little-endian channel counts in a single I2C transfer.
    uint8_t bytes[4];
    if (!hal::readBytes(tslAddress, channelReg, bytes, sizeof(bytes))) return "tsl2591_read";
    result.ch0 = static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
    result.ch1 = static_cast<uint16_t>(bytes[2] | (bytes[3] << 8));
    return nullptr;
}

} // namespace tsl2591
} // namespace nir

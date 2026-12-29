#include "drivers/tsl2591.h"
#include "config/yolo_uno.h"
#include "hal/clock.h"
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

// J7 has no INT wire. Leave the USB loop free between checks of STATUS.AVALID.
constexpr uint32_t firstCheckMs = 120;
constexpr uint32_t retryMs = 10;
constexpr uint32_t timeoutMs = 200;

const char *readChannels(Ambient &result)
{
    // Read both little-endian channel counts in a single I2C transfer.
    uint8_t bytes[4];
    if (!hal::readBytes(tslAddress, channelReg, bytes, sizeof(bytes))) return "tsl2591_read";
    result.ch0 = static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
    result.ch1 = static_cast<uint16_t>(bytes[2] | (bytes[3] << 8));
    return nullptr;
}
} // namespace

const char *Measurement::disable()
{
    // A failed write during start() can leave J7 powered before polling begins.
    disablePending = !hal::writeByte(tslAddress, enableReg, 0);
    return disablePending ? "tsl2591_disable" : nullptr;
}

const char *Measurement::start()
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
    startedMs = hal::nowMs();
    checkAfterMs = firstCheckMs;
    return nullptr;
}

bool Measurement::poll(Ambient &result, const char *&error)
{
    const uint32_t elapsed = hal::nowMs() - startedMs;
    if (!active() || elapsed < checkAfterMs) return false;

    uint8_t status;
    if (!hal::readBytes(tslAddress, statusReg, &status, 1)) {
        error = "tsl2591_read";
    } else if (status & 0x01) {
        error = readChannels(result);
    } else if (elapsed >= timeoutMs) {
        error = "tsl2591_not_ready";
    } else {
        checkAfterMs = elapsed + retryMs;
        if (checkAfterMs > timeoutMs) checkAfterMs = timeoutMs;
        return false;
    }
    return true;
}

const char *Measurement::stop()
{
    if (!active() && !disablePending) return nullptr;
    // A failed write leaves the device state uncertain. Let a later Stop retry.
    if (const char *error = disable()) return error;
    checkAfterMs = 0;
    return nullptr;
}

} // namespace tsl2591
} // namespace nir

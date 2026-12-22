#include "drivers/tsl2591.h"
#include "board/yolo_uno.h"
#include "hal/clock.h"
#include "hal/i2c.h"

namespace nir {
namespace tsl2591 {

// Register addresses include the normal command prefix (0xA0).
constexpr uint8_t enableReg = 0xA0;
constexpr uint8_t controlReg = 0xA1;
constexpr uint8_t idReg = 0xB2;
constexpr uint8_t statusReg = 0xB3;
constexpr uint8_t ch0Reg = 0xB4;
constexpr uint8_t ch1Reg = 0xB6;

bool present()
{
    uint8_t id;
    return hal::readBytes(tslAddress, idReg, &id, 1) && id == 0x50;
}

bool readAmbient(uint16_t &ch0, uint16_t &ch1)
{
    // Force a fresh 100 ms, low-gain integration with both LED channels off.
    if (!hal::writeByte(tslAddress, enableReg, 0) || !hal::writeByte(tslAddress, controlReg, 0) ||
        !hal::writeByte(tslAddress, enableReg, 3))
        return false;

    uint8_t status, full[2], ir[2];
    hal::waitMs(120);
    const bool valid = hal::readBytes(tslAddress, statusReg, &status, 1) && (status & 1) &&
                       hal::readBytes(tslAddress, ch0Reg, full, 2) &&
                       hal::readBytes(tslAddress, ch1Reg, ir, 2);
    // Disable the sensor even on a failed status or channel read.
    if (!hal::writeByte(tslAddress, enableReg, 0) || !valid) return false;
    ch0 = full[0] | (full[1] << 8);
    ch1 = ir[0] | (ir[1] << 8);
    return true;
}

} // namespace tsl2591
} // namespace nir

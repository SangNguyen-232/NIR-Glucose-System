// Run the real command, acquisition, driver and JSON code against simulated peripherals.
#include "app/commands.h"
#include "hal/clock.h"
#include "hal/i2c.h"
#include "hal/leds.h"
#include "protocol/serial_protocol.h"
#include "protocol/serial_command_buffer.h"
#include "protocol/serial_link.h"

#include <cassert>
#include <cstring>
#include <string>

namespace {
uint32_t now;
bool ledFault, adcPresent;
int active = -1;
uint16_t adcConfig = 0x8583;
int reads[4], probes[128];
bool tmpPresent;
struct Sensor {
    uint8_t ack = 0;
    uint8_t id = 0x50;
    uint8_t control = 0x12;
    bool enabled = false;
    bool ready = true;
    bool failRead = false;
    bool failDisable = false;
    uint8_t data[4] = {0x34, 0x12, 0x78, 0x56};
} sensor;
} // namespace

namespace nir {
namespace hal {
uint32_t nowMs() { return now; }
void waitMs(uint32_t) { assert(adcPresent); ++now; }
bool beginI2c() { return true; }
bool sdaHigh() { return true; }
bool sclHigh() { return true; }
const char *i2cLineError() { return nullptr; }
void initLeds() {}
LedOutputs readLedOutputs() { return {ledFault || active == 0, active == 1}; }
bool ledsOff() { return !ledFault && active == -1; }
bool disableLeds() { active = -1; return ledsOff(); }
bool enableChannel(uint8_t channel)
{
    assert(ledsOff() && channel < 2);
    active = channel;
    return true;
}
bool channelMatchesPins(uint8_t channel) { return active == channel && !ledFault; }
bool readWordBE(uint8_t addr, uint8_t reg, uint16_t &value, bool)
{
    if (addr == 0x48 && tmpPresent) {
        value = reg == 0x0F ? 0x0117 : 3200;
        return true;
    }
    if (!adcPresent || addr != 0x49) return false;
    if (reg == 0) {
        const unsigned input = (adcConfig >> 12) & 3;
        assert(input != 1);
        ++reads[input];
        value = input ? 0 : (active + 2) * 100;
    } else {
        value = reg == 1 ? adcConfig : reg == 2 ? 0x8000 : 0x7FFF;
    }
    return true;
}
bool writeWordBE(uint8_t addr, uint8_t reg, uint16_t value)
{
    if (!adcPresent || addr != 0x49 || reg != 1) return false;
    adcConfig = value;
    return true;
}

uint8_t ping(uint8_t addr)
{
    ++probes[addr];
    if (addr == 0x29) return sensor.ack;
    if (addr == 0x49 && adcPresent) return 0;
    if (addr == 0x48 && tmpPresent) return 0;
    return 2;
}

bool writeByte(uint8_t addr, uint8_t reg, uint8_t value)
{
    assert(addr == 0x29 && sensor.id == 0x50 && sensor.ack == 0);
    if (reg == 0xA1) {
        assert(!sensor.enabled);
        sensor.control = value;
        return true;
    }
    assert(reg == 0xA0 && (value == 0 || value == 3));
    if (!value && sensor.failDisable) return false;
    sensor.enabled = value == 3;
    return true;
}

bool readBytes(uint8_t addr, uint8_t reg, uint8_t *dst, uint8_t size)
{
    assert(addr == 0x29 && sensor.ack == 0);
    if (reg == 0xB2 && size == 1) {
        *dst = sensor.id;
        return true;
    }
    assert(sensor.enabled && sensor.control == 0);
    if (reg == 0xB3 && size == 1) {
        *dst = sensor.ready ? 1 : 0;
        return true;
    }
    assert(reg == 0xB4 && size == 4 && sensor.ready);
    if (sensor.failRead) return false;
    std::memcpy(dst, sensor.data, size);
    return true;
}
} // namespace hal
} // namespace nir

namespace {
JsonDocument encoded(const nir::Reply &reply)
{
    JsonDocument doc;
    serial_protocol::encode(reply, doc);
    std::string line;
    serializeJson(doc, line);
    assert(!doc.overflowed() && !deserializeJson(doc, line));
    return doc;
}

JsonDocument command(const char *text, bool busReady = true)
{
    nir::Reply reply;
    nir::execute(serial_protocol::parse(text), {busReady, 0}, reply);
    return encoded(reply);
}

JsonDocument poll(uint32_t elapsed)
{
    now += elapsed;
    nir::Reply reply;
    if (nir::pollStream(reply)) return encoded(reply);
    return JsonDocument{};
}

void checkState(const JsonDocument &state, int led, bool opt, bool tsl)
{
    assert(state["phase"] == led && active == led - 1);
    assert(state["all_off"] == (led == 0));
    assert(state["opt_running"].is<bool>() && state["opt_running"] == opt);
    assert(state["tsl_running"].is<bool>() && state["tsl_running"] == tsl);
}

void commandsAndLedOnly()
{
    sensor.ack = 2;
    const char *invalid[] = {"Watch", "Avg", "ledtest", "ledstatus", "scan", "opt101", "tsl2591",
                             "led", "StartX", "Start LED1", "Stop OPT TSL", "Start OPTX", "StopX", ""};
    for (auto text : invalid) assert(command(text)["error"] == "unknown_command");
    assert(active == -1);
    SerialCommandBuffer input;
    for (const char *p = "  sTaRt\t  Led   "; *p; ++p) assert(!input.push(*p));
    const auto led = command(input.push('\r'), false);
    assert(!input.push('\n'));
    checkState(led, 1, false, false);
    assert(led["active_gpio"] == 18);
    assert(poll(29999).isNull());
    checkState(command("Start LED"), 1, false, false);
    checkState(poll(1), 2, false, false);
    for (int i = 0; i < 3; ++i) {
        assert(poll(29999).isNull() && active == 1);
        checkState(poll(1), 1, false, false);
        checkState(poll(30000), 2, false, false);
    }
    assert(probes[0x49] == 0 && probes[0x29] == 0 && reads[0] == 0);
    // Stop is dispatched before the scheduler, even exactly at a phase deadline.
    now += 30000;
    checkState(command("Stop LED"), 0, false, false);
    assert(poll(0).isNull() && poll(60000).isNull() && active == -1);
    checkState(command("Start LED"), 1, false, false);
    checkState(command("stop led", false), 0, false, false);
    assert(command("Start OPT", false)["error"] == "i2c_init");
    assert(command("Start TSL", false)["error"] == "i2c_init");
    checkState(command("Stop", false), 0, false, false);
}

void optOnly()
{
    adcPresent = true;
    const int other = probes[0x29];
    now = 0xFFFFFFF8u;
    checkState(command("start opt"), 0, true, false);
    assert(poll(19).isNull());
    const auto reading = poll(1);
    assert(reading["type"] == "opt101" && reading["raw"] == 100 && reading["all_off"] == true);
    assert(poll(998).isNull());
    checkState(command("Start OPT"), 0, true, false);
    assert(poll(1)["raw"] == 100);
    checkState(command("Stop OPT"), 0, false, false);
    assert(poll(2000).isNull() && probes[0x29] == other);
}

void tslOnly()
{
    adcPresent = false;
    sensor = Sensor{};
    const int other = probes[0x49];
    now = 0xFFFFFFC0;
    checkState(command("Start TSL"), 0, false, true);
    assert(poll(119).isNull() && sensor.enabled);
    checkState(command("start tsl"), 0, false, true);
    const auto first = poll(1);
    assert(first["type"] == "tsl2591" && first["all_off"] == true);
    assert(first["ambient_ch0"] == 0x1234 && first["ambient_ch1"] == 0x5678);
    assert(!sensor.enabled && poll(879).isNull());
    sensor.data[0] = 0x44;
    assert(poll(1).isNull() && sensor.enabled);
    assert(poll(120)["ambient_ch0"] == 0x1244);
    checkState(command("Stop TSL"), 0, false, false);
    assert(poll(2000).isNull() && !sensor.enabled && probes[0x49] == other);
}

void tslReadinessAndFaults()
{
    sensor = Sensor{};
    sensor.ready = false;
    checkState(command("Start TSL"), 0, false, true);
    assert(poll(120).isNull() && sensor.enabled);
    sensor.ready = true;
    assert(poll(9).isNull());
    assert(poll(1)["ambient_ch1"] == 0x5678);
    sensor.ready = false;
    assert(poll(870).isNull() && sensor.enabled);
    assert(poll(120).isNull() && poll(79).isNull());
    const auto timeout = poll(1);
    assert(timeout["error"] == "tsl2591_not_ready" && timeout["ambient_ch0"].isNull());
    assert(!sensor.enabled && poll(2000).isNull());

    sensor = Sensor{};
    sensor.data[0] = 0xFE;
    sensor.data[1] = 0x8F;
    command("Start TSL");
    assert(poll(120)["saturated"] == false);
    sensor.data[0] = 0xFF;
    assert(poll(880).isNull());
    const auto atLimit = poll(120);
    assert(atLimit["ambient_ch0"] == 36863 && atLimit["saturated"] == true);
    sensor.data[1] = 0;
    sensor.data[2] = sensor.data[3] = 0xFF;
    assert(poll(880).isNull());
    assert(poll(120)["saturated"] == true);
    sensor.ack = 2;
    const auto missing = poll(880);
    assert(missing["error"] == "tsl2591_missing" && missing["ambient_ch0"].isNull());
    sensor.ack = 0;
    sensor.id = 0x51;
    assert(command("Start TSL")["error"] == "tsl2591_id");
    assert(!sensor.enabled);

    sensor = Sensor{};
    sensor.failRead = true;
    command("Start TSL");
    const auto readError = poll(120);
    assert(readError["error"] == "tsl2591_read" && readError["ambient_ch1"].isNull());
    assert(!sensor.enabled);
    sensor.failRead = false;
    command("Start TSL");
    sensor.failDisable = true;
    const auto disableError = poll(120);
    assert(disableError["error"] == "tsl2591_disable" && disableError["ambient_ch0"].isNull());
    sensor.failDisable = false;
    checkState(command("Stop TSL"), 0, false, false);
    assert(!sensor.enabled);
    command("Start TSL");
    assert(poll(50).isNull() && sensor.enabled);
    checkState(command("Stop TSL"), 0, false, false);
    assert(!sensor.enabled && poll(2000).isNull());

    // An earlier session can leave the sensor powered. If the initial disable
    // fails before an integration starts, Stop must still retry that write.
    sensor = Sensor{};
    sensor.enabled = sensor.failDisable = true;
    assert(command("Start TSL")["error"] == "tsl2591_disable");
    assert(command("Stop TSL")["error"] == "tsl2591_disable");
    sensor.failDisable = false;
    assert(command("Stop")["error"].isNull());
    assert(!sensor.enabled);
}

void independentStops()
{
    sensor = Sensor{};
    adcPresent = true;
    checkState(command("Start"), 1, true, true);
    assert(sensor.enabled);
    checkState(command("Stop TSL"), 1, true, false);
    assert(!sensor.enabled);
    assert(poll(20)["raw"] == 200);
    assert(poll(100).isNull());
    checkState(command("Start TSL"), 1, true, true);
    const int before = reads[0];
    checkState(command("Stop OPT"), 1, false, true);
    assert(poll(120)["ambient_ch1"] == 0x5678);
    assert(poll(880).isNull() && sensor.enabled);
    assert(reads[0] == before);
    checkState(command("Start OPT"), 1, true, true);
    checkState(command("Stop LED"), 0, true, true);
    assert(poll(19).isNull());
    assert(poll(1)["raw"] == 100);
    const auto light = poll(99);
    assert(light["type"] == "tsl2591" && light["phase"] == 0);
    checkState(command("Start LED"), 1, true, true);
    assert(command("Stop EXTRA")["error"] == "unknown_command" && active == 0);
    checkState(command("Stop"), 0, false, false);
    assert(!sensor.enabled && poll(60001).isNull());
}

void continuousGlobalCycles()
{
    sensor = Sensor{};
    adcPresent = tmpPresent = true;
    now = 0xFFFFF000;
    const uint32_t began = now;
    const auto start = command("Start");
    checkState(start, 1, true, true);
    assert(start["temperature_c"] == 25.0);
    for (int interval = 0; interval < 6; ++interval) {
        const int led = interval % 2;
        for (int i = 0; i < 30; ++i) {
            now = began + interval * 30000 + i * 1000;
            if (i) assert(poll(0).isNull());
            if (i == 5) checkState(command("START"), led + 1, true, true);
            assert(poll(19).isNull());
            const auto opt = poll(1);
            assert(opt["phase"] == led + 1 && opt["raw"] == (led + 2) * 100);
            const auto tsl = poll(99);
            assert(tsl["phase"] == led + 1 && tsl["ambient_ch0"] == 0x1234);
        }
        now = began + (interval + 1) * 30000;
        const auto changed = poll(0);
        checkState(changed, led == 0 ? 2 : 1, true, true);
        assert(changed["state"] == "running" && changed["cycles"] == 0);
    }
    assert(poll(20)["raw"] == 200);
    assert(poll(99)["ambient_ch0"] == 0x1234);
    checkState(command("Stop LED"), 0, true, true);
    assert(poll(20)["raw"] == 100);
    assert(poll(99)["ambient_ch0"] == 0x1234);
    checkState(command("Stop"), 0, false, false);
    assert(!sensor.enabled && poll(10000).isNull());
    tmpPresent = false;
}

void isolatedFailures()
{
    sensor = Sensor{};
    adcPresent = true;
    checkState(command("Start OPT"), 0, true, false);
    adcPresent = false;
    const auto unplugged = command("Start");
    assert(unplugged["error"] == "ads1115_missing");
    checkState(unplugged, 0, false, true);
    checkState(command("Stop"), 0, false, false);

    adcPresent = true;
    checkState(command("Start"), 1, true, true);
    adcPresent = false;
    const auto lostOpt = poll(20);
    assert(lostOpt["error"] == "ads1115_missing" && lostOpt["raw"].isNull());
    checkState(lostOpt, 0, false, true);
    assert(poll(120)["ambient_ch0"] == 0x1234);
    checkState(command("Stop"), 0, false, false);
    const auto missing = command("Start");
    assert(missing["error"] == "ads1115_missing");
    checkState(missing, 0, false, true);
    checkState(command("Start LED"), 1, false, true);
    assert(command("Start OPT")["error"] == "ads1115_missing" && active == 0);
    assert(poll(120)["ambient_ch0"] == 0x1234);
    checkState(command("Stop"), 0, false, false);

    adcPresent = true;
    sensor.ack = 2;
    const auto noTsl = command("Start");
    assert(noTsl["error"] == "tsl2591_missing");
    checkState(noTsl, 1, true, false);
    assert(poll(20)["raw"] == 200);
    sensor = Sensor{};
    checkState(command("Start TSL"), 1, true, true);
    sensor.failRead = true;
    assert(poll(120)["error"] == "tsl2591_read");
    assert(poll(879)["raw"] == 200);
    sensor.failRead = false;
    checkState(command("Start TSL"), 1, true, true);
    ledFault = true;
    assert(poll(1)["error"] == "led_gpio_readback" && !sensor.enabled && active == -1);
    ledFault = false;
    assert(command("Start LED")["error"] == "led_gpio_readback");
    checkState(command("Stop"), 0, false, false);
}

void usbDisconnectGrace()
{
    SerialLink link(nir::usbDisconnectGraceMs);
    assert(link.state() == SerialLink::State::Disconnected);
    assert(link.update(false, 10) == SerialLink::State::Disconnected);
    assert(link.update(true, 20) == SerialLink::State::Connected);

    // Transient HWCDC SOF/TX blips must stay in Grace and recover cleanly.
    assert(link.update(false, 1000) == SerialLink::State::Grace);
    assert(link.update(false, 1000 + nir::usbDisconnectGraceMs - 1) == SerialLink::State::Grace);
    assert(link.update(true, 1000 + nir::usbDisconnectGraceMs) == SerialLink::State::Connected);

    // Sustained disconnect past the grace window transitions to Disconnected, across millis() wrap.
    const uint32_t dropAt = 0xFFFFFE00u;
    assert(link.update(false, dropAt) == SerialLink::State::Grace);
    assert(link.update(false, dropAt + nir::usbDisconnectGraceMs - 1) == SerialLink::State::Grace);
    assert(link.update(false, dropAt + nir::usbDisconnectGraceMs) == SerialLink::State::Disconnected);
    assert(link.update(false, dropAt + nir::usbDisconnectGraceMs + 500) == SerialLink::State::Disconnected);
    assert(link.update(true, dropAt + nir::usbDisconnectGraceMs + 501) == SerialLink::State::Connected);
}

void usbFrameGapDuringAcquisition()
{
    // Arduino-ESP32 2.0.17 HWCDC clears the CDC latch when queried without SOF.
    // Only a later USB interrupt sets it again, even after frames have resumed.
    struct Port {
        bool frames = true;
        bool connected = true;
        bool isPlugged() const { return frames; }
        operator bool()
        {
            if (!frames) connected = false;
            return connected;
        }
    } port;
    using State = SerialLink::State;
    SerialLink link(1000);
    assert(link.update(port, 11870) == State::Connected);
    port.frames = false;
    assert(link.update(port, 32000) == State::Grace);
    port.frames = true;
    assert(link.update(port, 32002) == State::Connected);
    assert(link.update(port, 33000) == State::Connected);

    // A lost CDC session must still time out, even if USB frames keep arriving.
    port.connected = false;
    assert(link.update(port, 34000) == State::Grace);
    assert(link.update(port, 35000) == State::Disconnected);
    port.connected = true;
    assert(link.update(port, 36000) == State::Connected);
    port.frames = false;
    assert(link.update(port, 37000) == State::Grace);
    assert(link.update(port, 38000) == State::Disconnected);
}

void linkEventsOnStatus()
{
    JsonDocument doc;
    const auto report = nir::ledReport();
    serial_protocol::encode(report, doc, {"brownout", false, 0, nullptr});
    assert(doc["reset_reason"] == "brownout" && doc["usb_stop_ms"].isNull());

    // Stopping at the exact millis() rollover is different from no USB stop.
    const serial_protocol::LinkEvents stopped{nullptr, true, 0, "tsl2591_disable"};
    serial_protocol::encode(report, doc, stopped);
    assert(doc["usb_stop_ms"].is<uint32_t>() && doc["usb_stop_ms"] == 0);
    assert(doc["usb_stop_error"] == "tsl2591_disable" && doc["reset_reason"].isNull());
    serial_protocol::encode(report, doc);
    assert(doc["usb_stop_ms"].isNull() && doc["usb_stop_error"].isNull());
}
} // namespace

int main()
{
    assert(nir::begin());
    const auto boot = encoded(nir::ledReport());
    checkState(boot, 0, false, false);
    assert(boot["state"] == "idle" && boot["gpio_ok"] == true && !sensor.enabled);
    commandsAndLedOnly();
    optOnly();
    tslOnly();
    tslReadinessAndFaults();
    independentStops();
    continuousGlobalCycles();
    isolatedFailures();
    usbDisconnectGrace();
    usbFrameGapDuringAcquisition();
    linkEventsOnStatus();
}

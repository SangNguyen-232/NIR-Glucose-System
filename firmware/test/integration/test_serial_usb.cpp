// Drive the firmware through its real Arduino entry points and parse the USB bytes with ArduinoJson.
#include "Arduino.h"
#include <Wire.h>
#include <ArduinoJson.h>

#ifdef NDEBUG
#error "The USB integration test requires assertions."
#endif

void setup();
void loop();
UsbSerial Serial;
TwoWire Wire;

static uint32_t now;
static uint8_t level[49];
static unsigned activations;

uint32_t millis()
{
    return now;
}
void delay(uint32_t ms)
{
    now += ms;
}
void pinMode(uint8_t, uint8_t mode)
{
    assert(mode == OUTPUT);
}

static bool dark()
{
    return level[18] == HIGH && level[21] == HIGH;
}

void digitalWrite(uint8_t pin, uint8_t value)
{
    assert(pin == 18 || pin == 21 || pin == 48);
    if (pin != 48 && value == LOW) {
        assert(dark());
        ++activations;
    }
    level[pin] = value;
}

int digitalRead(uint8_t pin)
{
    assert(pin < sizeof(level));
    return pin == 11 || pin == 12 ? HIGH : level[pin];
}

// Only model the registers needed for the USB contract. The host suite tests bus timing.
static uint8_t device, tx[3], rx[2];
static size_t sent, position;
static uint16_t config = 0x8583;
static bool failLitRead;
static bool loseLedDuringRead;

bool TwoWire::begin(int sda, int scl, uint32_t hz)
{
    return sda == 11 && scl == 12 && hz == 100000;
}

void TwoWire::setTimeOut(uint16_t)
{
}

void TwoWire::beginTransmission(uint8_t address)
{
    device = address;
    sent = 0;
}

size_t TwoWire::write(uint8_t byte)
{
    assert(sent < sizeof(tx));
    tx[sent++] = byte;
    return 1;
}

uint8_t TwoWire::endTransmission(bool)
{
    if (device == 0x49 && sent == 3) config = (tx[1] << 8) | tx[2];
    return device == 0x49 || device == 0x48 || device == 0x29 ? 0 : 2;
}

size_t TwoWire::requestFrom(uint8_t address, size_t count)
{
    assert(device == address && sent == 1 && count <= sizeof(rx));
    position = 0;
    const uint8_t reg = tx[0];
    uint16_t value = 0;
    if (device == 0x49) {
        if (reg == 0) {
            if (failLitRead && !dark()) return 0;
            const int16_t a0 = dark() ? 8 : (level[18] == LOW ? 1008 : -8);
            const int16_t channels[] = {a0, 16, -2, 3};
            value = channels[(config >> 12) & 3];
            if (loseLedDuringRead) level[18] = HIGH;
        } else {
            value = reg == 1 ? config : (reg == 2 ? 0x8000 : 0x7FFF);
        }
    } else if (device == 0x48) {
        value = reg == 0x0F ? 0x0117 : 3201;
    } else {
        switch (reg) {
            case 0xB2: value = 0x50; break;
            case 0xB3: value = 1; break;
            case 0xB4: value = 0x1234; break;
            case 0xB6: value = 0x5678; break;
            default: return 0;
        }
    }
    const bool littleEndian = device == 0x29; // TSL2591
    rx[littleEndian ? 0 : 1] = value & 255;
    rx[littleEndian ? 1 : 0] = value >> 8;
    return count;
}

int TwoWire::read()
{
    assert(position < sizeof(rx));
    return rx[position++];
}

static JsonDocument readReport()
{
    // Each step below expects exactly one complete line, including error paths.
    assert(!Serial.output.empty() && Serial.output.find('\n') == Serial.output.size() - 1);
    JsonDocument doc;
    assert(!deserializeJson(doc, Serial.output));
    assert(doc.is<JsonObject>() && doc["uptime_ms"].is<uint32_t>());
    Serial.output.clear();
    return doc;
}

static JsonDocument step(const std::string &bytes = "")
{
    Serial.input += bytes;
    loop();
    return readReport();
}

static JsonDocument stepWithJunkInput()
{
    // The firmware must still service GPIO and timers before consuming all 100 bytes.
    auto report = step(std::string(100, 'x'));
    assert(Serial.available() == 100 - 64);
    assert(step("\n")["error"] == "unknown_command" && Serial.available() == 0);
    return report;
}

static void checkCommands()
{
    const auto boot = readReport();
    assert(boot["type"] == "led_test" && boot["state"] == "idle" && boot["all_off"] == true);
    assert(dark() && activations == 0);
    const auto status = step("status\r\n");
    assert(status["boot_blinks"] == 3 && status["led_count"] == 2);
    assert(status["led_gpio"][0] == 18 && status["led_gpio"][1] == 21);
    assert(status["ads1115_ack"] == true && status["tmp117"] == true && status["tsl2591"] == true);
    const auto scan = step("scan\n");
    assert(scan["addresses"].size() == 3 && scan["addresses"][0] == "0x49");
    assert(step("Start                 \n")["error"] == "unknown_command");
    assert(step(std::string("Start\0bad\n", 10))["error"] == "unknown_command");
    assert(dark() && activations == 0);
}

static void checkStreaming()
{
    Serial.input = "Sta";
    loop();
    assert(Serial.output.empty() && dark());
    const uint32_t started = now;
    const auto first = step("rt\n");
    assert(first["state"] == "running" && first["phase"] == 1 && first["active_gpio"] == 18);
    assert(step("measure\n")["error"] == "led_test_busy");
    now = started + 19;
    loop();
    assert(Serial.output.empty());
    now = started + 20;
    const auto sample = step();
    assert(sample["type"] == "opt101" && sample["raw"] == 1008 && sample["led1"] == "ON");
    now = started + 1020;
    assert(step()["raw"] == 1008);
    now = started + 30000;
    const auto second = stepWithJunkInput();
    assert(second["phase"] == 2 && second["active_gpio"] == 21 && second["led1"] == "OFF");

    // Stop is already in the USB queue when the next phase is due. No short pulse is allowed.
    const unsigned beforeStop = activations;
    now = started + 60000;
    const auto stopped = step("sToP\n");
    assert(stopped["state"] == "stopped" && stopped["all_off"] == true && stopped["phase"] == 0);
    assert(dark() && activations == beforeStop);
    assert(step("optwatch\n")["state"] == "watching");
    now += 20;
    assert(step()["raw"] == 8 && dark());
    assert(step("Stop\n")["state"] == "stopped");

    assert(step("ledtest\n")["phase"] == 1);
    level[18] = HIGH; // Simulate an unexpected GPIO readback while LED1 is requested.
    const auto fault = stepWithJunkInput();
    assert(fault["state"] == "fault" && fault["error"] == "led_gpio_readback" && dark());
    assert(step("Stop\n")["state"] == "stopped");
    assert(step("ledstatus\n")["all_off"] == true);
}

static void checkSampleReadback()
{
    // A lost LED before a manual read or during a periodic conversion invalidates the sample.
    for (const bool duringRead : {true, false}) {
        assert(step("Start\n")["active_gpio"] == 18);
        loseLedDuringRead = duringRead;
        if (duringRead)
            now += 20;
        else
            level[18] = HIGH;
        const auto sample = step(duringRead ? "" : "opt101\n");
        loseLedDuringRead = false;
        assert(sample["type"] == "opt101" && sample["error"] == "led_gpio_readback");
        assert(sample["raw"].isNull() && sample["voltage_v"].isNull() && dark());
        assert(step("ledstatus\n")["state"] == "fault");
        assert(step("Stop\n")["state"] == "stopped");
    }
}

static void checkMeasurements()
{
    const auto opt = step("optmeasure\n");
    assert(opt["type"] == "opt_measure" && opt["dark"]["raw"] == 8);
    assert(opt["led1"]["delta_v"] == 0.125 && opt["led2"]["raw"] == -8 && dark());
    const auto avg = step("optavg\n");
    assert(avg["samples"] == 8 && avg["led1"]["mean_raw"] == 1008 && avg["led2"]["stddev_raw"] == 0);
    const auto adc = step("ads1115\n");
    assert(adc["samples"] == 100 && adc["a2_raw"] == -2 && adc["a3_raw"] == 3);
    const auto frame = step("measure\n");
    assert(frame["type"] == "nir_raw" && frame["temperature_c"] == 25.0078125);
    assert(frame["ambient_ch0"] == 0x1234 && frame["ambient_ch1"] == 0x5678);
    assert(frame["dark"]["reference"] == 16 && frame["led1_940"]["opt101"] == 1008);
    assert(frame["led2_850"]["opt101"] == -8 && dark());

    failLitRead = true;
    const auto failed = step("optavg\n");
    assert(failed["error"] == "ads1115_read" && failed["all_off"] == true && dark());
    assert(failed["dark"].isNull() && failed["led1"].isNull() && failed["led2"].isNull());
    failLitRead = false;
    config = 0xFFFF;
    const auto invalid = step("opt101\n");
    assert(invalid["error"] == "ads1115_config" && invalid["ads_config"] == "0xFFFF");
    assert(invalid["raw"].isNull() && invalid["voltage_v"].isNull());
    assert(step("adsregs\n")["config"] == "0xFFFF");
}

int main()
{
    setup();
    checkCommands();
    checkStreaming();
    checkSampleReadback();
    checkMeasurements();
}

#include "protocol/serial_protocol.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace serial_protocol {

static void sendReport(const JsonDocument &doc)
{
    if (doc.overflowed()) {
        Serial.println(F("{\"error\":\"json_memory\"}"));
        return;
    }
    serializeJson(doc, Serial);
    Serial.println();
}

static void addReading(JsonObject out, const nir::Reading &reading)
{
    out["opt101"] = reading.opt101;
    out["reference"] = reading.reference;
}

static void addLedConfig(JsonDocument &doc)
{
    doc["led_count"] = nir::ledCount;
    for (uint8_t pin : nir::ledPins)
        doc["led_gpio"].add(pin);
}

static void addLedStatus(JsonDocument &doc, const nir::LedStatus &outputs)
{
    doc["led1"] = outputs.led1On ? "ON" : "OFF";
    doc["led2"] = outputs.led2On ? "ON" : "OFF";
    doc["all_off"] = outputs.allOff();
}

static void addLedReport(JsonDocument &doc, const nir::LedStatus &status)
{
    const auto state = status.state;
    doc["type"] = "led_test";
    addLedStatus(doc, status);
    addLedConfig(doc);
    doc["on_ms"] = nir::ledOnMs;
    doc["cycles"] = 0; // No cycle limit.
    doc["phase"] = status.phase;
    doc["active_gpio"] = status.activePin;
    doc["gpio_ok"] = state != nir::LedState::Fault;
    switch (state) {
        case nir::LedState::Idle: doc["state"] = "idle"; break;
        case nir::LedState::Running: doc["state"] = "running"; break;
        case nir::LedState::Watching: doc["state"] = "watching"; break;
        case nir::LedState::Stopped: doc["state"] = "stopped"; break;
        case nir::LedState::Fault:
            doc["state"] = "fault";
            doc["error"] = "led_gpio_readback";
            break;
    }
}

void reportLedStatus(const nir::LedStatus &status)
{
    JsonDocument doc;
    doc["uptime_ms"] = millis();
    addLedReport(doc, status);
    sendReport(doc);
}

static void addOptReading(JsonObject out, const nir::Opt101Reading &reading)
{
    out["raw"] = reading.raw;
    out["voltage_v"] = reading.volts();
}

static void addOptReading(JsonObject out, const nir::Opt101Stats &stats)
{
    out["mean_raw"] = stats.meanRaw;
    out["voltage_v"] = stats.volts();
    out["min_raw"] = stats.minRaw;
    out["max_raw"] = stats.maxRaw;
    out["stddev_raw"] = stats.stddevRaw;
    out["over_2v"] = stats.over2V();
}

template <typename Sample> static void addOptFrame(JsonDocument &doc, const nir::OpticalFrame<Sample> &frame)
{
    addOptReading(doc["dark"].to<JsonObject>(), frame.dark);
    for (uint8_t i = 0; i < nir::ledCount; ++i) {
        JsonObject lit = doc[i == 0 ? "led1" : "led2"].to<JsonObject>();
        addOptReading(lit, frame.lit[i]);
        lit["delta_v"] = frame.lit[i].volts() - frame.dark.volts();
    }
}

static void addHexWord(JsonDocument &doc, const char *key, uint16_t value)
{
    char hex[7];
    snprintf(hex, sizeof(hex), "0x%04X", static_cast<unsigned>(value));
    doc[key] = hex;
}

static void addOpt101(JsonDocument &doc, const nir::Reply &reply)
{
    doc["type"] = "opt101";
    doc["phase"] = reply.leds.phase;
    addLedStatus(doc, reply.leds);
    if (!reply.error)
        addOptReading(doc.as<JsonObject>(), reply.sample);
    else if (strcmp(reply.error, "ads1115_config") == 0 || strcmp(reply.error, "ads1115_busy") == 0)
        addHexWord(doc, "ads_config", reply.registers.config);
}

static void addScan(JsonDocument &doc, const nir::BusScan &scan)
{
    doc["type"] = "i2c_scan";
    doc["sda_gpio"] = nir::sda;
    doc["scl_gpio"] = nir::scl;
    doc["sda_level"] = static_cast<int>(scan.sdaHigh);
    doc["scl_level"] = static_cast<int>(scan.sclHigh);
    JsonArray devices = doc["addresses"].to<JsonArray>();
    for (uint8_t i = 0; i < scan.count; ++i) {
        char hex[5];
        snprintf(hex, sizeof(hex), "0x%02X", static_cast<unsigned>(scan.addresses[i]));
        devices.add(hex);
    }
}

nir::Command parse(const char *command)
{
    using nir::Command;
    if (strcasecmp(command, "Stop") == 0) return Command::Stop;
    if (strcasecmp(command, "optwatch") == 0) return Command::Watch;
    if (strcasecmp(command, "Start") == 0 || strcmp(command, "ledtest") == 0) return Command::Start;
    if (strcmp(command, "ledstatus") == 0) return Command::LedStatus;
    if (strcasecmp(command, "opt101") == 0) return Command::Opt101;
    if (strcasecmp(command, "optmeasure") == 0) return Command::OptMeasure;
    if (strcasecmp(command, "optavg") == 0) return Command::OptAverage;
    if (strcasecmp(command, "ads1115") == 0) return Command::Diagnose;
    if (strcasecmp(command, "adsregs") == 0) return Command::Registers;
    if (strcmp(command, "scan") == 0) return Command::Scan;
    if (strcmp(command, "status") == 0) return Command::Status;
    if (strcmp(command, "measure") == 0) return Command::Measure;
    return Command::Unknown;
}

void send(const nir::Reply &reply)
{
    using nir::Command;
    JsonDocument doc;
    char temperature[16];
    doc["uptime_ms"] = reply.uptimeMs;
    if (reply.error) doc["error"] = reply.error;
    switch (reply.command) {
        case Command::Start:
        case Command::Stop:
        case Command::LedStatus:
        case Command::Watch: addLedReport(doc, reply.leds); break;
        case Command::Opt101: addOpt101(doc, reply); break;
        case Command::OptMeasure:
            doc["type"] = "opt_measure";
            doc["all_off"] = reply.leds.allOff();
            if (!reply.error) addOptFrame(doc, reply.optical);
            break;
        case Command::OptAverage:
            doc["type"] = "opt_avg";
            doc["samples"] = nir::optAverageSamples;
            doc["all_off"] = reply.leds.allOff();
            if (!reply.error) addOptFrame(doc, reply.average);
            break;
        case Command::Diagnose:
            doc["type"] = "ads1115";
            doc["all_off"] = reply.leds.allOff();
            if (!reply.error) {
                doc["samples"] = nir::diagnosticSamples;
                addOptReading(doc["a0"].to<JsonObject>(), reply.diagnostic.a0);
                doc["a2_raw"] = reply.diagnostic.a2Raw;
                doc["a3_raw"] = reply.diagnostic.a3Raw;
            }
            break;
        case Command::Registers: {
            if (!reply.boot.busReady) break;
            doc["type"] = "ads_regs";
            addLedStatus(doc, reply.leds);
            if (reply.error) break;
            const auto &regs = reply.registers;
            addHexWord(doc, "config", regs.config);
            addHexWord(doc, "config_repeat", regs.configRepeat);
            addHexWord(doc, "config_stop", regs.configStop);
            addHexWord(doc, "lo_thresh", regs.lowThreshold);
            addHexWord(doc, "hi_thresh", regs.highThreshold);
            break;
        }
        case Command::Scan:
            if (reply.boot.busReady && (!reply.error || strcmp(reply.error, "led_test_busy") != 0))
                addScan(doc, reply.scan);
            break;
        case Command::Status:
            if (reply.error) break;
            doc["type"] = "status";
            addLedStatus(doc, reply.leds);
            doc["boot_blinks"] = reply.boot.blinks;
            doc["ads1115_ack"] = reply.devices.ads1115Ack;
            doc["tmp117"] = reply.devices.tmp117;
            doc["tsl2591"] = reply.devices.tsl2591;
            doc["sda_gpio"] = nir::sda;
            doc["scl_gpio"] = nir::scl;
            addLedConfig(doc);
            break;
        case Command::Measure: {
            if (reply.error) break;
            const auto &frame = reply.frame;
            doc["type"] = "nir_raw";
            addLedConfig(doc);
            // Seven decimal places preserve every 1/128 degree TMP117 step.
            snprintf(temperature, sizeof(temperature), "%.7f", static_cast<double>(frame.temperatureC));
            doc["temperature_c"] = serialized(temperature);
            doc["ambient_ch0"] = frame.ch0;
            doc["ambient_ch1"] = frame.ch1;
            addReading(doc["dark"].to<JsonObject>(), frame.dark);
            addReading(doc["led1_940"].to<JsonObject>(), frame.lit[0]);
            addReading(doc["led2_850"].to<JsonObject>(), frame.lit[1]);
            break;
        }
        case Command::Unknown: break;
    }
    sendReport(doc);
}

} // namespace serial_protocol

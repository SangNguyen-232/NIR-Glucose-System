#include "protocol/serial_protocol.h"
#include "config/app_config.h"
#include "config/yolo_uno.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

namespace serial_protocol {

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
    doc["cycles"] = 0; // No cycle limit. The LED state indicates whether the schedule is active.
    doc["phase"] = status.phase;
    doc["active_gpio"] = status.activePin;
    doc["gpio_ok"] = state != nir::LedState::Fault;
    switch (state) {
        case nir::LedState::Idle: doc["state"] = "idle"; break;
        case nir::LedState::Running: doc["state"] = "running"; break;
        case nir::LedState::Stopped: doc["state"] = "stopped"; break;
        case nir::LedState::Fault:
            doc["state"] = "fault";
            doc["error"] = "led_gpio_readback";
            break;
    }
}

static void addHexWord(JsonDocument &doc, const char *key, uint16_t value)
{
    char hex[7];
    snprintf(hex, sizeof(hex), "0x%04X", static_cast<unsigned>(value));
    doc[key] = hex;
}

nir::Command parse(const char *command)
{
    using nir::Command;
    const bool start = strncasecmp(command, "Start", 5) == 0;
    if (!start && strncasecmp(command, "Stop", 4) != 0) return Command::Unknown;
    const char *group = command + (start ? 5 : 4);
    if (!*group) return start ? Command::Start : Command::Stop;
    if (*group != ' ' && *group != '\t') return Command::Unknown;
    group += strspn(group, " \t");
    if (strcasecmp(group, "LED") == 0) return start ? Command::StartLed : Command::StopLed;
    if (strcasecmp(group, "OPT") == 0) return start ? Command::StartOpt : Command::StopOpt;
    if (strcasecmp(group, "TSL") == 0) return start ? Command::StartTsl : Command::StopTsl;
    return Command::Unknown;
}

void encode(const nir::Reply &reply, JsonDocument &doc, const LinkEvents &events)
{
    using nir::Report;
    doc.clear();
    doc["uptime_ms"] = reply.uptimeMs;
    if (reply.error) doc["error"] = reply.error;
    if (reply.type == Report::None) return;
    doc["opt_running"] = reply.optRunning;
    doc["tsl_running"] = reply.tslRunning;
    if (reply.tslError) doc["tsl_error"] = reply.tslError;

    if (reply.type == Report::Led) {
        addLedReport(doc, reply.leds);
        if (events.resetReason) doc["reset_reason"] = events.resetReason;
        if (events.usbStopped) doc["usb_stop_ms"] = events.usbStopMs;
        if (events.usbStopError) doc["usb_stop_error"] = events.usbStopError;
        if (reply.adsConfig) addHexWord(doc, "ads_config", reply.adsConfig);
        if (reply.startupInfo) {
            doc["boot_blinks"] = reply.bootBlinks;
            doc["sda_gpio"] = nir::sda;
            doc["scl_gpio"] = nir::scl;
            if (reply.temperatureError) doc["temperature_error"] = reply.temperatureError;
            else if (reply.hasTemperature) doc["temperature_c"] = reply.temperatureC;
        }
        return;
    }

    doc["phase"] = reply.leds.phase;
    addLedStatus(doc, reply.leds);
    if (reply.type == Report::Opt101) {
        doc["type"] = "opt101";
        if (!reply.error) {
            doc["raw"] = reply.sample.raw;
            doc["voltage_v"] = reply.sample.volts();
        } else if (reply.adsConfig) {
            addHexWord(doc, "ads_config", reply.adsConfig);
        }
    } else if (reply.type == Report::Tsl2591) {
        doc["type"] = "tsl2591";
        if (!reply.error) {
            doc["ambient_ch0"] = reply.ambient.ch0;
            doc["ambient_ch1"] = reply.ambient.ch1;
            doc["saturated"] = reply.ambient.saturated();
        }
    }
}

} // namespace serial_protocol

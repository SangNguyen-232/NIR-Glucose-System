#include <Arduino.h>

#include "app/commands.h"
#include "app/led_controller.h"
#include "bsp/startup.h"
#include "config/app_config.h"
#include "config/yolo_uno.h"
#include "hal/clock.h"
#include "protocol/serial_command_buffer.h"
#include "protocol/serial_link.h"
#include "protocol/serial_protocol.h"

namespace {
nir::BootInfo boot;
SerialCommandBuffer input;
SerialLink usbLink(nir::usbDisconnectGraceMs);
serial_protocol::LinkEvents linkEvents{};
bool initialReportPending = true;

void sendReply(const nir::Reply &reply)
{
    JsonDocument doc;
    serial_protocol::encode(reply, doc, linkEvents);
    if (doc.overflowed()) {
        if (nir::schedule().streaming() || nir::optRunning() || nir::tslRunning()) nir::stopAll();
        Serial.println(F("{\"error\":\"json_memory\"}"));
        return;
    }
    // Send each JSON line in one write to avoid byte-by-byte HWCDC FIFO flushes.
    char buffer[512];
    const size_t needed = measureJson(doc);
    if (needed + 2 <= sizeof(buffer)) {
        serializeJson(doc, buffer, sizeof(buffer));
        buffer[needed] = '\r';
        buffer[needed + 1] = '\n';
        if (Serial.write(reinterpret_cast<const uint8_t *>(buffer), needed + 2) != needed + 2) return;
    } else {
        serializeJson(doc, Serial);
        Serial.println();
    }
    if (reply.type == nir::Report::Led) linkEvents = {};
}

void dispatch(nir::Command command)
{
    nir::Reply reply;
    nir::execute(command, boot, reply);
    sendReply(reply);
}
} // namespace

void setup()
{
    boot.busReady = nir::begin();
    linkEvents.resetReason = nir::resetReason();
    nir::darkenPixel();
    Serial.setTxBufferSize(512);
    Serial.begin(nir::serialBaud);
    boot.blinks = nir::blinkAtStartup();
}

void loop()
{
    const auto linkState = usbLink.update(Serial, nir::hal::nowMs());
    if (linkState != SerialLink::State::Connected) {
        if (linkState == SerialLink::State::Disconnected) {
            initialReportPending = true;
            input = SerialCommandBuffer{};
            if (nir::schedule().streaming() || nir::optRunning() || nir::tslRunning()) {
                linkEvents.usbStopped = true;
                linkEvents.usbStopMs = nir::hal::nowMs();
                linkEvents.usbStopError = nir::stopAll();
            }
            nir::checkLedOutputs();
            // A USB bus reset may leave bytes in the hardware CDC RX queue.
            for (int queued = Serial.available(); queued > 0; --queued)
                Serial.read();
        } else {
            const bool wasFault = nir::schedule().state() == nir::LedState::Fault;
            if (nir::checkLedOutputs()) {
                nir::stopOpt();
                nir::stopTsl();
                if (!wasFault) initialReportPending = true;
            }
        }
        delay(1);
        return;
    }

    // CDC may connect long after setup. A queued Stop already requests the state.
    if (initialReportPending) {
        initialReportPending = false;
        if (!Serial.available()) sendReply(nir::ledReport());
    }

    // Bound RX work and handle one complete command before the next ADC conversion.
    constexpr uint8_t rxBudget = 64;
    for (uint8_t i = 0; i < rxBudget && Serial.available() > 0; ++i) {
        if (const char *line = input.push(Serial.read())) {
            dispatch(serial_protocol::parse(line));
            break;
        }
    }
    nir::Reply completed;
    if (nir::pollStream(completed)) sendReply(completed);
    delay(1);
}

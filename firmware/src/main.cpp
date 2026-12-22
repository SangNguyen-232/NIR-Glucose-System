#include <Arduino.h>

#include "app/commands.h"
#include "app/led_controller.h"
#include "bsp/startup.h"
#include "config/yolo_uno.h"
#include "protocol/serial_command_buffer.h"
#include "protocol/serial_protocol.h"

namespace {
nir::BootInfo boot;
SerialCommandBuffer input;

void sendReply(const nir::Reply &reply)
{
    JsonDocument doc;
    serial_protocol::encode(reply, doc);
    if (doc.overflowed()) {
        if (nir::capturing()) nir::cancelCapture();
        if (nir::schedule().streaming()) nir::stopStream();
        Serial.println(F("{\"error\":\"json_memory\"}"));
        return;
    }
    serializeJson(doc, Serial);
    Serial.println();
}

void dispatch(nir::Command command)
{
    nir::Reply reply;
    if (nir::execute(command, boot, reply)) sendReply(reply);
}
} // namespace

void setup()
{
    boot.busReady = nir::begin();
    nir::darkenPixel();
    Serial.begin(nir::serialBaud);
    boot.blinks = nir::blinkAtStartup();
    if (Serial && !Serial.available()) dispatch(nir::Command::LedStatus);
}

void loop()
{
    if (!Serial) {
        input = SerialCommandBuffer{};
        if (nir::capturing()) nir::cancelCapture();
        if (nir::schedule().streaming()) nir::stopStream();
        nir::checkLedOutputs();
        // A USB bus reset may leave bytes in the hardware CDC RX queue.
        for (int queued = Serial.available(); queued > 0; --queued)
            Serial.read();
        delay(1);
        return;
    }

    // Bound RX work and handle one complete command before the next ADC conversion.
    constexpr uint8_t rxBudget = 64;
    for (uint8_t i = 0; i < rxBudget && Serial.available() > 0; ++i) {
        if (const char *line = input.push(Serial.read())) {
            dispatch(serial_protocol::parse(line));
            break;
        }
    }
    if (nir::capturing()) {
        nir::Reply completed;
        if (nir::pollCapture(completed)) sendReply(completed);
    } else {
        if (nir::updateStream()) dispatch(nir::Command::LedStatus);
        if (nir::takeOpt101Slot()) dispatch(nir::Command::Opt101);
    }
    delay(1);
}

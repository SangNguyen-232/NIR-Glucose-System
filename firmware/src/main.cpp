#include <Arduino.h>

#include "app/acquisition.h"
#include "app/commands.h"
#include "app/led_controller.h"
#include "board/startup.h"
#include "board/yolo_uno.h"
#include "protocol/serial_command_buffer.h"
#include "protocol/serial_protocol.h"

namespace {
nir::BootInfo boot;
} // namespace

void setup()
{
    boot.busReady = nir::begin();
    nir::darkenPixel();
    Serial.begin(nir::serialBaud);
    boot.blinks = nir::blinkAtStartup();
    // Stay idle until Start. PlatformIO requests ledstatus when the port opens.
    if (Serial && !Serial.available()) serial_protocol::send(nir::execute(nir::Command::LedStatus, boot));
}

void loop()
{
    static SerialCommandBuffer input;
    // A queued Stop at the 30 s boundary must win over starting the next LED.
    // Bound junk input so the LED readback and phase timers still run.
    constexpr uint8_t rxBudget = 64;
    for (uint8_t i = 0; i < rxBudget && Serial.available(); ++i) {
        if (const char *command = input.push(Serial.read())) {
            serial_protocol::send(nir::execute(serial_protocol::parse(command), boot));
            break;
        }
    }
    const int previousPin = nir::activeLedPin();
    const auto previousState = nir::currentLedState();
    const auto state = nir::updateLedTest();
    if ((previousPin != nir::activeLedPin() || previousState != state) && Serial)
        serial_protocol::reportLedStatus(nir::ledStatus());
    if (nir::takeOpt101Slot() && Serial) serial_protocol::send(nir::execute(nir::Command::Opt101, boot));
    delay(1);
}

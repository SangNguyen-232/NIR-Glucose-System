#include "bsp/startup.h"
#include "config/yolo_uno.h"

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <esp_system.h>

namespace nir {

const char *resetReason()
{
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON: return "power_on";
        case ESP_RST_EXT: return "external";
        case ESP_RST_SW: return "software";
        case ESP_RST_PANIC: return "panic";
        case ESP_RST_INT_WDT: return "interrupt_watchdog";
        case ESP_RST_TASK_WDT: return "task_watchdog";
        case ESP_RST_WDT: return "watchdog";
        case ESP_RST_DEEPSLEEP: return "deep_sleep";
        case ESP_RST_BROWNOUT: return "brownout";
        case ESP_RST_SDIO: return "sdio";
        default: return "unknown";
    }
}

void darkenPixel()
{
    static Adafruit_NeoPixel pixel(1, pixelPin, NEO_GRB + NEO_KHZ800);
    pixel.begin();
    pixel.clear();
    pixel.show();
}

uint8_t blinkAtStartup()
{
    uint8_t bootBlinks = 0;
    digitalWrite(statusLed, LOW);
    pinMode(statusLed, OUTPUT);
    for (uint8_t i = 0; i < 3; ++i) {
        digitalWrite(statusLed, HIGH);
        delay(150);
        const bool wasHigh = digitalRead(statusLed) == HIGH;
        digitalWrite(statusLed, LOW);
        delay(150);
        if (wasHigh && digitalRead(statusLed) == LOW) ++bootBlinks;
    }
    return bootBlinks;
}

} // namespace nir

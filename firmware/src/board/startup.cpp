#include "board/startup.h"
#include "board/yolo_uno.h"

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

namespace nir {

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

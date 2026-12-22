#include "hal/leds.h"
#include "config/yolo_uno.h"

#include <Arduino.h>

namespace nir {
namespace hal {

void initLeds()
{
    for (uint8_t pin : ledPins) {
        digitalWrite(pin, HIGH);
        pinMode(pin, OUTPUT);
        digitalWrite(pin, HIGH);
    }
}

LedOutputs readLedOutputs()
{
    return {digitalRead(ledPins[0]) == LOW, digitalRead(ledPins[1]) == LOW};
}

bool ledsOff()
{
    return readLedOutputs().allOff();
}

bool disableLeds()
{
    for (uint8_t pin : ledPins)
        digitalWrite(pin, HIGH);
    return ledsOff();
}

bool channelMatchesPins(uint8_t channel)
{
    return channel < ledCount && digitalRead(ledPins[channel]) == LOW &&
           digitalRead(ledPins[1 - channel]) == HIGH;
}

bool enableChannel(uint8_t channel)
{
    if (channel < ledCount && ledsOff()) {
        digitalWrite(ledPins[channel], LOW);
        if (channelMatchesPins(channel)) return true;
    }
    disableLeds();
    return false;
}

} // namespace hal
} // namespace nir

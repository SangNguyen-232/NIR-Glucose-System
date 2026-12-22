#pragma once
#include "Arduino.h"

struct TwoWire {
    bool begin(int sda, int scl, uint32_t hz);
    void setTimeOut(uint16_t ms);
    void beginTransmission(uint8_t address);
    size_t write(uint8_t byte);
    uint8_t endTransmission(bool stop = true);
    size_t requestFrom(uint8_t address, size_t count);
    int read();
};
extern TwoWire Wire;

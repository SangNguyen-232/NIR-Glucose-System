#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr uint8_t LOW = 0, HIGH = 1, OUTPUT = 3;
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);
uint32_t millis();
void delay(uint32_t ms);

#pragma once

constexpr int NEO_GRB = 0, NEO_KHZ800 = 0;
struct Adafruit_NeoPixel {
    Adafruit_NeoPixel(int, int, int) {}
    void begin() {}
    void clear() {}
    void show() {}
};

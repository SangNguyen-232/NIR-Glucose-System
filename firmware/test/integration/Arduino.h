#pragma once

#include "../host/Arduino.h"
#include <cassert>
#include <string>

#define F(text) text

struct UsbSerial {
    std::string input, output;
    void begin(unsigned baud) { assert(baud == 115200); }
    explicit operator bool() const { return true; }
    int available() const { return static_cast<int>(input.size()); }
    int read()
    {
        assert(!input.empty());
        const unsigned char byte = input.front();
        input.erase(0, 1);
        return byte;
    }
    size_t write(uint8_t byte)
    {
        output += static_cast<char>(byte);
        return 1;
    }
    size_t write(const uint8_t *bytes, size_t length)
    {
        output.append(reinterpret_cast<const char *>(bytes), length);
        return length;
    }
    void println(const char *line = "")
    {
        output += line;
        output += '\n';
    }
};
extern UsbSerial Serial;

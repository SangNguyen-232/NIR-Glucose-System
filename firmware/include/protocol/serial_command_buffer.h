#pragma once

#include <stddef.h>

class SerialCommandBuffer {
  public:
    // The returned line remains valid until the next character is received.
    const char *push(int c)
    {
        if (c == '\r' || c == '\n') {
            if (used == sizeof(line)) {
                used = 0;
                return ""; // Report a malformed command, never run its prefix.
            }
            while (used && line[used - 1] == ' ')
                --used;
            if (!used) return nullptr;
            line[used] = '\0';
            used = 0;
            return line;
        }
        if (used == sizeof(line)) return nullptr; // Discard until end of line.
        if (c == '\b' || c == 127) {
            if (used) --used;
            return nullptr;
        }
        if (c == '\t') c = ' ';
        if (!used && c == ' ') return nullptr;
        if (c < 32 || c > 126 || used >= sizeof(line) - 1) {
            used = sizeof(line);
        } else {
            line[used++] = static_cast<char>(c);
        }
        return nullptr;
    }

  private:
    char line[16];
    size_t used = 0;
};

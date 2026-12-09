#pragma once

#include <stddef.h>
#include <stdint.h>

// Stand-in for the Arduino Wire library. The IDE uses the real header.

struct TwoWire {  // NOLINT(readability-identifier-naming)
  void begin() {}
  void beginTransmission(uint8_t) {}              // NOLINT(readability-identifier-naming)
  size_t write(uint8_t) { return 1; }
  uint8_t endTransmission() { return 0; }          // NOLINT(readability-identifier-naming)
  uint8_t endTransmission(bool) { return 0; }      // NOLINT(readability-identifier-naming)
  uint8_t requestFrom(uint8_t, uint8_t quantity) {  // NOLINT(readability-identifier-naming)
    return quantity;
  }
  int read() { return 0; }
};

static TwoWire Wire;  // NOLINT(readability-identifier-naming)

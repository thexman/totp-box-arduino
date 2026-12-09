#pragma once

#include <stdint.h>

// Stand-in for the Arduino software serial port. The IDE uses the real header.

struct SoftwareSerial {  // NOLINT(readability-identifier-naming)
  SoftwareSerial(uint8_t, uint8_t) {}  // NOLINT(readability-identifier-naming)
  void begin(unsigned long) {}
  void listen() {}
  int available() { return 0; }
  int read() { return -1; }
};

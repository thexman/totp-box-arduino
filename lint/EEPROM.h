#pragma once

#include <stdint.h>

// Stand-in so `make lint` can parse memory.cpp. The Arduino IDE uses the real header.

struct EEPROMClass {  // NOLINT(readability-identifier-naming)
  int length() const {
    return 1024;
  }
  // NOLINTNEXTLINE(readability-identifier-naming)
  uint8_t read(int) const {
    return 0;
  }
  // NOLINTNEXTLINE(readability-identifier-naming)
  void update(int, uint8_t) {}
};

static EEPROMClass EEPROM;  // NOLINT(readability-identifier-naming)

#pragma once

#include <stdint.h>

// Stand-in so `make lint` can parse the sketch. The Arduino IDE uses the real header.

#define PROGMEM

// NOLINTNEXTLINE(readability-identifier-naming)
inline uint8_t pgm_read_byte(const uint8_t* address) {
  return *address;
}

class __FlashStringHelper;  // NOLINT(readability-identifier-naming)

// NOLINTNEXTLINE(readability-identifier-naming)
inline const __FlashStringHelper* F(const char* text) {
  return reinterpret_cast<const __FlashStringHelper*>(text);
}

inline uint32_t millis() {
  return 0;
}

inline void delay(uint32_t) {}

#ifndef INPUT
#define INPUT 0
#endif
#ifndef OUTPUT
#define OUTPUT 1
#endif
#ifndef INPUT_PULLUP
#define INPUT_PULLUP 2
#endif
#ifndef LOW
#define LOW 0
#endif
#ifndef HIGH
#define HIGH 1
#endif
#ifndef HEX
#define HEX 16
#endif

// NOLINTNEXTLINE(readability-identifier-naming)
inline void pinMode(uint8_t, uint8_t) {}
// NOLINTNEXTLINE(readability-identifier-naming)
inline void digitalWrite(uint8_t, uint8_t) {}
// NOLINTNEXTLINE(readability-identifier-naming)
inline int digitalRead(uint8_t) {
  return HIGH;
}

struct HardwareSerial {  // NOLINT(readability-identifier-naming)
  void begin(unsigned long) {}
  template <typename T>
  void print(T) {}
  template <typename T, typename U>
  void print(T, U) {}
  template <typename T>
  void println(T) {}
  template <typename T, typename U>
  void println(T, U) {}
  void println() {}
};

static HardwareSerial Serial;  // NOLINT(readability-identifier-naming)

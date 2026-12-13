#pragma once

#include <stdint.h>

// String and table bytes live in flash on AVR and in normal memory on the PC.
// readFlashByte is the one read that works in both builds.
#if defined(ARDUINO)
#include <avr/pgmspace.h>

inline uint8_t readFlashByte(const char* address) {
  return pgm_read_byte(reinterpret_cast<const uint8_t*>(address));
}
#else
#define PROGMEM
#define PSTR(text) (text)

inline uint8_t readFlashByte(const char* address) {
  return (uint8_t)*address;
}
#endif

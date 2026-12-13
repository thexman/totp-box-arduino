#pragma once

#include <stddef.h>
#include <stdint.h>

// Character and string helpers used by TOTP and otpauth parsing.
class Text {
 public:
  static bool inRange(char c, char lowerBound, char upperBound);
  static char upperAscii(char c);
  static char lowerAscii(char c);
  static bool equalsCi(const char* text, size_t length, const char* literal);
  // literal is a PSTR / PROGMEM string. On the PC that is an ordinary string.
  static bool equalsFlashCi(const char* text, size_t length, const char* literal);
  static bool copyFlash(const char* literal, char* dest, size_t destLen);
  static int hexValue(char c);
  static bool copy(const char* text, char* dest, size_t destLen);
  static bool trimLeadingSpaces(char* text);
  static bool parseU64(const char* text, size_t length, uint64_t* out);
  static const char* skipUntil(const char* text, const char* stops);
};

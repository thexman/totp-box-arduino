#include "text.h"

#include "flash.h"

bool Text::inRange(char c, char lowerBound, char upperBound) {
  return c >= lowerBound && c <= upperBound;
}

char Text::upperAscii(char c) {
  if (inRange(c, 'a', 'z')) {
    return (char)(c - 'a' + 'A');
  }
  return c;
}

char Text::lowerAscii(char c) {
  if (inRange(c, 'A', 'Z')) {
    return (char)(c - 'A' + 'a');
  }
  return c;
}

bool Text::equalsCi(const char* text, size_t length, const char* literal) {
  size_t i = 0;
  while (literal[i] != '\0') {
    if (i >= length || lowerAscii(text[i]) != literal[i]) {
      return false;
    }
    i++;
  }
  return i == length;
}

bool Text::equalsFlashCi(const char* text, size_t length, const char* literal) {
  if (text == 0 || literal == 0) {
    return false;
  }
  size_t i = 0;
  while (true) {
    char expected = (char)readFlashByte(literal + i);
    if (expected == '\0') {
      return i == length;
    }
    if (i >= length || lowerAscii(text[i]) != expected) {
      return false;
    }
    i++;
  }
}

bool Text::copyFlash(const char* literal, char* dest, size_t destLen) {
  if (literal == 0 || dest == 0 || destLen == 0) {
    return false;
  }
  size_t i = 0;
  while (i + 1 < destLen) {
    char c = (char)readFlashByte(literal + i);
    dest[i] = c;
    if (c == '\0') {
      return true;
    }
    i++;
  }
  dest[destLen - 1] = '\0';
  return false;
}

int Text::hexValue(char c) {
  if (inRange(c, '0', '9')) {
    return c - '0';
  }
  c = upperAscii(c);
  if (inRange(c, 'A', 'F')) {
    return c - 'A' + 10;
  }
  return -1;
}

bool Text::copy(const char* text, char* dest, size_t destLen) {
  size_t length = 0;
  while (text[length] != '\0') {
    length++;
  }
  if (length + 1 > destLen) {
    return false;
  }
  for (size_t i = 0; i <= length; i++) {
    dest[i] = text[i];
  }
  return true;
}

bool Text::trimLeadingSpaces(char* text) {
  size_t start = 0;
  while (text[start] == ' ') {
    start++;
  }
  if (text[start] == '\0') {
    return false;
  }
  if (start == 0) {
    return true;
  }
  size_t j = 0;
  while (text[start + j] != '\0') {
    text[j] = text[start + j];
    j++;
  }
  text[j] = '\0';
  return true;
}

bool Text::parseU64(const char* text, size_t length, uint64_t* out) {
  if (length == 0) {
    return false;
  }
  uint64_t value = 0;
  for (size_t i = 0; i < length; i++) {
    if (!inRange(text[i], '0', '9')) {
      return false;
    }
    uint64_t digit = (uint64_t)(text[i] - '0');
    if (value > (UINT64_MAX - digit) / 10) {
      return false;
    }
    value = value * 10 + digit;
  }
  *out = value;
  return true;
}

const char* Text::skipUntil(const char* text, const char* stops) {
  while (*text != '\0') {
    for (const char* stop = stops; *stop != '\0'; stop++) {
      if (*text == *stop) {
        return text;
      }
    }
    text++;
  }
  return text;
}

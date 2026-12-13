#include "gps.h"

#include "date.h"
#include "text.h"

#include <Arduino.h>

Gps::Gps() : gpsPort(rxPin, txPin) {
  lastMessage_[0] = '\0';
}

bool Gps::checksumOk(const char* text) {
  if (text[0] != '$') {
    return false;
  }
  uint8_t sum = 0;
  size_t i = 1;
  while (text[i] != '\0' && text[i] != '*') {
    sum ^= (uint8_t)text[i];
    i++;
  }
  if (text[i] != '*' || text[i + 1] == '\0' || text[i + 2] == '\0') {
    return false;
  }
  int hi = Text::hexValue(text[i + 1]);
  int lo = Text::hexValue(text[i + 2]);
  if (hi < 0 || lo < 0) {
    return false;
  }
  return sum == (uint8_t)((hi << 4) | lo);
}

const char* Gps::fieldAt(const char* text, int index, size_t* length) {
  int current = 0;
  const char* start = text;
  for (size_t i = 0;; i++) {
    char c = text[i];
    if (c == ',' || c == '*' || c == '\0') {
      if (current == index) {
        *length = (size_t)(text + i - start);
        return start;
      }
      if (c == '\0' || c == '*') {
        return 0;
      }
      current++;
      start = text + i + 1;
    }
  }
}

bool Gps::readFixed(const char* text, size_t length, int offset, int* out) {
  if (length < (size_t)offset + 2) {
    return false;
  }
  if (!Text::inRange(text[offset], '0', '9') || !Text::inRange(text[offset + 1], '0', '9')) {
    return false;
  }
  *out = (text[offset] - '0') * 10 + (text[offset + 1] - '0');
  return true;
}

void Gps::parseRmc(const char* text) {
  if (text[0] != '$' || text[1] == '\0' || text[2] == '\0' || text[3] == '\0' || text[4] == '\0' ||
      text[5] == '\0' || text[3] != 'R' || text[4] != 'M' || text[5] != 'C') {
    return;
  }
  if (!checksumOk(text)) {
#ifdef GPS_DEBUG
    Serial.println(F("gps: bad checksum"));
#endif
    return;
  }
  size_t timeLen = 0;
  size_t statusLen = 0;
  size_t dateLen = 0;
  const char* timeField = fieldAt(text, 1, &timeLen);
  const char* statusField = fieldAt(text, 2, &statusLen);
  const char* dateField = fieldAt(text, 9, &dateLen);
  if (timeField == 0 || statusField == 0 || dateField == 0 || statusLen != 1 ||
      statusField[0] != 'A') {
    timeValid_ = false;
#ifdef GPS_DEBUG
    Serial.println(F("gps: no fix"));
#endif
    return;
  }
  int hour = 0;
  int minute = 0;
  int second = 0;
  int day = 0;
  int month = 0;
  int year = 0;
  if (!readFixed(timeField, timeLen, 0, &hour) || !readFixed(timeField, timeLen, 2, &minute) ||
      !readFixed(timeField, timeLen, 4, &second) || !readFixed(dateField, dateLen, 0, &day) ||
      !readFixed(dateField, dateLen, 2, &month) || !readFixed(dateField, dateLen, 4, &year)) {
    timeValid_ = false;
#ifdef GPS_DEBUG
    Serial.println(F("gps: parse fail"));
#endif
    return;
  }
  uint64_t reading = 0;
  if (!DateTime::unixFromParts(2000 + year, month, day, hour, minute, second, &reading)) {
    timeValid_ = false;
#ifdef GPS_DEBUG
    Serial.println(F("gps: unix fail"));
#endif
    return;
  }
  unixTime_ = reading;
  timeValid_ = true;
#ifdef GPS_DEBUG
  Serial.print(F("gps: fix "));
  Serial.println((unsigned long)reading);
#endif
}

bool Gps::begin() {
  gpsPort.begin(baud);
  return true;
}

void Gps::update() {
  if (!gpsPort.isListening()) {
    return;
  }
  while (gpsPort.available() > 0) {
    int raw = gpsPort.read();
    if (raw < 0) {
      return;
    }
    char c = (char)raw;
    if (c == '\r') {
      continue;
    }
    if (c == '\n') {
      line_[lineLen_] = '\0';
      if (lineLen_ > 0 && line_[0] == '$') {
        const bool isRmc =
            lineLen_ >= 6 && line_[3] == 'R' && line_[4] == 'M' && line_[5] == 'C';
#ifdef GPS_DEBUG
        if (isRmc) {
          Serial.print(F("gps: "));
          Serial.println(line_);
        }
#endif
        // Keep a complete checksummed sentence for the OLED. Prefer RMC so
        // View GPS is not overwritten by GSV/GSA fragments after UART gaps.
        if (checksumOk(line_) && (isRmc || lastMessage_[0] == '\0')) {
          size_t n = lineLen_;
          if (n >= sizeof(lastMessage_)) {
            n = sizeof(lastMessage_) - 1;
          }
          for (size_t i = 0; i < n; i++) {
            lastMessage_[i] = line_[i];
          }
          lastMessage_[n] = '\0';
        }
        if (isRmc) {
          parseRmc(line_);
        }
      }
      lineLen_ = 0;
      continue;
    }
    if (lineLen_ + 1 >= sizeof(line_)) {
#ifdef GPS_DEBUG
      Serial.println(F("gps: line drop"));
#endif
      lineLen_ = 0;
      continue;
    }
    line_[lineLen_++] = c;
  }
}

bool Gps::isTimeValid() const {
  return timeValid_;
}

uint64_t Gps::getUnixTime() const {
  if (!timeValid_) {
    return 0;
  }
  return unixTime_;
}

const char* Gps::getLastMessage() const {
  return lastMessage_;
}

void Gps::listen() {
  gpsPort.listen();
}
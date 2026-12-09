#include "clock.h"

#include "date.h"

#include <Arduino.h>
#include <Wire.h>

// UTC Unix time written on boot when this is not 0. Upload once with the
// current time, then set it back to 0 so the next boot keeps the coin-cell time.
static const uint64_t initialUnixTime = 0;

int RtcClock::toBcd(int value) {
  return (int)(((value / 10) << 4) | (value % 10));
}

int RtcClock::fromBcd(uint8_t value) {
  return (value >> 4) * 10 + (value & 0x0F);
}

int RtcClock::hourFromRegister(uint8_t raw) {
  if ((raw & 0x40) == 0) {
    return fromBcd((uint8_t)(raw & 0x3F));
  }
  int hour = fromBcd((uint8_t)(raw & 0x1F));
  if (hour == 12) {
    hour = 0;
  }
  if ((raw & 0x20) != 0) {
    hour += 12;
  }
  return hour;
}

bool RtcClock::writeRegisters(uint8_t reg, const uint8_t* data, uint8_t length) {
  Wire.beginTransmission(rtcAddress);
  Wire.write(reg);
  for (uint8_t i = 0; i < length; i++) {
    Wire.write(data[i]);
  }
  return Wire.endTransmission() == 0;
}

bool RtcClock::readRegisters(uint8_t reg, uint8_t* data, uint8_t length) {
  Wire.beginTransmission(rtcAddress);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(rtcAddress, length) != length) {
    return false;
  }
  for (uint8_t i = 0; i < length; i++) {
    data[i] = (uint8_t)Wire.read();
  }
  return true;
}

bool RtcClock::readUnix(uint64_t* out) {
  uint8_t timeRegs[7];
  uint8_t status = 0;
  if (!readRegisters(regTime, timeRegs, sizeof(timeRegs)) || !readRegisters(regStatus, &status, 1)) {
    return false;
  }
  if ((status & oscillatorStopFlag) != 0) {
    return false;
  }
  int year = 2000 + fromBcd(timeRegs[6]);
  if ((timeRegs[5] & 0x80) != 0) {
    year += 100;
  }
  int month = fromBcd((uint8_t)(timeRegs[5] & 0x1F));
  int day = fromBcd(timeRegs[4]);
  int hour = hourFromRegister(timeRegs[2]);
  int minute = fromBcd((uint8_t)(timeRegs[1] & 0x7F));
  int second = fromBcd((uint8_t)(timeRegs[0] & 0x7F));
  return DateTime::unixFromParts(year, month, day, hour, minute, second, out);
}

bool RtcClock::setUnixTime(uint64_t unixTime) {
  if (!devicePresent_) {
    return false;
  }
  int year = 0;
  int month = 0;
  int day = 0;
  int hour = 0;
  int minute = 0;
  int second = 0;
  DateTime::partsFromUnix(unixTime, &year, &month, &day, &hour, &minute, &second);
  if (year < 2000 || year > 2199) {
    return false;
  }
  int yearInCentury = year - 2000;
  uint8_t century = 0;
  if (yearInCentury >= 100) {
    century = 0x80;
    yearInCentury -= 100;
  }
  uint8_t timeRegs[7];
  timeRegs[0] = (uint8_t)toBcd(second);
  timeRegs[1] = (uint8_t)toBcd(minute);
  timeRegs[2] = (uint8_t)toBcd(hour);
  timeRegs[3] = 1;
  timeRegs[4] = (uint8_t)toBcd(day);
  timeRegs[5] = (uint8_t)(toBcd(month) | century);
  timeRegs[6] = (uint8_t)toBcd(yearInCentury);
  if (!writeRegisters(regTime, timeRegs, sizeof(timeRegs))) {
    return false;
  }
  uint8_t status = 0;
  if (!readRegisters(regStatus, &status, 1)) {
    return false;
  }
  status = (uint8_t)(status & (uint8_t)~oscillatorStopFlag);
  if (!writeRegisters(regStatus, &status, 1)) {
    return false;
  }
  cachedUnix_ = unixTime;
  lastReadMillis_ = millis();
  timeIsSet_ = true;
  return true;
}

void RtcClock::update() {}

bool RtcClock::begin() {
  devicePresent_ = false;
  timeIsSet_ = false;
  cachedUnix_ = 0;
  Wire.begin();
  uint8_t control = 0x00;
  if (!writeRegisters(regControl, &control, 1)) {
    Serial.println(F("RTC not found."));
    return false;
  }
  devicePresent_ = true;
  if (initialUnixTime != 0 && !setUnixTime(initialUnixTime)) {
    devicePresent_ = false;
    Serial.println(F("RTC not found."));
    return false;
  }
  uint64_t reading = 0;
  if (readUnix(&reading)) {
    cachedUnix_ = reading;
    lastReadMillis_ = millis();
    timeIsSet_ = true;
  } else {
    Serial.println(F("RTC time is not set. Use Settings > Update clock."));
  }
  return true;
}

bool RtcClock::isTimeSet() const {
  return timeIsSet_;
}

uint64_t RtcClock::getUnixTime() {
  if (!timeIsSet_) {
    return 0;
  }
  uint32_t now = millis();
  uint32_t elapsed = now - lastReadMillis_;
  if (elapsed < 1000) {
    return cachedUnix_;
  }
  uint64_t reading = 0;
  if (readUnix(&reading)) {
    cachedUnix_ = reading;
    lastReadMillis_ = now;
    return reading;
  }
  uint32_t wholeSeconds = elapsed / 1000;
  cachedUnix_ += wholeSeconds;
  lastReadMillis_ += wholeSeconds * 1000;
  return cachedUnix_;
}
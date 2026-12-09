#pragma once

#include "module.h"

#include <stdint.h>

// Time source for TOTP. This build reads a RUIZHI DS3231 over I2C at
// address 0x68. The module shares SDA and SCL with the OLED.
//
// begin() returns false when the module does not acknowledge.
// isTimeSet() stays false until a time is stored. To store one, set
// initialUnixTime in clock.cpp to the current UTC Unix time, upload once,
// then set it back to 0. The coin cell keeps that time afterwards.
class RtcClock : public Module {
 public:
  bool begin() override;
  // Time is read on demand; nothing to drain each loop.
  void update() override;
  bool isTimeSet() const;
  bool setUnixTime(uint64_t unixTime);
  uint64_t getUnixTime();

 private:
  bool devicePresent_ = false;
  bool timeIsSet_ = false;
  uint64_t cachedUnix_ = 0;
  uint32_t lastReadMillis_ = 0;

  bool writeRegisters(uint8_t reg, const uint8_t* data, uint8_t length);
  bool readRegisters(uint8_t reg, uint8_t* data, uint8_t length);
  bool readUnix(uint64_t* out);

  static int toBcd(int value);
  static int fromBcd(uint8_t value);
  static int hourFromRegister(uint8_t raw);

  static const uint8_t rtcAddress = 0x68;
  static const uint8_t regTime = 0x00;
  static const uint8_t regControl = 0x0E;
  static const uint8_t regStatus = 0x0F;
  static const uint8_t oscillatorStopFlag = 0x80;
};

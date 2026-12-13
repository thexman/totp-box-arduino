#pragma once

#include "module.h"

#include <stddef.h>
#include <stdint.h>

#include <SoftwareSerial.h>

// Comment out to drop GPS Serial logs and save flash.
//#define GPS_DEBUG

// GY-NEO6MV2 / GY-GPS6MV2, u-blox NEO-6M. The module transmits NMEA at 9600
// baud. Connect the module TX pin to rxPin. Leave the module RX pin
// unconnected: that pin is 3.3 V and the Arduino TX pin is 5 V.
// txPin is reserved by the serial port and is not wired.
class Gps : public Module {
 public:
  static const uint8_t rxPin = 4;
  static const uint8_t txPin = 3;

  Gps();
  bool begin() override;
  // Consumes bytes already received. Call this from every loop pass.
  void update() override;
  // True after an RMC sentence with status A. That is a UTC date and time
  // from a satellite fix. A void fix clears it.
  bool isTimeValid() const;
  // UTC Unix time of the latest valid fix. 0 when isTimeValid() is false.
  uint64_t getUnixTime() const;
  // Latest complete NMEA sentence, or empty when none yet.
  const char* getLastMessage() const;
  // Increments each time lastMessage_ is replaced.
  uint8_t rmcSeq() const;
  // Listen on the GPS SoftSerial (begin() already opened the port).
  void listen();
  // Stop listening so the GPS pin-change IRQ is idle.
  void stop();

 private:
  SoftwareSerial gpsPort;  // NOLINT(readability-identifier-naming)

  char line_[84];
  char lastMessage_[84];
  size_t lineLen_ = 0;
  bool timeValid_ = false;
  uint8_t rmcSeq_ = 0;
  uint64_t unixTime_ = 0;

  void parseRmc(const char* text);

  static bool checksumOk(const char* text);
  static const char* fieldAt(const char* text, int index, size_t* length);
  static bool readFixed(const char* text, size_t length, int offset, int* out);

  static const uint32_t baud = 9600;
};

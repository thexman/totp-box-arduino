#pragma once

#include "module.h"

#include <stddef.h>
#include <stdint.h>

#include <SoftwareSerial.h>

// PRATYAHARA GM865 barcode scanner. This TTL scanner sends already-decoded
// text over a serial port, so the MCU does not process image data itself.
// Connect the scanner TX pin to rxPin. Leave txPin unconnected unless you
// later need scanner configuration commands.
class Scanner : public Module {
 public:
  static const uint8_t rxPin = 6;
  static const uint8_t txPin = 5;

  Scanner();
  bool begin() override;
  void update() override;
  bool hasScan() const;
  const char* getText() const;
  size_t getLength() const;
  void clear();
  // Make this SoftSerial port the active listener (Uno can listen to one).
  void listen();

 private:
  SoftwareSerial scannerPort;  // NOLINT(readability-identifier-naming)

  char scanText_[160];
  size_t scanLen_ = 0;
  size_t lineLen_ = 0;
  bool haveScan_ = false;

  static const uint32_t baud = 9600;
};

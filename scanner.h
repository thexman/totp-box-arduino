#pragma once

#include "module.h"

#include <stddef.h>
#include <stdint.h>

// SoftSerial's shared RX buffer must hold a full otpauth URL. The AVR core
// default is 64; this project expects the core SoftSerial.h to use 160.
#include <SoftwareSerial.h>

// Comment out to drop scanner Serial logs and save flash.
#define SCANNER_DEBUG

// PRATYAHARA GM865 barcode scanner. This TTL scanner sends already-decoded
// text over a serial port, so the MCU does not process image data itself.
// Connect scanner TX to rxPin (Arduino receives). Connect scanner RX to txPin
// (Arduino sends config commands). Defaults are 9600 8N1.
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
  // Also sends a short UART setup/query sequence on scanner RX.
  void listen();

 private:
  enum class RxMode : uint8_t { Text, Frame };

  SoftwareSerial scannerPort;  // NOLINT(readability-identifier-naming)

  char scanText_[160];
  size_t scanLen_ = 0;
  size_t lineLen_ = 0;
  bool haveScan_ = false;
  bool configuring_ = false;
  bool continuousMode_ = false;
  bool gotAck_ = false;
  bool gotRead_ = false;
  uint8_t lastReadValue_ = 0;
  uint32_t lastByteMs_ = 0;
  uint32_t lastTriggerMs_ = 0;
#ifdef SCANNER_DEBUG
  uint16_t rxCount_ = 0;
  uint32_t lastWaitMs_ = 0;
#endif
  RxMode rxMode_ = RxMode::Text;
  uint8_t frame_[16];
  uint8_t frameLen_ = 0;

  void finishLine();
  void sendBytes(const uint8_t* data, size_t length);
  void sendFlash(const uint8_t* data, size_t length);
  bool waitFrame(uint32_t timeoutMs);
  bool sendAndWaitAck(const uint8_t* data, size_t length);
  bool sendAndWaitRead(const uint8_t* data, size_t length, uint8_t* value);
  void configure();
  void triggerScan();
  void handleByte(char c);
  void handleFrameByte(uint8_t value);
  void finishFrame();
  void drainInput();
  void resetRx();
  static bool isPrintableLine(const char* text, size_t length);

  static const uint32_t baud = 9600;
  static const uint32_t textIdleMs = 40;
  static const uint32_t triggerEveryMs = 10000;
  static const uint32_t commandTimeoutMs = 500;
};

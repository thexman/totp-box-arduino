#include "scanner.h"

#include "flash.h"

#include <Arduino.h>

// GM65 / GM865 (9600 8N1). CRC AB CD when checking is not required.
static const uint8_t cmdSetBaud9600[] PROGMEM = {0x7E, 0x00, 0x08, 0x02, 0x00, 0x2A, 0x39, 0x01, 0xA7, 0xEA};
static const uint8_t cmdSaveFlash[] PROGMEM = {0x7E, 0x00, 0x09, 0x01, 0x00, 0x00, 0x00, 0xDE, 0xC8};
// Zone 0x0000 0xD6: continuous, normal aim/illum (light while scanning).
static const uint8_t cmdScanMode[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x00, 0xD6, 0xAB, 0xCD};
// Zone 0x0000 0x01: command trigger, lights off.
static const uint8_t cmdIdleMode[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x00, 0x01, 0xAB, 0xCD};
static const uint8_t cmdReadForever[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x06, 0x00, 0xAB, 0xCD};
static const uint8_t cmdEnableQr[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x3F, 0x01, 0xAB, 0xCD};
static const uint8_t cmdCrTail[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x60, 0x01, 0xAB, 0xCD};
static const uint8_t cmdImageRoll[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x09, 0x01, 0xAB, 0xCD};
static const uint8_t cmdEnableOutput[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x03, 0x01, 0xAB, 0xCD};
static const uint8_t cmdUartOut[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x0D, 0xA0, 0xAB, 0xCD};
static const uint8_t cmdSuccessBeep[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x0E, 0x04, 0xAB, 0xCD};

Scanner::Scanner() : scannerPort(rxPin, txPin) {}

bool Scanner::begin() {
  scannerPort.begin(baud);
#ifdef SCANNER_DEBUG
  Serial.println(F("scanner: TX->D6 RX->D5 9600"));
#endif
  return true;
}

void Scanner::resetRx() {
  lineLen_ = 0;
  frameLen_ = 0;
  rxMode_ = RxMode::Text;
  gotAck_ = false;
  gotRead_ = false;
}

void Scanner::sendBytes(const uint8_t* data, size_t length) {
  for (size_t i = 0; i < length; i++) {
    scannerPort.write(data[i]);
  }
}

void Scanner::sendFlash(const uint8_t* data, size_t length) {
  uint8_t buffer[16];
  if (length > sizeof(buffer)) {
    length = sizeof(buffer);
  }
  for (size_t i = 0; i < length; i++) {
    buffer[i] = (uint8_t)readFlashByte(reinterpret_cast<const char*>(data + i));
  }
  sendBytes(buffer, length);
}

void Scanner::drainInput() {
  while (scannerPort.available() > 0) {
    int raw = scannerPort.read();
    if (raw < 0) {
      return;
    }
    handleByte((char)raw);
  }
}

bool Scanner::waitFrame(uint32_t timeoutMs) {
  uint32_t start = millis();
  gotAck_ = false;
  gotRead_ = false;
  while ((uint32_t)(millis() - start) < timeoutMs) {
    drainInput();
    if (gotAck_ || gotRead_) {
      delay(20);
      while (scannerPort.available() > 0) {
        (void)scannerPort.read();
      }
      lineLen_ = 0;
      frameLen_ = 0;
      rxMode_ = RxMode::Text;
      return true;
    }
  }
  while (scannerPort.available() > 0) {
    (void)scannerPort.read();
  }
  lineLen_ = 0;
  frameLen_ = 0;
  rxMode_ = RxMode::Text;
  return gotAck_ || gotRead_;
}

bool Scanner::sendAndWaitAck(const uint8_t* data, size_t length) {
  delay(30);
  sendFlash(data, length);
  return waitFrame(commandTimeoutMs) && gotAck_;
}

void Scanner::sendScanMode() {
  sendAndWaitAck(cmdScanMode, sizeof(cmdScanMode));
  sendAndWaitAck(cmdReadForever, sizeof(cmdReadForever));
  scanning_ = true;
}

void Scanner::sendIdleMode() {
  sendAndWaitAck(cmdIdleMode, sizeof(cmdIdleMode));
  scanning_ = false;
}

bool Scanner::initOnce() {
  configuring_ = true;
  resetRx();
  while (scannerPort.available() > 0) {
    (void)scannerPort.read();
  }
  sendAndWaitAck(cmdSetBaud9600, sizeof(cmdSetBaud9600));
  sendAndWaitAck(cmdEnableOutput, sizeof(cmdEnableOutput));
  sendAndWaitAck(cmdUartOut, sizeof(cmdUartOut));
  sendAndWaitAck(cmdEnableQr, sizeof(cmdEnableQr));
  sendAndWaitAck(cmdCrTail, sizeof(cmdCrTail));
  sendAndWaitAck(cmdImageRoll, sizeof(cmdImageRoll));
  sendAndWaitAck(cmdSuccessBeep, sizeof(cmdSuccessBeep));
  sendAndWaitAck(cmdSaveFlash, sizeof(cmdSaveFlash));
  sendIdleMode();
  configuring_ = false;
  clear();
  ready_ = true;
#ifdef SCANNER_DEBUG
  Serial.println(F("sc: init OK"));
#endif
  return true;
}

bool Scanner::isPrintableLine(const char* text, size_t length) {
  if (length < 8) {
    return false;
  }
  for (size_t i = 0; i < length; i++) {
    char c = text[i];
    if (c < 32 || c > 126) {
      return false;
    }
  }
  return true;
}

void Scanner::finishLine() {
  if (lineLen_ == 0) {
    return;
  }
  scanText_[lineLen_] = '\0';
  if (configuring_ || !isPrintableLine(scanText_, lineLen_)) {
    lineLen_ = 0;
    return;
  }
  scanLen_ = lineLen_;
  haveScan_ = true;
#ifdef SCANNER_DEBUG
  Serial.print(F("sc: "));
  Serial.println(scanText_);
#endif
  lineLen_ = 0;
}

void Scanner::finishFrame() {
  if (frameLen_ >= 7 && frame_[0] == 0x02 && frame_[1] == 0x00 && frame_[2] == 0x00 &&
      frame_[3] == 0x01 && frame_[4] == 0x00 && frame_[5] == '3' && frame_[6] == '1') {
    gotAck_ = true;
  } else if (frameLen_ >= 5 && frame_[0] == 0x02 && frame_[1] == 0x00 && frame_[2] == 0x00) {
    gotRead_ = true;
    lastReadValue_ = frame_[4];
  }
  frameLen_ = 0;
  rxMode_ = RxMode::Text;
}

void Scanner::handleFrameByte(uint8_t value) {
  if (frameLen_ < sizeof(frame_)) {
    frame_[frameLen_++] = value;
  }
  if (frameLen_ >= 4) {
    uint8_t dataLen = frame_[3];
    uint8_t total = (uint8_t)(4 + dataLen + 2);
    if (frameLen_ >= total) {
      finishFrame();
    }
  }
}

void Scanner::handleByte(char c) {
  lastByteMs_ = millis();
#ifdef SCANNER_DEBUG
  if (!configuring_ && scanning_) {
    rxCount_++;
  }
#endif
  if (rxMode_ == RxMode::Frame) {
    handleFrameByte((uint8_t)c);
    return;
  }
  if ((uint8_t)c == 0x02) {
    if (lineLen_ > 0) {
      finishLine();
    }
    rxMode_ = RxMode::Frame;
    frameLen_ = 0;
    handleFrameByte((uint8_t)c);
    return;
  }
  if (c == '\r' || c == '\n') {
    finishLine();
    return;
  }
  if (configuring_ || c < 32 || c > 126) {
    return;
  }
  if (lineLen_ + 1 >= sizeof(scanText_)) {
    lineLen_ = 0;
    return;
  }
  scanText_[lineLen_++] = c;
}

void Scanner::update() {
  if (!scannerPort.isListening()) {
    return;
  }
  drainInput();
  uint32_t now = millis();
  if (!configuring_ && rxMode_ == RxMode::Text && lineLen_ > 0 &&
      (uint32_t)(now - lastByteMs_) >= textIdleMs) {
    finishLine();
  }
#ifdef SCANNER_DEBUG
  if (scanning_ && (uint32_t)(now - lastWaitMs_) >= 2000) {
    lastWaitMs_ = now;
    Serial.print(F("sc: rx="));
    Serial.println(rxCount_);
  }
#endif
}

bool Scanner::hasScan() const {
  return haveScan_;
}

const char* Scanner::getText() const {
  return scanText_;
}

size_t Scanner::getLength() const {
  return scanLen_;
}

void Scanner::clear() {
  haveScan_ = false;
  scanLen_ = 0;
  resetRx();
}

void Scanner::listen() {
  scannerPort.listen();
  clear();
  if (!ready_) {
    initOnce();
  }
  sendScanMode();
#ifdef SCANNER_DEBUG
  rxCount_ = 0;
  lastWaitMs_ = millis();
  Serial.println(F("sc: scan on"));
#endif
}

void Scanner::stop() {
  if (!ready_) {
    return;
  }
  bool wasListening = scannerPort.isListening();
  if (!wasListening) {
    scannerPort.listen();
  }
  sendIdleMode();
  clear();
#ifdef SCANNER_DEBUG
  Serial.println(F("sc: scan off"));
#endif
}
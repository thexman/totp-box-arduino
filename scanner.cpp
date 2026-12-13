#include "scanner.h"

#include "flash.h"

#include <Arduino.h>

// GM65 / GM865 host commands (9600 8N1). Values from the Grow/GM65 manual.
// CRC can be AB CD when checking is not required.
static const uint8_t cmdQueryBaud[] PROGMEM = {0x7E, 0x00, 0x07, 0x01, 0x00, 0x2A, 0x02, 0xD8, 0x0F};
static const uint8_t cmdSetBaud9600[] PROGMEM = {0x7E, 0x00, 0x08, 0x02, 0x00, 0x2A, 0x39, 0x01, 0xA7, 0xEA};
static const uint8_t cmdSaveFlash[] PROGMEM = {0x7E, 0x00, 0x09, 0x01, 0x00, 0x00, 0x00, 0xDE, 0xC8};
// Zone 0x0000: continuous mode (bits1-0=10), lights always on, beep on, success LED.
static const uint8_t cmdContinuousLit[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x00, 0xFE, 0xAB, 0xCD};
// Zone 0x0006: single-read time 0 = unlimited while continuous/command scanning.
static const uint8_t cmdReadForever[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x06, 0x00, 0xAB, 0xCD};
// Zone 0x003F bit0 = allow QR.
static const uint8_t cmdEnableQr[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x3F, 0x01, 0xAB, 0xCD};
// Zone 0x0060: bit0 add CR tail, bits6-5 = 00 (CR).
static const uint8_t cmdCrTail[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x60, 0x01, 0xAB, 0xCD};
// Zone 0x0009 bits1-0 = 01: allow image rollover (phone/screen QR).
static const uint8_t cmdImageRoll[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x09, 0x01, 0xAB, 0xCD};
// Zone 0x002C bits2-1 = 01: allow reading all barcode types.
static const uint8_t cmdAllCodes[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x2C, 0x02, 0xAB, 0xCD};
// Zone 0x000E bit2: decode-success beep on.
static const uint8_t cmdSuccessBeep[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x0E, 0x04, 0xAB, 0xCD};
// Zone 0x0003 = 0x01: enable data output (Tasmota "Output" setup step).
static const uint8_t cmdEnableOutput[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x03, 0x01, 0xAB, 0xCD};
// Zone 0x000D = 0xA0: TTL UART out (bits1-0=00). Factory is often 0xA1 = USB HID.
static const uint8_t cmdUartOut[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x0D, 0xA0, 0xAB, 0xCD};
static const uint8_t cmdTrigger[] PROGMEM = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x02, 0x01, 0xAB, 0xCD};
static const uint8_t cmdReadMode[] PROGMEM = {0x7E, 0x00, 0x07, 0x01, 0x00, 0x00, 0x01, 0xAB, 0xCD};
static const uint8_t cmdReadQrFlag[] PROGMEM = {0x7E, 0x00, 0x07, 0x01, 0x00, 0x3F, 0x01, 0xAB, 0xCD};
static const uint8_t cmdReadOutIface[] PROGMEM = {0x7E, 0x00, 0x07, 0x01, 0x00, 0x0D, 0x01, 0xAB, 0xCD};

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
  drainInput();
  bool ok = gotAck_ || gotRead_;
  while (scannerPort.available() > 0) {
    (void)scannerPort.read();
  }
  lineLen_ = 0;
  frameLen_ = 0;
  rxMode_ = RxMode::Text;
  return ok;
}

bool Scanner::sendAndWaitAck(const uint8_t* data, size_t length) {
  delay(30);
  sendFlash(data, length);
  if (!waitFrame(commandTimeoutMs) || !gotAck_) {
#ifdef SCANNER_DEBUG
    Serial.println(F("sc: no ACK"));
#endif
    return false;
  }
  return true;
}

bool Scanner::sendAndWaitRead(const uint8_t* data, size_t length, uint8_t* value) {
  delay(30);
  sendFlash(data, length);
  if (!waitFrame(commandTimeoutMs) || !gotRead_) {
#ifdef SCANNER_DEBUG
    Serial.println(F("sc: no read"));
#endif
    return false;
  }
  *value = lastReadValue_;
  return true;
}

void Scanner::triggerScan() {
  sendFlash(cmdTrigger, sizeof(cmdTrigger));
  lastTriggerMs_ = millis();
}

void Scanner::configure() {
  configuring_ = true;
  resetRx();
  while (scannerPort.available() > 0) {
    (void)scannerPort.read();
  }

#ifdef SCANNER_DEBUG
  Serial.println(F("sc: setup"));
#endif

  uint8_t value = 0;
  (void)sendAndWaitRead(cmdQueryBaud, sizeof(cmdQueryBaud), &value);
  sendAndWaitAck(cmdSetBaud9600, sizeof(cmdSetBaud9600));
  // Same order as Tasmota GM861 init: enable output, then force UART (not USB HID).
  sendAndWaitAck(cmdEnableOutput, sizeof(cmdEnableOutput));
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    sendAndWaitAck(cmdUartOut, sizeof(cmdUartOut));
    delay(30);
    if (sendAndWaitRead(cmdReadOutIface, sizeof(cmdReadOutIface), &value) &&
        (value & 0x03) == 0x00) {
      break;
    }
  }
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    sendAndWaitAck(cmdContinuousLit, sizeof(cmdContinuousLit));
    delay(50);
    if (sendAndWaitRead(cmdReadMode, sizeof(cmdReadMode), &value) && value == 0xFE) {
      break;
    }
  }
  sendAndWaitAck(cmdReadForever, sizeof(cmdReadForever));
  sendAndWaitAck(cmdEnableQr, sizeof(cmdEnableQr));
  sendAndWaitAck(cmdAllCodes, sizeof(cmdAllCodes));
  sendAndWaitAck(cmdCrTail, sizeof(cmdCrTail));
  sendAndWaitAck(cmdImageRoll, sizeof(cmdImageRoll));
  sendAndWaitAck(cmdSuccessBeep, sizeof(cmdSuccessBeep));
  sendAndWaitAck(cmdSaveFlash, sizeof(cmdSaveFlash));
  // Re-assert UART after save; some modules keep HID until this sticks.
  sendAndWaitAck(cmdUartOut, sizeof(cmdUartOut));
  sendAndWaitAck(cmdSaveFlash, sizeof(cmdSaveFlash));

  continuousMode_ = false;
  if (sendAndWaitRead(cmdReadMode, sizeof(cmdReadMode), &value)) {
#ifdef SCANNER_DEBUG
    Serial.print(F("sc: mode=0x"));
    Serial.println(value, HEX);
#endif
    continuousMode_ = ((value & 0x03) == 0x02);
  }
  if (sendAndWaitRead(cmdReadOutIface, sizeof(cmdReadOutIface), &value)) {
#ifdef SCANNER_DEBUG
    Serial.print(F("sc: out=0x"));
    Serial.println(value, HEX);
    if ((value & 0x03) == 0x00) {
      Serial.println(F("sc: UART OK"));
    } else {
      Serial.println(F("sc: NOT UART"));
    }
#endif
  }
  if (sendAndWaitRead(cmdReadQrFlag, sizeof(cmdReadQrFlag), &value)) {
#ifdef SCANNER_DEBUG
    Serial.print(F("sc: qr=0x"));
    Serial.println(value, HEX);
#endif
  }

  configuring_ = false;
  clear();
#ifdef SCANNER_DEBUG
  rxCount_ = 0;
  lastWaitMs_ = millis();
  Serial.println(F("sc: aim QR; unplug module USB"));
#endif
  lastTriggerMs_ = millis();
  // Do not command-trigger in continuous mode; that interrupts decoding.
  if (!continuousMode_) {
    triggerScan();
  }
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
  // Write ACK: 02 00 00 01 00 33 31
  if (frameLen_ >= 7 && frame_[0] == 0x02 && frame_[1] == 0x00 && frame_[2] == 0x00 &&
      frame_[3] == 0x01 && frame_[4] == 0x00 && frame_[5] == '3' && frame_[6] == '1') {
    gotAck_ = true;
  } else if (frameLen_ >= 5 && frame_[0] == 0x02 && frame_[1] == 0x00 && frame_[2] == 0x00) {
    // Read reply: 02 00 00 <len> <data...> <crc>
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
  if (!configuring_) {
    rxCount_++;
  }
#endif

  if (rxMode_ == RxMode::Frame) {
    handleFrameByte((uint8_t)c);
    return;
  }

  // Protocol replies start with 0x02 only.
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

  if (!configuring_ && !continuousMode_ &&
      (uint32_t)(now - lastTriggerMs_) >= triggerEveryMs) {
    triggerScan();
  }

#ifdef SCANNER_DEBUG
  if (!configuring_ && (uint32_t)(now - lastWaitMs_) >= 2000) {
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
#ifdef SCANNER_DEBUG
  Serial.println(F("sc: listen"));
#endif
  configure();
}

#include "scanner.h"

Scanner::Scanner() : scannerPort(rxPin, txPin) {}

bool Scanner::begin() {
  scannerPort.begin(baud);
  return true;
}

void Scanner::update() {
  while (scannerPort.available() > 0) {
    int raw = scannerPort.read();
    if (raw < 0) {
      return;
    }
    char c = (char)raw;
    if (c == '\r') {
      continue;
    }
    if (c == '\n') {
      if (lineLen_ > 0) {
        scanText_[lineLen_] = '\0';
        scanLen_ = lineLen_;
        haveScan_ = true;
      }
      lineLen_ = 0;
      continue;
    }
    if (lineLen_ + 1 >= sizeof(scanText_)) {
      lineLen_ = 0;
      continue;
    }
    scanText_[lineLen_++] = c;
  }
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
}

void Scanner::listen() {
  scannerPort.listen();
}
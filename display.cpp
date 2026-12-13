#include "display.h"

#include "flash.h"
#include "text.h"

#include <Arduino.h>
#include <Wire.h>

// Columns are stored with bit 0 at the top. Glyphs cover ' ' through 'Z', plus
// iconConnected ( '[' ), iconNotConnected ( ']' ), and caret ( '^' ).
// text() adds 6px spacing.
// 5x7, bit 0 top: stepped block (fix) vs bottom bar (no fix).
static const uint8_t glyphConnected[] PROGMEM = {0x40, 0x60, 0x70, 0x7C, 0x7F};
static const uint8_t glyphNotConnected[] PROGMEM = {0x40, 0x40, 0x40, 0x40, 0x40};
static const uint8_t glyphCaret[] PROGMEM = {0x04, 0x02, 0x01, 0x02, 0x04};
static const uint8_t font[] PROGMEM = {
    // 0x20..0x2F (space through /), standard 5x7 glyphs.
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5F, 0x00, 0x00, 0x00, 0x07, 0x00, 0x07, 0x00,
    0x14, 0x7F, 0x14, 0x7F, 0x14, 0x24, 0x2A, 0x7F, 0x2A, 0x12, 0x23, 0x13, 0x08, 0x64, 0x62,
    0x36, 0x49, 0x55, 0x22, 0x50, 0x00, 0x05, 0x03, 0x00, 0x00, 0x00, 0x1C, 0x22, 0x41, 0x00,
    0x00, 0x41, 0x22, 0x1C, 0x00, 0x14, 0x08, 0x3E, 0x08, 0x14, 0x08, 0x08, 0x3E, 0x08, 0x08,
    0x00, 0x50, 0x30, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08, 0x08, 0x00, 0x60, 0x60, 0x00, 0x00,
    0x20, 0x10, 0x08, 0x04, 0x02, 0x3E, 0x51, 0x49, 0x45, 0x3E, 0x00, 0x42, 0x7F, 0x40, 0x00,
    0x62, 0x51, 0x49, 0x49, 0x46, 0x22, 0x41, 0x49, 0x49, 0x36, 0x18, 0x14, 0x12, 0x7F, 0x10,
    0x27, 0x45, 0x45, 0x45, 0x39, 0x3E, 0x49, 0x49, 0x49, 0x30, 0x01, 0x71, 0x09, 0x05, 0x03,
    0x36, 0x49, 0x49, 0x49, 0x36, 0x06, 0x49, 0x49, 0x49, 0x3E, 0x00, 0x36, 0x36, 0x00, 0x00,
    0x00, 0x00, 0x36, 0x36, 0x00, 0x00, 0x08, 0x14, 0x22, 0x41, 0x14, 0x14, 0x14, 0x14, 0x14,
    0x41, 0x22, 0x14, 0x08, 0x00, 0x00, 0x06, 0x01, 0x51, 0x3E, 0x00, 0x3E, 0x41, 0x5D, 0x5E,
    0x7E, 0x09, 0x09, 0x09, 0x7E, 0x7F, 0x49, 0x49, 0x49, 0x36, 0x3E, 0x41, 0x41, 0x41, 0x22,
    0x7F, 0x41, 0x41, 0x41, 0x3E, 0x7F, 0x49, 0x49, 0x49, 0x41, 0x7F, 0x09, 0x09, 0x09, 0x01,
    0x3E, 0x41, 0x49, 0x49, 0x3A, 0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00, 0x41, 0x7F, 0x41, 0x00,
    0x30, 0x40, 0x41, 0x3F, 0x01, 0x7F, 0x08, 0x14, 0x22, 0x41, 0x7F, 0x40, 0x40, 0x40, 0x40,
    0x7F, 0x02, 0x0C, 0x02, 0x7F, 0x7F, 0x02, 0x04, 0x08, 0x7F, 0x3E, 0x41, 0x41, 0x41, 0x3E,
    0x7F, 0x09, 0x09, 0x09, 0x06, 0x3E, 0x41, 0x51, 0x21, 0x5E, 0x7F, 0x09, 0x19, 0x29, 0x46,
    0x26, 0x49, 0x49, 0x49, 0x32, 0x01, 0x01, 0x7F, 0x01, 0x01, 0x3F, 0x40, 0x40, 0x40, 0x3F,
    0x1F, 0x20, 0x40, 0x20, 0x1F, 0x7F, 0x20, 0x18, 0x20, 0x7F, 0x63, 0x14, 0x08, 0x14, 0x63,
    0x03, 0x04, 0x78, 0x04, 0x03, 0x61, 0x51, 0x49, 0x45, 0x43,
};

// SH1106 bring-up. 0xAD, 0x8B turns on the panel charge pump. That pair is
// specific to this controller; an SSD1306 uses a different command.
static const uint8_t initCommands[] PROGMEM = {
    0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0xAD, 0x8B, 0xA1,
    0xC8, 0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF,
};

bool Display::writeI2c(uint8_t control, const uint8_t* data, size_t length) {
  size_t offset = 0;
  while (offset < length) {
    size_t chunk = length - offset;
    if (chunk > i2cChunk) {
      chunk = i2cChunk;
    }
    Wire.beginTransmission(deviceAddress_);
    Wire.write(control);
    for (size_t i = 0; i < chunk; i++) {
      Wire.write(data[offset + i]);
    }
    lastStatus_ = Wire.endTransmission();
    if (lastStatus_ != 0) {
      return false;
    }
    offset += chunk;
  }
  return true;
}

uint8_t Display::glyphColumn(char c, uint8_t column) const {
  if (column >= 5) {
    return 0;
  }
  if (c == iconConnected) {
    return pgm_read_byte(&glyphConnected[column]);
  }
  if (c == iconNotConnected) {
    return pgm_read_byte(&glyphNotConnected[column]);
  }
  if (c == '^') {
    return pgm_read_byte(&glyphCaret[column]);
  }
  if (c < ' ' || c > 'Z') {
    return 0;
  }
  size_t index = ((size_t)(c - ' ') * 5) + column;
  return pgm_read_byte(&font[index]);
}

bool Display::startAt(uint8_t addr) {
  deviceAddress_ = addr;
  for (size_t i = 0; i < sizeof(initCommands); i++) {
    uint8_t command = pgm_read_byte(&initCommands[i]);
    if (!writeI2c(commandControl, &command, 1)) {
      started_ = false;
      return false;
    }
    // The charge pump and the display-on command need a moment before RAM writes.
    if (command == 0x8B || command == 0xAF) {
      delay(100);
    }
  }
  started_ = true;
  clear();
  if (!show()) {
    started_ = false;
    return false;
  }
  return true;
}

bool Display::begin() {
  started_ = false;
  Wire.begin();
  // The panel can miss the first transaction if it is still leaving reset.
  delay(100);
  if (startAt(address) || startAt(alternateAddress)) {
    return true;
  }
  return false;
}

void Display::update() {}

void Display::setBusyYield(void (*fn)()) {
  busyYield_ = fn;
}

void Display::clear() {
  if (!started_) {
    return;
  }
  lineCount_ = 0;
}

bool Display::beginLine(uint8_t x, uint8_t y, uint8_t scale) {
  if (!started_ || scale == 0 || lineCount_ >= maxLines) {
    return false;
  }
  lines_[lineCount_].x = x;
  lines_[lineCount_].y = y;
  lines_[lineCount_].scale = scale;
  lines_[lineCount_].text[0] = '\0';
  return true;
}

void Display::text(uint8_t x, uint8_t y, const char* text, uint8_t scale) {
  if (text == 0 || !beginLine(x, y, scale)) {
    return;
  }
  size_t i = 0;
  while (text[i] != '\0' && i + 1 < lineChars) {
    lines_[lineCount_].text[i] = text[i];
    i++;
  }
  lines_[lineCount_].text[i] = '\0';
  lineCount_++;
}

void Display::text(uint8_t x, uint8_t y, const __FlashStringHelper* text, uint8_t scale) {
  if (text == 0 || !beginLine(x, y, scale)) {
    return;
  }
  const char* flashText = reinterpret_cast<const char*>(text);
  size_t i = 0;
  while (i + 1 < lineChars) {
    char c = (char)readFlashByte(flashText + i);
    lines_[lineCount_].text[i] = c;
    if (c == '\0') {
      break;
    }
    i++;
  }
  lines_[lineCount_].text[lineChars - 1] = '\0';
  lineCount_++;
}

void Display::paintSlice(uint8_t page, uint8_t x0, uint8_t count, uint8_t* out) const {
  for (uint8_t i = 0; i < count; i++) {
    out[i] = 0;
  }
  uint8_t pageTop = (uint8_t)(page * 8);
  uint8_t x1 = (uint8_t)(x0 + count);
  for (uint8_t line = 0; line < lineCount_; line++) {
    const TextLine& item = lines_[line];
    uint16_t cursor = item.x;
    for (size_t i = 0; item.text[i] != '\0'; i++) {
      char c = Text::upperAscii(item.text[i]);
      for (uint8_t column = 0; column < 5; column++) {
        uint8_t bits = glyphColumn(c, column);
        for (uint8_t row = 0; row < 7; row++) {
          if ((bits & (uint8_t)(1u << row)) == 0) {
            continue;
          }
          for (uint8_t sx = 0; sx < item.scale; sx++) {
            for (uint8_t sy = 0; sy < item.scale; sy++) {
              uint16_t px = cursor + (uint16_t)column * item.scale + sx;
              uint16_t py = (uint16_t)item.y + (uint16_t)row * item.scale + sy;
              if (px < x0 || px >= x1 || py >= height || py < pageTop ||
                  py >= (uint16_t)pageTop + 8) {
                continue;
              }
              out[(uint8_t)(px - x0)] |= (uint8_t)(1u << (py & 7));
            }
          }
        }
      }
      cursor = (uint16_t)(cursor + (uint16_t)6 * item.scale);
    }
  }
}

bool Display::show() {
  if (!started_) {
    return false;
  }
  for (uint8_t page = 0; page < height / 8; page++) {
    uint8_t setup[3];
    setup[0] = (uint8_t)(0xB0 | page);
    setup[1] = (uint8_t)(columnOffset & 0x0F);
    setup[2] = (uint8_t)(0x10 | (columnOffset >> 4));
    if (!writeI2c(commandControl, setup, sizeof(setup))) {
      return false;
    }
    for (uint8_t x = 0; x < width; x = (uint8_t)(x + i2cChunk)) {
      uint8_t chunk[i2cChunk];
      paintSlice(page, x, i2cChunk, chunk);
      if (!writeI2c(dataControl, chunk, i2cChunk)) {
        return false;
      }
    }
    if (busyYield_ != 0) {
      busyYield_();
    }
  }
  return true;
}
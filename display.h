#pragma once

#include "module.h"

#include <stddef.h>
#include <stdint.h>

class __FlashStringHelper;

// GME12864-80: 1.3 inch 128x64 OLED, SH1106 controller, I2C.
// The controller's RAM is 132 columns wide. These panels show columns 2..129.
// Most modules answer at 0x3C. begin() also tries 0x3D.
// If begin() fails, clear/text/show become no-ops.
//
// The Uno has 2048 bytes of SRAM, so this class does not keep a 1024-byte
// frame. clear/text record up to four strings. show() rasterizes one 128-byte
// page at a time and sends that page to the panel.
class Display : public Module {
 public:
  static const uint8_t address = 0x3C;
  static const uint8_t alternateAddress = 0x3D;
  static const uint8_t width = 128;
  static const uint8_t height = 64;
  // Custom 5x7 icons in glyphColumn (not in the A-Z font block).
  static const char iconConnected = '[';
  static const char iconNotConnected = ']';

  // Starts I2C and the panel. Returns false when the controller does not ack.
  bool begin() override;
  // OLED is write-driven; nothing to drain each loop.
  void update() override;
  void clear();
  // Top-left of the first character is x, y. One character cell is 6x8 pixels
  // at scale 1. Lowercase letters are drawn as uppercase. Pixels past the
  // panel are clipped. At most four strings are kept between clear() and show().
  void text(uint8_t x, uint8_t y, const char* text, uint8_t scale);
  void text(uint8_t x, uint8_t y, const __FlashStringHelper* text, uint8_t scale);
  // Sends the frame to the panel. Returns false when a write is not acked.
  bool show();
  // Optional hook run between I2C pages so the keypad can be sampled during
  // a long refresh. fn must not use Wire.
  void setBusyYield(void (*fn)());

 private:
  struct TextLine {
    uint8_t x;
    uint8_t y;
    uint8_t scale;
    char text[22];
  };

  static const uint8_t maxLines = 4;
  static const uint8_t lineChars = 22;

  TextLine lines_[maxLines];
  uint8_t lineCount_ = 0;
  uint8_t deviceAddress_ = 0;
  uint8_t lastStatus_ = 0;
  bool started_ = false;
  void (*busyYield_)() = 0;

  bool beginLine(uint8_t x, uint8_t y, uint8_t scale);
  bool startAt(uint8_t addr);
  // Fills count columns of one page, starting at x0. count is at most i2cChunk.
  void paintSlice(uint8_t page, uint8_t x0, uint8_t count, uint8_t* out) const;
  bool writeI2c(uint8_t control, const uint8_t* data, size_t length);
  uint8_t glyphColumn(char c, uint8_t column) const;

  static const uint8_t columnOffset = 2;
  static const uint8_t i2cChunk = 16;
  static const uint8_t commandControl = 0x00;
  static const uint8_t dataControl = 0x40;
};

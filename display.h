#pragma once

#include "module.h"

#include <stddef.h>
#include <stdint.h>

// GME12864-80: 1.3 inch 128x64 OLED, SH1106 controller, I2C.
// The controller's RAM is 132 columns wide. These panels show columns 2..129.
// Most modules answer at 0x3C. A solder jumper on some boards selects 0x3D.
// If begin() fails, clear/text/pixel/show become no-ops.
class Display : public Module {
 public:
  static const uint8_t address = 0x3C;
  static const uint8_t width = 128;
  static const uint8_t height = 64;

  // Starts I2C and the panel. Returns false when the controller does not ack.
  bool begin() override;
  // OLED is write-driven; nothing to drain each loop.
  void update() override;
  void clear();
  void pixel(uint8_t x, uint8_t y, bool on);
  // Top-left of the first character is x, y. One character cell is 6x8 pixels
  // at scale 1. Lowercase letters are drawn as uppercase. Pixels past the
  // panel are clipped.
  void text(uint8_t x, uint8_t y, const char* text, uint8_t scale);
  // Sends the frame to the panel. Returns false when a write is not acked.
  bool show();

 private:
  uint8_t frame_[width * (height / 8)];
  uint8_t deviceAddress_ = 0;
  bool started_ = false;

  bool writeI2c(uint8_t control, const uint8_t* data, size_t length);
  uint8_t glyphColumn(char c, uint8_t column) const;

  static const uint8_t columnOffset = 2;
  static const uint8_t i2cChunk = 16;
  static const uint8_t commandControl = 0x00;
  static const uint8_t dataControl = 0x40;
};

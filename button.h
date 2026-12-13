#pragma once

#include "module.h"

#include <stdint.h>

// 4x4 membrane keypad. Pins 1-4 are the rows and pins 5-8 are the columns,
// the same order as the common Arduino keypad examples. Each row is an input
// with the internal pull-up. update() drives one column low at a time and
// leaves the others high-impedance, so two pressed keys cannot short one
// pin into another.
//
// The tutorial wiring uses D2-D9. Those pins are already GPS (D3/D4) and the
// scanner (D5/D6), so this board uses D7-D12 and A0/A1 instead.
//
// Menu directions are the center cluster: 2 up, 8 down, 4 left, 6 right.
// * is the same as left (back) and # is the same as right (confirm).
class Buttons : public Module {
 public:
  enum class ButtonId : uint8_t {
    Digit1 = 0,
    Up,  // 2
    Digit3,
    A,
    Left,  // 4
    Digit5,
    Right,  // 6
    B,
    Digit7,
    Down,  // 8
    Digit9,
    C,
    Star,
    Digit0,
    Hash,
    D,
    None = 255
  };

  static const uint8_t row1Pin = 7;
  static const uint8_t row2Pin = 8;
  static const uint8_t row3Pin = 9;
  static const uint8_t row4Pin = 10;
  static const uint8_t col1Pin = 11;
  static const uint8_t col2Pin = 12;
  static const uint8_t col3Pin = 14;  // A0 on Uno
  static const uint8_t col4Pin = 15;  // A1 on Uno

  bool begin() override;
  // Scans the matrix and updates press events. Call this from every loop pass.
  void update() override;
  // Returns the next queued press and clears it, or ButtonId::None.
  ButtonId getPressedButton();
  void clearAll();

 private:
  static const uint8_t rowCount = 4;
  static const uint8_t colCount = 4;
  static const uint8_t keyCount = rowCount * colCount;
  static const uint32_t debounceMs = 30;

  bool stableDown_[keyCount];
  bool rawDown_[keyCount];
  uint32_t changeAt_[keyCount];
  bool pressed_[keyCount];

  void readKeys(bool* down);
  static void printButton(ButtonId id);
  static const uint8_t rowPins[rowCount];
  static const uint8_t colPins[colCount];
};

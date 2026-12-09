#pragma once

#include "module.h"

#include <stdint.h>

// Four menu buttons. Each switch connects the pin to GND. The module enables
// the internal pull-up, so a press is low. Pins avoid the GPS (D3/D4) and
// scanner (D5/D6) serial links.
class Buttons : public Module {
 public:
  enum class ButtonId : uint8_t { Up = 0, Down = 1, Left = 2, Right = 3, None = 255 };

  static const uint8_t upPin = 7;
  static const uint8_t downPin = 8;
  static const uint8_t leftPin = 9;
  static const uint8_t rightPin = 10;

  bool begin() override;
  // Samples the pins and updates press events. Call this from every loop pass.
  void update() override;
  // Returns the next queued press and clears it, or ButtonId::None.
  ButtonId getPressedButton();
  void clearAll();

 private:
  static const uint8_t buttonCount = 4;
  static const uint32_t debounceMs = 30;

  bool stableDown_[buttonCount];
  bool rawDown_[buttonCount];
  uint32_t changeAt_[buttonCount];
  bool pressed_[buttonCount];

  static void printButton(ButtonId id);
  static const uint8_t buttonPins[buttonCount];
};

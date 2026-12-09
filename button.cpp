#include "button.h"

#include <Arduino.h>

const uint8_t Buttons::buttonPins[Buttons::buttonCount] = {
    upPin,
    downPin,
    leftPin,
    rightPin,
};

bool Buttons::begin() {
  for (uint8_t i = 0; i < buttonCount; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
    bool down = digitalRead(buttonPins[i]) == LOW;
    stableDown_[i] = down;
    rawDown_[i] = down;
    changeAt_[i] = millis();
    pressed_[i] = false;
  }
  return true;
}

void Buttons::update() {
  uint32_t now = millis();
  for (uint8_t i = 0; i < buttonCount; i++) {
    bool down = digitalRead(buttonPins[i]) == LOW;
    if (down != rawDown_[i]) {
      rawDown_[i] = down;
      changeAt_[i] = now;
    } else if (down != stableDown_[i] && (now - changeAt_[i]) >= debounceMs) {
      stableDown_[i] = down;
      if (down) {
        pressed_[i] = true;
        printButton(static_cast<ButtonId>(i));
      }
    }
  }
}

void Buttons::printButton(ButtonId id) {
  Serial.print(F("button="));
  switch (id) {
    case ButtonId::Up:
      Serial.println(F("up"));
      break;
    case ButtonId::Down:
      Serial.println(F("down"));
      break;
    case ButtonId::Left:
      Serial.println(F("left"));
      break;
    case ButtonId::Right:
      Serial.println(F("right"));
      break;
    case ButtonId::None:
      break;
  }
}

Buttons::ButtonId Buttons::getPressedButton() {
  for (uint8_t i = 0; i < buttonCount; i++) {
    if (!pressed_[i]) {
      continue;
    }
    pressed_[i] = false;
    return static_cast<ButtonId>(i);
  }
  return ButtonId::None;
}

void Buttons::clearAll() {
  for (uint8_t i = 0; i < buttonCount; i++) {
    pressed_[i] = false;
  }
}

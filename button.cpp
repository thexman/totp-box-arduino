#include "button.h"

#include <Arduino.h>

const uint8_t Buttons::rowPins[Buttons::rowCount] = {
    row1Pin,
    row2Pin,
    row3Pin,
    row4Pin,
};

const uint8_t Buttons::colPins[Buttons::colCount] = {
    col1Pin,
    col2Pin,
    col3Pin,
    col4Pin,
};

bool Buttons::begin() {
  for (uint8_t row = 0; row < rowCount; row++) {
    pinMode(rowPins[row], INPUT_PULLUP);
  }
  for (uint8_t col = 0; col < colCount; col++) {
    pinMode(colPins[col], INPUT);
  }
  bool down[keyCount];
  readKeys(down);
  for (uint8_t i = 0; i < keyCount; i++) {
    stableDown_[i] = down[i];
    rawDown_[i] = down[i];
    changeAt_[i] = millis();
    pressed_[i] = false;
  }
  return true;
}

void Buttons::readKeys(bool* down) {
  for (uint8_t col = 0; col < colCount; col++) {
    pinMode(colPins[col], OUTPUT);
    digitalWrite(colPins[col], LOW);
    for (uint8_t row = 0; row < rowCount; row++) {
      down[(row * colCount) + col] = digitalRead(rowPins[row]) == LOW;
    }
    pinMode(colPins[col], INPUT);
  }
}

void Buttons::update() {
  bool down[keyCount];
  readKeys(down);
  uint32_t now = millis();
  for (uint8_t i = 0; i < keyCount; i++) {
    if (down[i] != rawDown_[i]) {
      rawDown_[i] = down[i];
      changeAt_[i] = now;
    } else if (down[i] != stableDown_[i] && (now - changeAt_[i]) >= debounceMs) {
      stableDown_[i] = down[i];
      if (down[i]) {
        pressed_[i] = true;
      }
    }
  }
}

Buttons::ButtonId Buttons::getPressedButton() {
  for (uint8_t i = 0; i < keyCount; i++) {
    if (!pressed_[i]) {
      continue;
    }
    pressed_[i] = false;
    return static_cast<ButtonId>(i);
  }
  return ButtonId::None;
}

void Buttons::clearAll() {
  for (uint8_t i = 0; i < keyCount; i++) {
    pressed_[i] = false;
  }
}

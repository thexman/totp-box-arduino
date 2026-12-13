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
        printButton(static_cast<ButtonId>(i));
      }
    }
  }
}

void Buttons::printButton(ButtonId id) {
  Serial.print(F("button="));
  switch (id) {
    case ButtonId::Digit1:
      Serial.println(F("1"));
      break;
    case ButtonId::Up:
      Serial.println(F("2"));
      break;
    case ButtonId::Digit3:
      Serial.println(F("3"));
      break;
    case ButtonId::A:
      Serial.println(F("A"));
      break;
    case ButtonId::Left:
      Serial.println(F("4"));
      break;
    case ButtonId::Digit5:
      Serial.println(F("5"));
      break;
    case ButtonId::Right:
      Serial.println(F("6"));
      break;
    case ButtonId::B:
      Serial.println(F("B"));
      break;
    case ButtonId::Digit7:
      Serial.println(F("7"));
      break;
    case ButtonId::Down:
      Serial.println(F("8"));
      break;
    case ButtonId::Digit9:
      Serial.println(F("9"));
      break;
    case ButtonId::C:
      Serial.println(F("C"));
      break;
    case ButtonId::Star:
      Serial.println(F("*"));
      break;
    case ButtonId::Digit0:
      Serial.println(F("0"));
      break;
    case ButtonId::Hash:
      Serial.println(F("#"));
      break;
    case ButtonId::D:
      Serial.println(F("D"));
      break;
    case ButtonId::None:
      break;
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

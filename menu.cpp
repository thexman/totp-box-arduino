#include "menu.h"

#include "date.h"
#include "memory.h"
#include "text.h"
#include "totp.h"
#include "url.h"

#include <Arduino.h>

const MenuController::Item MenuController::settingsItems[] = {
    {"Update clock", "Set RTC from GPS", 0, Action::UpdateClock, 0},
    {"Self test", "RFC 6238 vectors", 0, Action::SelfTest, 0},
    {"Erase all", "Clear all accounts", 0, Action::EraseAll, 0},
    {"Print GPS data", "Last NMEA line", 0, Action::PrintGps, 0},
    {"Print RTC clock", "Date and time", 0, Action::PrintRtc, 0},
};

const uint8_t MenuController::settingsCount =
    (uint8_t)(sizeof(MenuController::settingsItems) / sizeof(MenuController::settingsItems[0]));

const MenuController::Item MenuController::rootItems[] = {
    {"Accounts", "Browse TOTP codes", 0, Action::OpenAccounts, 0},
    {"Add account", "Scan otpauth QR", 0, Action::OpenAddAccount, 0},
    {"Settings", "Clock and tools", settingsItems, Action::OpenSettings, settingsCount},
};

const uint8_t MenuController::rootCount =
    (uint8_t)(sizeof(MenuController::rootItems) / sizeof(MenuController::rootItems[0]));

MenuController::MenuController(RtcClock& rtcClock, Gps& gps, Display& display, Scanner& scanner,
                               Buttons& buttons, EepromStore& eepromStore)
    : rtcClock_(rtcClock),
      gps_(gps),
      display_(display),
      scanner_(scanner),
      buttons_(buttons),
      eepromStore_(eepromStore) {
  statusText_[0] = '\0';
}

bool MenuController::begin() {
  seedDefaultAccountIfEmpty();
  enterMenu(rootItems, rootCount);
  gps_.listen();
  return true;
}

void MenuController::update() {
  if (isStatusActive() && mode_ == Mode::Menu) {
    if ((int32_t)(millis() - statusUntilMs_) >= 0) {
      statusUntilMs_ = 0;
      drawMenu();
    }
  }

  switch (mode_) {
    case Mode::Menu:
      handleMenuButtons();
      break;
    case Mode::Accounts:
      handleAccountsButtons();
      if ((millis() - lastAccountsDrawMs_) >= 1000) {
        drawAccounts();
      }
      break;
    case Mode::AddAccount:
      handleAddAccountButtons();
      if (scanner_.hasScan()) {
        const char* url = scanner_.getText();
        Serial.print(F("scan="));
        Serial.println(url);
        if (saveScannedAccount(url)) {
          showStatus("Saved");
          leaveToMenu();
        } else {
          showStatus("Scan failed");
          drawAddAccount();
        }
        scanner_.clear();
      }
      break;
    case Mode::ConfirmErase:
      handleConfirmButtons();
      break;
  }
}

void MenuController::enterMenu(const Item* items, uint8_t count) {
  mode_ = Mode::Menu;
  menuItems_ = items;
  menuCount_ = count;
  menuIndex_ = 0;
  drawMenu();
}

void MenuController::leaveToMenu() {
  scanner_.clear();
  gps_.listen();
  enterMenu(rootItems, rootCount);
}

void MenuController::drawTwoLines(const char* top, const char* bottom) {
  display_.clear();
  if (top != 0) {
    display_.text(0, 8, top, 1);
  }
  if (bottom != 0) {
    display_.text(0, 40, bottom, 1);
  }
  display_.show();
}

void MenuController::drawMenu() {
  if (menuItems_ == 0 || menuCount_ == 0) {
    return;
  }
  const Item& item = menuItems_[menuIndex_];
  if (isStatusActive()) {
    drawTwoLines(item.label, statusText_);
  } else {
    drawTwoLines(item.label, item.description);
  }
  Serial.print(F("menu="));
  Serial.print(item.label);
  Serial.print(F(": "));
  Serial.println(item.description);
}

void MenuController::drawAccounts() {
  lastAccountsDrawMs_ = millis();
  OtpStoreEntry entry;
  if (!loadAccount(accountSlot_, &entry)) {
    if (!nextAccountSlot(1) && !loadAccount(accountSlot_, &entry)) {
      drawTwoLines("No accounts", "Add one first");
      return;
    }
  }

  if (entry.isHotp()) {
    drawTwoLines(entry.name, "HOTP unsupported");
    return;
  }
  if (entry.getAlgorithm() != OtpStoreAlgorithm::Sha1) {
    drawTwoLines(entry.name, "Need SHA1");
    return;
  }
  if (!rtcClock_.isTimeSet()) {
    drawTwoLines(entry.name, "RTC not set");
    return;
  }

  uint64_t unixTime = rtcClock_.getUnixTime();
  uint32_t step = entry.period == 0 ? OtpStoreEntry::defaultPeriod : entry.period;
  uint32_t code =
      Totp::generateSha1(entry.secret, entry.secretLen, unixTime, step, entry.getDigits());
  uint32_t remaining = step - (uint32_t)(unixTime % step);

  char codeText[12];
  formatCode(code, entry.getDigits(), codeText, sizeof(codeText));
  char bottom[24];
  char seconds[8];
  formatCode(remaining, 0, seconds, sizeof(seconds));
  size_t n = 0;
  while (entry.name[n] != '\0' && n + 1 < 16) {
    bottom[n] = entry.name[n];
    n++;
  }
  bottom[n++] = ' ';
  size_t s = 0;
  while (seconds[s] != '\0' && n + 2 < sizeof(bottom)) {
    bottom[n++] = seconds[s++];
  }
  if (n + 1 < sizeof(bottom)) {
    bottom[n++] = 's';
  }
  bottom[n] = '\0';

  size_t length = 0;
  while (codeText[length] != '\0') {
    length++;
  }
  uint8_t scale = 1;
  if (length * 6 * 3 <= Display::width) {
    scale = 3;
  } else if (length * 6 * 2 <= Display::width) {
    scale = 2;
  }
  uint8_t cell = (uint8_t)(6 * scale);
  uint8_t textWidth = (uint8_t)(length * cell);
  uint8_t x = (uint8_t)((Display::width - textWidth) / 2);
  uint8_t y = (uint8_t)((Display::height - 8 * scale) / 2 - 4);
  display_.clear();
  display_.text(x, y, codeText, scale);
  display_.text(0, 54, bottom, 1);
  display_.show();

  Serial.print(F("account="));
  Serial.print(entry.name);
  Serial.print(F(" code="));
  Serial.print(codeText);
  Serial.print(F(" valid_for="));
  Serial.print(remaining);
  Serial.println(F("s"));
}

void MenuController::drawAddAccount() {
  drawTwoLines("Add account", "Scan QR / Left=back");
}

void MenuController::drawConfirmErase() {
  drawTwoLines("Erase all?", "Right=yes Left=no");
}

void MenuController::showStatus(const char* text) {
  Text::copy(text, statusText_, sizeof(statusText_));
  statusUntilMs_ = millis() + 2000;
  Serial.println(text);
  if (mode_ == Mode::Menu) {
    drawMenu();
  }
}

bool MenuController::isStatusActive() const {
  return statusUntilMs_ != 0 && (int32_t)(millis() - statusUntilMs_) < 0;
}

void MenuController::handleMenuButtons() {
  Buttons::ButtonId id = buttons_.getPressedButton();
  if (id == Buttons::ButtonId::None) {
    return;
  }
  switch (id) {
    case Buttons::ButtonId::Up:
      if (menuIndex_ == 0) {
        menuIndex_ = (uint8_t)(menuCount_ - 1);
      } else {
        menuIndex_--;
      }
      statusUntilMs_ = 0;
      drawMenu();
      break;
    case Buttons::ButtonId::Down:
      menuIndex_ = (uint8_t)((menuIndex_ + 1) % menuCount_);
      statusUntilMs_ = 0;
      drawMenu();
      break;
    case Buttons::ButtonId::Left:
      if (menuItems_ == settingsItems) {
        enterMenu(rootItems, rootCount);
      }
      break;
    case Buttons::ButtonId::Right: {
      const Item& item = menuItems_[menuIndex_];
      if (item.children != 0 && item.childCount > 0) {
        enterMenu(item.children, item.childCount);
      } else {
        enterAction(item.action);
      }
      break;
    }
    case Buttons::ButtonId::None:
      break;
  }
}

void MenuController::handleAccountsButtons() {
  Buttons::ButtonId id = buttons_.getPressedButton();
  if (id == Buttons::ButtonId::None) {
    return;
  }
  switch (id) {
    case Buttons::ButtonId::Up:
      nextAccountSlot(-1);
      drawAccounts();
      break;
    case Buttons::ButtonId::Down:
      nextAccountSlot(1);
      drawAccounts();
      break;
    case Buttons::ButtonId::Left:
      leaveToMenu();
      break;
    case Buttons::ButtonId::Right:
    case Buttons::ButtonId::None:
      break;
  }
}

void MenuController::handleAddAccountButtons() {
  Buttons::ButtonId id = buttons_.getPressedButton();
  if (id == Buttons::ButtonId::None) {
    return;
  }
  switch (id) {
    case Buttons::ButtonId::Left:
      leaveToMenu();
      break;
    case Buttons::ButtonId::Up:
    case Buttons::ButtonId::Down:
    case Buttons::ButtonId::Right:
    case Buttons::ButtonId::None:
      break;
  }
}

void MenuController::handleConfirmButtons() {
  Buttons::ButtonId id = buttons_.getPressedButton();
  if (id == Buttons::ButtonId::None) {
    return;
  }
  switch (id) {
    case Buttons::ButtonId::Left:
      showStatus("Cancelled");
      leaveToMenu();
      break;
    case Buttons::ButtonId::Right:
      eepromStore_.eraseAll();
      showStatus("Erased");
      leaveToMenu();
      break;
    case Buttons::ButtonId::Up:
    case Buttons::ButtonId::Down:
    case Buttons::ButtonId::None:
      break;
  }
}

void MenuController::enterAction(Action action) {
  switch (action) {
    case Action::OpenAccounts:
      enterAccounts();
      break;
    case Action::OpenAddAccount:
      enterAddAccount();
      break;
    case Action::OpenSettings:
      enterMenu(settingsItems, settingsCount);
      break;
    case Action::UpdateClock:
      if (!gps_.isTimeValid()) {
        showStatus("No GPS fix");
      } else if (!rtcClock_.setUnixTime(gps_.getUnixTime())) {
        showStatus("RTC write fail");
      } else {
        showStatus("Clock updated");
      }
      break;
    case Action::SelfTest:
      if (Totp::selfTest()) {
        showStatus("Self-test PASS");
      } else {
        showStatus("Self-test FAIL");
      }
      break;
    case Action::EraseAll:
      mode_ = Mode::ConfirmErase;
      drawConfirmErase();
      break;
    case Action::PrintGps: {
      const char* msg = gps_.getLastMessage();
      if (msg[0] == '\0') {
        Serial.println(F("gps: (none)"));
        showStatus("No GPS data");
      } else {
        Serial.print(F("gps: "));
        Serial.println(msg);
        showStatus("GPS printed");
      }
      break;
    }
    case Action::PrintRtc: {
      if (!rtcClock_.isTimeSet()) {
        Serial.println(F("rtc: not set"));
        showStatus("RTC not set");
        break;
      }
      int year = 0;
      int month = 0;
      int day = 0;
      int hour = 0;
      int minute = 0;
      int second = 0;
      uint64_t unixTime = rtcClock_.getUnixTime();
      DateTime::partsFromUnix(unixTime, &year, &month, &day, &hour, &minute, &second);
      Serial.print(F("rtc: "));
      Serial.print(year);
      Serial.print('-');
      if (month < 10) {
        Serial.print('0');
      }
      Serial.print(month);
      Serial.print('-');
      if (day < 10) {
        Serial.print('0');
      }
      Serial.print(day);
      Serial.print(' ');
      if (hour < 10) {
        Serial.print('0');
      }
      Serial.print(hour);
      Serial.print(':');
      if (minute < 10) {
        Serial.print('0');
      }
      Serial.print(minute);
      Serial.print(':');
      if (second < 10) {
        Serial.print('0');
      }
      Serial.print(second);
      Serial.print(F(" unix="));
      printU64(unixTime);
      Serial.println();
      showStatus("RTC printed");
      break;
    }
    case Action::None:
      break;
  }
}

void MenuController::enterAccounts() {
  mode_ = Mode::Accounts;
  accountSlot_ = 0;
  if (!loadAccount(accountSlot_, 0)) {
    nextAccountSlot(1);
  }
  drawAccounts();
}

void MenuController::enterAddAccount() {
  mode_ = Mode::AddAccount;
  scanner_.clear();
  scanner_.listen();
  drawAddAccount();
}

bool MenuController::loadAccount(uint8_t slot, OtpStoreEntry* entry) {
  OtpStoreEntry local;
  OtpStoreEntry* out = entry != 0 ? entry : &local;
  if (!eepromStore_.read(slot, out) || !eepromStore_.isOccupied(*out)) {
    return false;
  }
  return true;
}

bool MenuController::nextAccountSlot(int delta) {
  uint8_t maxEntries = eepromStore_.getMaxEntries();
  if (maxEntries == 0) {
    return false;
  }
  uint8_t start = accountSlot_;
  for (uint8_t n = 0; n < maxEntries; n++) {
    if (delta >= 0) {
      accountSlot_ = (uint8_t)((accountSlot_ + 1) % maxEntries);
    } else {
      accountSlot_ = accountSlot_ == 0 ? (uint8_t)(maxEntries - 1) : (uint8_t)(accountSlot_ - 1);
    }
    if (loadAccount(accountSlot_, 0)) {
      return true;
    }
    if (accountSlot_ == start) {
      break;
    }
  }
  return loadAccount(accountSlot_, 0);
}

bool MenuController::saveScannedAccount(const char* url) {
  OtpAuth parsed;
  if (!OtpAuth::parse(url, &parsed)) {
    return false;
  }
  if (parsed.getType() != OtpAuthType::Totp) {
    return false;
  }
  if (parsed.getPeriod() == 0 || parsed.getPeriod() > 255) {
    return false;
  }
  if (parsed.getDigits() == 0 || parsed.getDigits() > OtpStoreEntry::maxDigits) {
    return false;
  }

  uint8_t secretBytes[OtpStoreEntry::secretMax];
  size_t secretLen = Totp::base32Decode(parsed.getSecret(), secretBytes, sizeof(secretBytes));
  if (secretLen == 0 || secretLen > OtpStoreEntry::secretMax) {
    return false;
  }

  uint8_t slot = eepromStore_.getFreeSlot();
  if (slot >= eepromStore_.getMaxEntries()) {
    return false;
  }

  OtpStoreEntry entry;
  if (!OtpStoreEntryBuilder()
           .setAlgorithm(algorithmFromName(parsed.getAlgorithm()))
           .setHotp(false)
           .setDigits((uint8_t)parsed.getDigits())
           .setPeriod((uint8_t)parsed.getPeriod())
           .setSecret(secretBytes, (uint8_t)secretLen)
           .setName(parsed.getLabel())
           .build(&entry)) {
    return false;
  }
  return eepromStore_.write(slot, entry);
}

void MenuController::seedDefaultAccountIfEmpty() {
  OtpStoreEntry entry;
  uint8_t maxEntries = eepromStore_.getMaxEntries();
  for (uint8_t i = 0; i < maxEntries; i++) {
    if (eepromStore_.read(i, &entry) && eepromStore_.isOccupied(entry)) {
      return;
    }
  }
  const char* url = "otpauth://totp/totp@authenticationtest.com?secret=I65VU7K5ZQL7WB4E";
  if (saveScannedAccount(url)) {
    Serial.println(F("Seeded default account."));
  }
}

void MenuController::formatCode(uint32_t code, uint32_t digits, char* out, size_t outLen) {
  char reversed[10];
  int length = 0;
  if (code == 0) {
    reversed[length++] = '0';
  } else {
    while (code > 0 && length < (int)sizeof(reversed)) {
      reversed[length++] = (char)('0' + (code % 10));
      code /= 10;
    }
  }
  if (digits > sizeof(reversed)) {
    digits = sizeof(reversed);
  }
  size_t pos = 0;
  for (uint32_t i = (uint32_t)length; i < digits && pos + 1 < outLen; i++) {
    out[pos++] = '0';
  }
  while (length > 0 && pos + 1 < outLen) {
    out[pos++] = reversed[--length];
  }
  out[pos] = '\0';
}

void MenuController::printU64(uint64_t value) {
  char digits[20];
  int length = 0;
  if (value == 0) {
    Serial.print('0');
    return;
  }
  while (value > 0 && length < (int)sizeof(digits)) {
    digits[length++] = (char)('0' + (value % 10));
    value /= 10;
  }
  while (length > 0) {
    Serial.print(digits[--length]);
  }
}

OtpStoreAlgorithm MenuController::algorithmFromName(const char* name) {
  if (name == 0 || Totp::algorithmIsSha1(name)) {
    return OtpStoreAlgorithm::Sha1;
  }
  size_t length = 0;
  while (name[length] != '\0') {
    length++;
  }
  if (Text::equalsCi(name, length, "sha256")) {
    return OtpStoreAlgorithm::Sha256;
  }
  if (Text::equalsCi(name, length, "sha512")) {
    return OtpStoreAlgorithm::Sha512;
  }
  return OtpStoreAlgorithm::Sha1;
}

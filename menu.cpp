#include "menu.h"

#include "date.h"
#include "flash.h"
#include "memory.h"
#include "text.h"
#include "totp.h"
#include "url.h"

#include <Arduino.h>

static const __FlashStringHelper* flashText(const char* text) {
  return reinterpret_cast<const __FlashStringHelper*>(text);
}

static const char updateClockLabel[] PROGMEM = "Update clock";
static const char setRtcFromGpsText[] PROGMEM = "Set RTC from GPS";
static const char selfTestLabel[] PROGMEM = "Self test";
static const char rfc6238Text[] PROGMEM = "RFC 6238 vectors";
static const char eraseAllLabel[] PROGMEM = "Erase all";
static const char clearAllAccountsText[] PROGMEM = "Clear all accounts";
static const char printGpsLabel[] PROGMEM = "Print GPS data";
static const char lastNmeaLineText[] PROGMEM = "Last NMEA line";
static const char printRtcLabel[] PROGMEM = "Print RTC clock";
static const char dateAndTimeText[] PROGMEM = "Date and time";

const MenuController::Item MenuController::settingsItems[] = {
    {updateClockLabel, setRtcFromGpsText, 0, Action::UpdateClock, 0},
    {selfTestLabel, rfc6238Text, 0, Action::SelfTest, 0},
    {eraseAllLabel, clearAllAccountsText, 0, Action::EraseAll, 0},
    {printGpsLabel, lastNmeaLineText, 0, Action::PrintGps, 0},
    {printRtcLabel, dateAndTimeText, 0, Action::PrintRtc, 0},
};

const uint8_t MenuController::settingsCount =
    (uint8_t)(sizeof(MenuController::settingsItems) / sizeof(MenuController::settingsItems[0]));

static const char accountsLabel[] PROGMEM = "Accounts";
static const char browseTotpCodesText[] PROGMEM = "Browse TOTP codes";
static const char addAccountLabel[] PROGMEM = "Add account";
static const char scanOtpauthQrText[] PROGMEM = "Scan otpauth QR";
static const char settingsLabel[] PROGMEM = "Settings";
static const char clockAndToolsText[] PROGMEM = "Clock and tools";
static const char defaultAccountUrl[] PROGMEM =
    "otpauth://totp/totp@authenticationtest.com?secret=I65VU7K5ZQL7WB4E";

const MenuController::Item MenuController::rootItems[] = {
    {accountsLabel, browseTotpCodesText, 0, Action::OpenAccounts, 0},
    {addAccountLabel, scanOtpauthQrText, 0, Action::OpenAddAccount, 0},
    {settingsLabel, clockAndToolsText, settingsItems, Action::OpenSettings, settingsCount},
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
          showStatus(F("Saved"));
          leaveToMenu();
        } else {
          showStatus(F("Scan failed"));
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

void MenuController::drawMenu() {
  if (menuItems_ == 0 || menuCount_ == 0) {
    return;
  }
  const Item& item = menuItems_[menuIndex_];
  if (isStatusActive()) {
    drawTwoLines(flashText(item.label), statusText_);
  } else {
    drawTwoLines(flashText(item.label), flashText(item.description));
  }
  Serial.print(F("menu="));
  Serial.print(flashText(item.label));
  Serial.print(F(": "));
  Serial.println(flashText(item.description));
}

void MenuController::drawAccounts() {
  lastAccountsDrawMs_ = millis();
  OtpStoreEntry entry;
  if (!loadAccount(accountSlot_, &entry)) {
    if (!nextAccountSlot(1) && !loadAccount(accountSlot_, &entry)) {
      drawTwoLines(F("No accounts"), F("Add one first"));
      return;
    }
  }

  if (entry.isHotp()) {
    drawTwoLines(entry.name, F("HOTP unsupported"));
    return;
  }
  if (entry.getAlgorithm() != OtpStoreAlgorithm::Sha1) {
    drawTwoLines(entry.name, F("Need SHA1"));
    return;
  }
  if (!rtcClock_.isTimeSet()) {
    drawTwoLines(entry.name, F("RTC not set"));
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
  drawTwoLines(F("Add account"), F("Scan QR / Left=back"));
}

void MenuController::drawConfirmErase() {
  drawTwoLines(F("Erase all?"), F("Right=yes Left=no"));
}

void MenuController::showStatus(const __FlashStringHelper* text) {
  const char* flash = reinterpret_cast<const char*>(text);
  size_t i = 0;
  while (i + 1 < sizeof(statusText_)) {
    char c = (char)readFlashByte(flash + i);
    statusText_[i] = c;
    if (c == '\0') {
      break;
    }
    i++;
  }
  statusText_[sizeof(statusText_) - 1] = '\0';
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
    case Buttons::ButtonId::Star:
      if (menuItems_ == settingsItems) {
        enterMenu(rootItems, rootCount);
      }
      break;
    case Buttons::ButtonId::Right:
    case Buttons::ButtonId::Hash: {
      const Item& item = menuItems_[menuIndex_];
      if (item.children != 0 && item.childCount > 0) {
        enterMenu(item.children, item.childCount);
      } else {
        enterAction(item.action);
      }
      break;
    }
    default:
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
    case Buttons::ButtonId::Star:
      leaveToMenu();
      break;
    default:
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
    case Buttons::ButtonId::Star:
      leaveToMenu();
      break;
    default:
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
    case Buttons::ButtonId::Star:
      showStatus(F("Cancelled"));
      leaveToMenu();
      break;
    case Buttons::ButtonId::Right:
    case Buttons::ButtonId::Hash:
      eepromStore_.eraseAll();
      showStatus(F("Erased"));
      leaveToMenu();
      break;
    default:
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
        showStatus(F("No GPS fix"));
      } else if (!rtcClock_.setUnixTime(gps_.getUnixTime())) {
        showStatus(F("RTC write fail"));
      } else {
        showStatus(F("Clock updated"));
      }
      break;
    case Action::SelfTest:
      if (Totp::selfTest()) {
        showStatus(F("Self-test PASS"));
      } else {
        showStatus(F("Self-test FAIL"));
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
        showStatus(F("No GPS data"));
      } else {
        Serial.print(F("gps: "));
        Serial.println(msg);
        showStatus(F("GPS printed"));
      }
      break;
    }
    case Action::PrintRtc: {
      if (!rtcClock_.isTimeSet()) {
        Serial.println(F("rtc: not set"));
        showStatus(F("RTC not set"));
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
      showStatus(F("RTC printed"));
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
  if (entry == 0) {
    OtpStoreEntry local;
    return eepromStore_.read(slot, &local) && eepromStore_.isOccupied(local);
  }
  return eepromStore_.read(slot, entry) && eepromStore_.isOccupied(*entry);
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

struct ScannedAccount {
  uint8_t secret[OtpStoreEntry::secretMax];
  uint8_t secretLen;
  char name[OtpStoreEntry::nameMax];
  char algorithm[8];
  uint8_t digits;
  uint8_t period;
};

static bool parseScannedAccount(const char* url, ScannedAccount* out) {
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
  size_t secretLen = Totp::base32Decode(parsed.getSecret(), out->secret, sizeof(out->secret));
  if (secretLen == 0 || secretLen > OtpStoreEntry::secretMax) {
    return false;
  }
  if (!Text::copy(parsed.getLabel(), out->name, sizeof(out->name))) {
    return false;
  }
  if (!Text::copy(parsed.getAlgorithm(), out->algorithm, sizeof(out->algorithm))) {
    return false;
  }
  out->secretLen = (uint8_t)secretLen;
  out->digits = (uint8_t)parsed.getDigits();
  out->period = (uint8_t)parsed.getPeriod();
  return true;
}

static bool hasStoredAccount(EepromStore& store) {
  OtpStoreEntry entry;
  uint8_t maxEntries = store.getMaxEntries();
  for (uint8_t i = 0; i < maxEntries; i++) {
    if (store.read(i, &entry) && store.isOccupied(entry)) {
      return true;
    }
  }
  return false;
}

bool MenuController::saveScannedAccount(const char* url) {
  ScannedAccount scanned;
  if (!parseScannedAccount(url, &scanned)) {
    return false;
  }

  uint8_t slot = eepromStore_.getFreeSlot();
  if (slot >= eepromStore_.getMaxEntries()) {
    return false;
  }

  OtpStoreEntry entry;
  if (!OtpStoreEntryBuilder()
           .setAlgorithm(algorithmFromName(scanned.algorithm))
           .setHotp(false)
           .setDigits(scanned.digits)
           .setPeriod(scanned.period)
           .setSecret(scanned.secret, scanned.secretLen)
           .setName(scanned.name)
           .build(&entry)) {
    return false;
  }
  return eepromStore_.write(slot, entry);
}

void MenuController::seedDefaultAccountIfEmpty() {
  if (hasStoredAccount(eepromStore_)) {
    return;
  }
  char url[80];
  if (!Text::copyFlash(defaultAccountUrl, url, sizeof(url))) {
    return;
  }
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
  if (Text::equalsFlashCi(name, length, PSTR("sha256"))) {
    return OtpStoreAlgorithm::Sha256;
  }
  if (Text::equalsFlashCi(name, length, PSTR("sha512"))) {
    return OtpStoreAlgorithm::Sha512;
  }
  return OtpStoreAlgorithm::Sha1;
}

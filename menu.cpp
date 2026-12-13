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

//static const char updateClockLabel[] PROGMEM = "Update clock";
static const char updateClockLabel[] PROGMEM = "GPS to RTC";
static const char setRtcFromGpsText[] PROGMEM = "Set RTC from GPS";
static const char setTimeLabel[] PROGMEM = "Set RTC";
static const char setTimeManualText[] PROGMEM = "Enter UTC on keypad";
#ifdef TOTP_SELF_TEST
static const char selfTestLabel[] PROGMEM = "Self test";
static const char rfc6238Text[] PROGMEM = "RFC 6238 vectors";
#endif
static const char eraseAllLabel[] PROGMEM = "Erase all";
static const char clearAllAccountsText[] PROGMEM = "Clear all accounts";
static const char printGpsLabel[] PROGMEM = "View GPS";
static const char lastNmeaLineText[] PROGMEM = "Live NMEA on OLED";
static const char printRtcLabel[] PROGMEM = "View RTC";
static const char dateAndTimeText[] PROGMEM = "View live clock (UTC)";
#ifdef VIEW_ICONS
static const char viewIconsLabel[] PROGMEM = "View icons";
static const char viewIconsText[] PROGMEM = "1/2 scale A=more";
#endif

const MenuController::Item MenuController::settingsItems[] = {
    {updateClockLabel, setRtcFromGpsText, 0, Action::UpdateClock, 0},
    {setTimeLabel, setTimeManualText, 0, Action::SetTimeManual, 0},
#ifdef TOTP_SELF_TEST
    {selfTestLabel, rfc6238Text, 0, Action::SelfTest, 0},
#endif
    {eraseAllLabel, clearAllAccountsText, 0, Action::EraseAll, 0},
    {printGpsLabel, lastNmeaLineText, 0, Action::PrintGps, 0},
    {printRtcLabel, dateAndTimeText, 0, Action::PrintRtc, 0},
#ifdef VIEW_ICONS
    {viewIconsLabel, viewIconsText, 0, Action::ShowIcons, 0},
#endif
};

const uint8_t MenuController::settingsCount =
    (uint8_t)(sizeof(MenuController::settingsItems) / sizeof(MenuController::settingsItems[0]));

#ifdef VIEW_ICONS
const uint8_t MenuController::iconGalleryCharCount =
    (uint8_t)(2u + (uint8_t)('Z' - ' ') + 1u);

char MenuController::iconGalleryCharAt(uint8_t index) {
  if (index == 0) {
    return Display::iconConnected;
  }
  if (index == 1) {
    return Display::iconNotConnected;
  }
  index = (uint8_t)(index - 2u);
  if (index > (uint8_t)('Z' - ' ')) {
    return '\0';
  }
  return (char)(' ' + index);
}
#endif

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
  lastCodeText_[0] = '\0';
}

bool MenuController::begin() {
  seedDefaultAccountIfEmpty();
  enterMenu(rootItems, rootCount);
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
      if (mode_ == Mode::Accounts && (millis() - lastAccountsDrawMs_) >= 250) {
        drawAccounts(false);
      }
      if (mode_ == Mode::Accounts) {
        handleAccountsButtons();
      }
      break;
    case Mode::AddAccount:
      handleAddAccountButtons();
      if (scanner_.hasScan()) {
        const char* url = scanner_.getText();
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
    case Mode::GpsView:
      handleGpsViewButtons();
      if (mode_ == Mode::GpsView) {
        const bool waiting = gps_.getLastMessage()[0] == '\0';
        if (gps_.rmcSeq() != lastGpsRmcSeq_ ||
            (waiting && (millis() - lastGpsDrawMs_) >= 500)) {
          drawGpsView();
        }
        handleGpsViewButtons();
      }
      break;
    case Mode::RtcView:
      handleRtcViewButtons();
      if (mode_ == Mode::RtcView && (millis() - lastAccountsDrawMs_) >= 1000) {
        drawRtcView();
      }
      break;
    case Mode::SetTime:
      handleSetTimeButtons();
      break;
#ifdef VIEW_ICONS
    case Mode::IconGallery:
      handleIconGalleryButtons();
      break;
#endif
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
  scanner_.stop();
  scanner_.clear();
  gps_.stop();
  enterMenu(rootItems, rootCount);
}

void MenuController::drawMenu() {
  if (menuItems_ == 0 || menuCount_ == 0) {
    return;
  }
  const Item& item = menuItems_[menuIndex_];
  display_.clear();
  display_.text(0, 8, flashText(item.label), 2);
  if (isStatusActive()) {
    display_.text(0, 40, statusText_, 1);
  } else {
    display_.text(0, 40, flashText(item.description), 1);
  }
  display_.show();
}

void MenuController::drawAccounts(bool force) {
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
  uint32_t phase = (uint32_t)(unixTime % step);
  uint32_t remaining = phase == 0 ? step : (uint32_t)(step - phase);
  uint32_t counter = (uint32_t)(unixTime / step);
  if (!force && remaining == lastAccountsRemaining_ && counter == lastTotpCounter_) {
    return;
  }

  char codeText[12];
  if (force || counter != lastTotpCounter_ || lastCodeText_[0] == '\0') {
    uint32_t code =
        Totp::generateSha1(entry.secret, entry.secretLen, unixTime, step, entry.getDigits());
    formatCode(code, entry.getDigits(), codeText, sizeof(codeText));
    size_t i = 0;
    while (codeText[i] != '\0' && i + 1 < sizeof(lastCodeText_)) {
      lastCodeText_[i] = codeText[i];
      i++;
    }
    lastCodeText_[i] = '\0';
    lastTotpCounter_ = counter;
  } else {
    size_t i = 0;
    while (lastCodeText_[i] != '\0' && i + 1 < sizeof(codeText)) {
      codeText[i] = lastCodeText_[i];
      i++;
    }
    codeText[i] = '\0';
  }
  lastAccountsRemaining_ = remaining;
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
}

void MenuController::drawAddAccount() {
  drawTwoLines(F("Add account"), F("Scan QR / Left=back"));
}

void MenuController::drawConfirmErase() {
  drawTwoLines(F("Erase all?"), F("Right=yes Left=no"));
}

void MenuController::drawGpsView() {
  lastGpsDrawMs_ = millis();
  lastGpsRmcSeq_ = gps_.rmcSeq();
  const char* msg = gps_.getLastMessage();
  static const uint8_t gpsRowY[] = {0, 16, 32, 48};
  static const size_t row0NmeaChars = 20;
  static const size_t rowNmeaChars = 21;
  char lines[4][22];
  const char icon =
      gps_.isTimeValid() ? Display::iconConnected : Display::iconNotConnected;

  for (uint8_t row = 0; row < 4; row++) {
    lines[row][0] = '\0';
  }

  if (msg[0] == '\0') {
    lines[0][0] = icon;
    lines[0][1] = '\0';
  } else {
    size_t offset = 0;
    lines[0][0] = icon;
    size_t j = 1;
    while (j < 1 + row0NmeaChars && msg[offset] != '\0') {
      lines[0][j++] = msg[offset++];
    }
    lines[0][j] = '\0';
    for (uint8_t row = 1; row < 4; row++) {
      j = 0;
      while (j < rowNmeaChars && msg[offset] != '\0') {
        lines[row][j++] = msg[offset++];
      }
      lines[row][j] = '\0';
    }
  }

  display_.clear();
  for (uint8_t row = 0; row < 4; row++) {
    if (lines[row][0] != '\0') {
      display_.text(0, gpsRowY[row], lines[row], 1);
    }
  }
  if (msg[0] == '\0') {
    display_.text(0, gpsRowY[1], F("waiting"), 1);
  }
  display_.show();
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
      lastAccountsRemaining_ = 0xFFFFFFFFu;
      lastTotpCounter_ = 0xFFFFFFFFu;
      lastCodeText_[0] = '\0';
      drawAccounts(true);
      break;
    case Buttons::ButtonId::Down:
      nextAccountSlot(1);
      lastAccountsRemaining_ = 0xFFFFFFFFu;
      lastTotpCounter_ = 0xFFFFFFFFu;
      lastCodeText_[0] = '\0';
      drawAccounts(true);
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

void MenuController::handleGpsViewButtons() {
  Buttons::ButtonId id = buttons_.getPressedButton();
  if (id == Buttons::ButtonId::None) {
    return;
  }
  switch (id) {
    case Buttons::ButtonId::Left:
    case Buttons::ButtonId::Star:
    case Buttons::ButtonId::C:
      gps_.stop();
      enterMenu(settingsItems, settingsCount);
      break;
    default:
      break;
  }
}

#ifdef VIEW_ICONS
void MenuController::drawIconGallery() {
  const uint8_t scale = iconViewScale_;
  uint8_t perLine = (uint8_t)(Display::width / (6u * scale));
  if (perLine == 0) {
    return;
  }
  if (perLine > 21) {
    perLine = 21;
  }
  const uint8_t perPage = (uint8_t)(perLine * 3u);
  if (iconGalleryOffset_ >= iconGalleryCharCount) {
    iconGalleryOffset_ = 0;
  }
  static const uint8_t glyphRowY[] = {0, 16, 32};
  char lines[3][22];
  uint8_t index = iconGalleryOffset_;
  for (uint8_t row = 0; row < 3; row++) {
    uint8_t col = 0;
    while (col < perLine && index < iconGalleryCharCount) {
      lines[row][col] = iconGalleryCharAt(index);
      col++;
      index++;
    }
    lines[row][col] = '\0';
  }
  display_.clear();
  for (uint8_t i = 0; i < 3; i++) {
    if (lines[i][0] != '\0') {
      display_.text(0, glyphRowY[i], lines[i], scale);
    }
  }
  if (iconGalleryCharCount > perPage) {
    display_.text(0, 48, F("1/2 A=*"), 1);
  } else {
    display_.text(0, 48, F("1=1x 2=2x *"), 1);
  }
  display_.show();
}

void MenuController::handleIconGalleryButtons() {
  Buttons::ButtonId id = buttons_.getPressedButton();
  if (id == Buttons::ButtonId::None) {
    return;
  }
  switch (id) {
    case Buttons::ButtonId::Digit1:
      iconViewScale_ = 1;
      iconGalleryOffset_ = 0;
      drawIconGallery();
      break;
    case Buttons::ButtonId::Up:  // keypad 2
      iconViewScale_ = 2;
      iconGalleryOffset_ = 0;
      drawIconGallery();
      break;
    case Buttons::ButtonId::A: {
      uint8_t perLine = (uint8_t)(Display::width / (6u * iconViewScale_));
      if (perLine > 21) {
        perLine = 21;
      }
      const uint8_t perPage = (uint8_t)(perLine * 3u);
      if (perPage == 0) {
        break;
      }
      iconGalleryOffset_ = (uint8_t)(iconGalleryOffset_ + perPage);
      if (iconGalleryOffset_ >= iconGalleryCharCount) {
        iconGalleryOffset_ = 0;
      }
      drawIconGallery();
      break;
    }
    case Buttons::ButtonId::Left:
    case Buttons::ButtonId::Star:
      enterMenu(settingsItems, settingsCount);
      break;
    default:
      break;
  }
}
#endif

void MenuController::handleRtcViewButtons() {
  Buttons::ButtonId id = buttons_.getPressedButton();
  if (id == Buttons::ButtonId::None) {
    return;
  }
  switch (id) {
    case Buttons::ButtonId::Left:
    case Buttons::ButtonId::Star:
      enterMenu(settingsItems, settingsCount);
      break;
    default:
      break;
  }
}

void MenuController::drawRtcView() {
  lastAccountsDrawMs_ = millis();
  if (!rtcClock_.isTimeSet()) {
    drawTwoLines(F("RTC not set"), F("Left=back"));
    return;
  }
  int year = 0;
  int month = 0;
  int day = 0;
  int hour = 0;
  int minute = 0;
  int second = 0;
  DateTime::partsFromUnix(rtcClock_.getUnixTime(), &year, &month, &day, &hour, &minute, &second);
  char line[22];
  write2Digits(line, year / 100);
  write2Digits(line + 2, year % 100);
  line[4] = '-';
  write2Digits(line + 5, month);
  line[7] = '-';
  write2Digits(line + 8, day);
  line[10] = ' ';
  write2Digits(line + 11, hour);
  line[13] = ':';
  write2Digits(line + 14, minute);
  line[16] = ':';
  write2Digits(line + 17, second);
  line[19] = '\0';
  drawTwoLines(F("RTC UTC Left=back"), line);
}

void MenuController::write2Digits(char* out, int value) {
  out[0] = (char)('0' + ((value / 10) % 10));
  out[1] = (char)('0' + (value % 10));
}

int MenuController::digitFromButton(Buttons::ButtonId id) {
  switch (id) {
    case Buttons::ButtonId::Digit0:
      return 0;
    case Buttons::ButtonId::Digit1:
      return 1;
    case Buttons::ButtonId::Up:
      return 2;
    case Buttons::ButtonId::Digit3:
      return 3;
    case Buttons::ButtonId::Left:
      return 4;
    case Buttons::ButtonId::Digit5:
      return 5;
    case Buttons::ButtonId::Right:
      return 6;
    case Buttons::ButtonId::Digit7:
      return 7;
    case Buttons::ButtonId::Down:
      return 8;
    case Buttons::ButtonId::Digit9:
      return 9;
    default:
      return -1;
  }
}

void MenuController::drawSetTime() {
  char line[22];
  // YYYY-MM-DD HH:MM:SS = 19 chars. Digit index 0..13 maps to these columns.
  static const uint8_t digitColumn[] = {0, 1, 2, 3, 5, 6, 8, 9, 11, 12, 14, 15, 17, 18};
  line[0] = setTimeDigits_[0];
  line[1] = setTimeDigits_[1];
  line[2] = setTimeDigits_[2];
  line[3] = setTimeDigits_[3];
  line[4] = '-';
  line[5] = setTimeDigits_[4];
  line[6] = setTimeDigits_[5];
  line[7] = '-';
  line[8] = setTimeDigits_[6];
  line[9] = setTimeDigits_[7];
  line[10] = ' ';
  line[11] = setTimeDigits_[8];
  line[12] = setTimeDigits_[9];
  line[13] = ':';
  line[14] = setTimeDigits_[10];
  line[15] = setTimeDigits_[11];
  line[16] = ':';
  line[17] = setTimeDigits_[12];
  line[18] = setTimeDigits_[13];
  line[19] = '\0';

  char mark[22];
  for (uint8_t i = 0; i < 19; i++) {
    mark[i] = ' ';
  }
  uint8_t pos = setTimePos_;
  if (pos > 13) {
    pos = 13;
  }
  mark[digitColumn[pos]] = '^';
  mark[19] = '\0';

  display_.clear();
  display_.text(0, 0, line, 1);
  display_.text(0, 16, mark, 1);
  display_.text(0, 32, F("UTC A< B>"), 1);
  display_.text(0, 48, F("#ok *back"), 1);
  display_.show();
}

void MenuController::handleSetTimeButtons() {
  Buttons::ButtonId id = buttons_.getPressedButton();
  if (id == Buttons::ButtonId::None) {
    return;
  }

  int digit = digitFromButton(id);
  if (digit >= 0) {
    if (setTimePos_ > 13) {
      setTimePos_ = 13;
    }
    setTimeDigits_[setTimePos_] = (char)('0' + digit);
    if (setTimePos_ < 13) {
      setTimePos_++;
    }
    drawSetTime();
    return;
  }

  switch (id) {
    case Buttons::ButtonId::A:
      if (setTimePos_ > 0) {
        setTimePos_--;
      }
      drawSetTime();
      break;
    case Buttons::ButtonId::B:
      if (setTimePos_ < 13) {
        setTimePos_++;
      }
      drawSetTime();
      break;
    case Buttons::ButtonId::C:
    case Buttons::ButtonId::Star:
      enterMenu(settingsItems, settingsCount);
      break;
    case Buttons::ButtonId::D:
    case Buttons::ButtonId::Hash:
      if (applySetTime()) {
        enterMenu(settingsItems, settingsCount);
        showStatus(F("Time set"));
      } else {
        showStatus(F("Bad date/time"));
        drawSetTime();
      }
      break;
    default:
      break;
  }
}

bool MenuController::applySetTime() {
  int year = (setTimeDigits_[0] - '0') * 1000 + (setTimeDigits_[1] - '0') * 100 +
             (setTimeDigits_[2] - '0') * 10 + (setTimeDigits_[3] - '0');
  int month = (setTimeDigits_[4] - '0') * 10 + (setTimeDigits_[5] - '0');
  int day = (setTimeDigits_[6] - '0') * 10 + (setTimeDigits_[7] - '0');
  int hour = (setTimeDigits_[8] - '0') * 10 + (setTimeDigits_[9] - '0');
  int minute = (setTimeDigits_[10] - '0') * 10 + (setTimeDigits_[11] - '0');
  int second = (setTimeDigits_[12] - '0') * 10 + (setTimeDigits_[13] - '0');
  uint64_t unixTime = 0;
  if (!DateTime::unixFromParts(year, month, day, hour, minute, second, &unixTime)) {
    return false;
  }
  return rtcClock_.setUnixTime(unixTime);
}

void MenuController::syncRtcFromGps() {
  drawTwoLines(F("GPS wait"), F("Left=cancel"));
  gps_.listen();
  uint32_t start = millis();
  bool cancelled = false;
  while (!gps_.isTimeValid()) {
    gps_.update();
    buttons_.update();
    Buttons::ButtonId id = buttons_.getPressedButton();
    if (id == Buttons::ButtonId::Left || id == Buttons::ButtonId::Star) {
      cancelled = true;
      break;
    }
    if ((int32_t)(millis() - start) >= 5000) {
      break;
    }
  }
  if (cancelled) {
    showStatus(F("Cancelled"));
  } else if (!gps_.isTimeValid()) {
    showStatus(F("No GPS fix"));
  } else if (!rtcClock_.setUnixTime(gps_.getUnixTime())) {
    showStatus(F("RTC write fail"));
  } else {
    showStatus(F("Clock updated"));
  }
  gps_.stop();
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
      syncRtcFromGps();
      break;
    case Action::SetTimeManual:
      enterSetTime();
      break;
#ifdef TOTP_SELF_TEST
    case Action::SelfTest:
      if (Totp::selfTest()) {
        showStatus(F("Self-test PASS"));
      } else {
        showStatus(F("Self-test FAIL"));
      }
      break;
#endif
    case Action::EraseAll:
      mode_ = Mode::ConfirmErase;
      drawConfirmErase();
      break;
    case Action::PrintGps:
      enterGpsView();
      break;
    case Action::PrintRtc:
      enterRtcView();
      break;
#ifdef VIEW_ICONS
    case Action::ShowIcons:
      enterIconGallery();
      break;
#endif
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
  lastAccountsRemaining_ = 0xFFFFFFFFu;
  lastTotpCounter_ = 0xFFFFFFFFu;
  lastCodeText_[0] = '\0';
  drawAccounts(true);
}

void MenuController::enterAddAccount() {
  mode_ = Mode::AddAccount;
  scanner_.clear();
  scanner_.listen();
  drawAddAccount();
}

void MenuController::enterGpsView() {
  mode_ = Mode::GpsView;
  lastGpsRmcSeq_ = 0xFF;
  gps_.listen();
  drawGpsView();
}

void MenuController::enterRtcView() {
  mode_ = Mode::RtcView;
  drawRtcView();
}

#ifdef VIEW_ICONS
void MenuController::enterIconGallery() {
  mode_ = Mode::IconGallery;
  iconViewScale_ = 1;
  iconGalleryOffset_ = 0;
  drawIconGallery();
}
#endif

void MenuController::enterSetTime() {
  mode_ = Mode::SetTime;
  int year = 2026;
  int month = 1;
  int day = 1;
  int hour = 0;
  int minute = 0;
  int second = 0;
  if (rtcClock_.isTimeSet()) {
    DateTime::partsFromUnix(rtcClock_.getUnixTime(), &year, &month, &day, &hour, &minute, &second);
  }
  write2Digits(setTimeDigits_, year / 100);
  write2Digits(setTimeDigits_ + 2, year % 100);
  write2Digits(setTimeDigits_ + 4, month);
  write2Digits(setTimeDigits_ + 6, day);
  write2Digits(setTimeDigits_ + 8, hour);
  write2Digits(setTimeDigits_ + 10, minute);
  write2Digits(setTimeDigits_ + 12, second);
  setTimeDigits_[14] = '\0';
  setTimePos_ = 0;
  drawSetTime();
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
  saveScannedAccount(url);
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

#pragma once

#include "button.h"
#include "clock.h"
#include "display.h"
#include "gps.h"
#include "memory.h"
#include "module.h"
#include "scanner.h"
#include "totp.h"

#include <stdint.h>

// Settings > View icons. Uncomment on the Uno to include it (uses flash).
// Host lint enables it automatically because ARDUINO is not defined there.
//#define VIEW_ICONS
#if !defined(VIEW_ICONS) && !defined(ARDUINO)
#define VIEW_ICONS
#endif

// Button-driven UI: root menu, accounts TOTP view, QR add-account, and settings.
class MenuController : public Module {
 public:
  MenuController(RtcClock& rtcClock, Gps& gps, Display& display, Scanner& scanner,
                 Buttons& buttons, EepromStore& eepromStore);

  bool begin() override;
  // Call every loop after gps/scanner/buttons update.
  void update() override;

 private:
  enum class Mode : uint8_t {
    Menu,
    Accounts,
    AddAccount,
    ConfirmErase,
    GpsView,
    RtcView,
    SetTime,
#ifdef VIEW_ICONS
    IconGallery
#endif
  };

  enum class Action : uint8_t {
    None = 0,
    OpenAccounts,
    OpenAddAccount,
    OpenSettings,
    UpdateClock,
    SetTimeManual,
#ifdef TOTP_SELF_TEST
    SelfTest,
#endif
    EraseAll,
    PrintGps,
    PrintRtc,
#ifdef VIEW_ICONS
    ShowIcons,
#endif
  };

  struct Item {
    const char* label;
    const char* description;
    const Item* children;
    Action action;
    uint8_t childCount;
  };

  RtcClock& rtcClock_;
  Gps& gps_;
  Display& display_;
  Scanner& scanner_;
  Buttons& buttons_;
  EepromStore& eepromStore_;

  Mode mode_ = Mode::Menu;
  const Item* menuItems_ = 0;
  uint8_t menuCount_ = 0;
  uint8_t menuIndex_ = 0;
  uint8_t accountSlot_ = 0;
  uint32_t statusUntilMs_ = 0;
  char statusText_[24];
  uint32_t lastAccountsDrawMs_ = 0;
  uint32_t lastAccountsRemaining_ = 0xFFFFFFFFu;
  uint32_t lastTotpCounter_ = 0xFFFFFFFFu;
  char lastCodeText_[12];
  uint32_t lastGpsDrawMs_ = 0;
  uint8_t lastGpsRmcSeq_ = 0;
  char setTimeDigits_[15];
  uint8_t setTimePos_ = 0;
#ifdef VIEW_ICONS
  uint8_t iconViewScale_ = 1;
  uint8_t iconGalleryOffset_ = 0;

  static char iconGalleryCharAt(uint8_t index);
  static const uint8_t iconGalleryCharCount;
#endif

  void drawMenu();
  void drawAccounts(bool force);
  void drawAddAccount();
  void drawConfirmErase();
  void drawGpsView();
  void drawRtcView();
  void drawSetTime();
#ifdef VIEW_ICONS
  void drawIconGallery();
#endif
  // Top and bottom are either RAM strings or __FlashStringHelper* (F / PROGMEM).
  template <typename Top, typename Bottom>
  void drawTwoLines(Top top, Bottom bottom) {
    display_.clear();
    if (top != 0) {
      display_.text(0, 8, top, 1);
    }
    if (bottom != 0) {
      display_.text(0, 40, bottom, 1);
    }
    display_.show();
  }
  void showStatus(const __FlashStringHelper* text);
  bool isStatusActive() const;

  void handleMenuButtons();
  void handleAccountsButtons();
  void handleAddAccountButtons();
  void handleConfirmButtons();
  void handleGpsViewButtons();
  void handleRtcViewButtons();
  void handleSetTimeButtons();
#ifdef VIEW_ICONS
  void handleIconGalleryButtons();
#endif
  void enterAction(Action action);
  void syncRtcFromGps();
  void enterMenu(const Item* items, uint8_t count);
  void enterAccounts();
  void enterAddAccount();
  void enterGpsView();
  void enterRtcView();
  void enterSetTime();
#ifdef VIEW_ICONS
  void enterIconGallery();
#endif
  void leaveToMenu();
  bool applySetTime();

  bool nextAccountSlot(int delta);
  bool loadAccount(uint8_t slot, class OtpStoreEntry* entry);
  bool saveScannedAccount(const char* url);
  void seedDefaultAccountIfEmpty();

  static void formatCode(uint32_t code, uint32_t digits, char* out, size_t outLen);
  static OtpStoreAlgorithm algorithmFromName(const char* name);
  static int digitFromButton(Buttons::ButtonId id);
  static void write2Digits(char* out, int value);

  static const Item rootItems[];
  static const Item settingsItems[];
  static const uint8_t rootCount;
  static const uint8_t settingsCount;
};

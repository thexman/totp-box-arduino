#pragma once

#include "button.h"
#include "clock.h"
#include "display.h"
#include "gps.h"
#include "memory.h"
#include "module.h"
#include "scanner.h"

#include <stdint.h>

// Button-driven UI: root menu, accounts TOTP view, QR add-account, and settings.
class MenuController : public Module {
 public:
  MenuController(RtcClock& rtcClock, Gps& gps, Display& display, Scanner& scanner,
                 Buttons& buttons, EepromStore& eepromStore);

  bool begin() override;
  // Call every loop after gps/scanner/buttons update.
  void update() override;

 private:
  enum class Mode : uint8_t { Menu, Accounts, AddAccount, ConfirmErase };

  enum class Action : uint8_t {
    None = 0,
    OpenAccounts,
    OpenAddAccount,
    OpenSettings,
    UpdateClock,
    SelfTest,
    EraseAll,
    PrintGps,
    PrintRtc,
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

  void drawMenu();
  void drawAccounts();
  void drawAddAccount();
  void drawConfirmErase();
  void drawTwoLines(const char* top, const char* bottom);
  void showStatus(const char* text);
  bool isStatusActive() const;

  void handleMenuButtons();
  void handleAccountsButtons();
  void handleAddAccountButtons();
  void handleConfirmButtons();
  void enterAction(Action action);
  void enterMenu(const Item* items, uint8_t count);
  void enterAccounts();
  void enterAddAccount();
  void leaveToMenu();

  bool nextAccountSlot(int delta);
  bool loadAccount(uint8_t slot, class OtpStoreEntry* entry);
  bool saveScannedAccount(const char* url);
  void seedDefaultAccountIfEmpty();

  static void formatCode(uint32_t code, uint32_t digits, char* out, size_t outLen);
  static void printU64(uint64_t value);
  static OtpStoreAlgorithm algorithmFromName(const char* name);

  static const Item rootItems[];
  static const Item settingsItems[];
  static const uint8_t rootCount;
  static const uint8_t settingsCount;
};

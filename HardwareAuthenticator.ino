// Hardware TOTP authenticator.
//
// Keypad menu on the OLED: browse accounts, scan a QR to add one, and run
// settings (GPS clock sync, self-test, erase, Serial dumps).

#include "button.h"
#include "clock.h"
#include "display.h"
#include "gps.h"
#include "memory.h"
#include "menu.h"
#include "module.h"
#include "scanner.h"

static RtcClock rtcClock;
static Gps gps;
static Display display;
static Scanner scanner;
static Buttons buttons;
static EepromStore eepromStore;
static MenuController menu(rtcClock, gps, display, scanner, buttons, eepromStore);

static void pollWhileBusy() {
  buttons.update();
}

static Module* const modules[] = {
    &rtcClock,
    &display,
    &buttons,
    &gps,
    &scanner,
    &menu,
};
static const uint8_t moduleCount = sizeof(modules) / sizeof(modules[0]);

void setup() {
  Serial.begin(115200);

  for (uint8_t i = 0; i < moduleCount; i++) {
    modules[i]->begin();
  }
  display.setBusyYield(pollWhileBusy);

}

void loop() {
  for (uint8_t i = 0; i < moduleCount; i++) {
    modules[i]->update();
  }
}

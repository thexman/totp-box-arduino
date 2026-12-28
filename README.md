# Hardware Authenticator

A TOTP authenticator skeleton. The same SHA-1 and TOTP code runs on an Arduino board and on a PC. The board prints a new code on Serial and on the OLED each time step. The PC program prints codes from the system clock.

The default credential is:

```text
otpauth://totp/totp@authenticationtest.com?secret=I65VU7K5ZQL7WB4E
```

Accounts live in onboard EEPROM. On first boot with an empty store the sketch seeds the default test account. Use the button menu to browse codes, scan a new otpauth QR, or open Settings.

## Layout

| File | Role |
| --- | --- |
| `sha1.h`, `sha1.cpp` | `Sha1` and `Sha1::hmac`. No Arduino headers, so the PC build uses the same file. |
| `text.h`, `text.cpp` | `Text` helpers used by TOTP and URL parsing. |
| `date.h`, `date.cpp` | `DateTime` UTC calendar conversion shared by the RTC and GPS modules. |
| `totp.h`, `totp.cpp` | `Totp` Base32 decode and HMAC-SHA1 TOTP. |
| `url.h`, `url.cpp` | `OtpAuth` otpauth URI parsing. |
| `module.h` | `Module` interface: `begin()` and `update()`. |
| `clock.h`, `clock.cpp` | `RtcClock` Unix time from the RUIZHI DS3231 over I2C. |
| `display.h`, `display.cpp` | `Display` SH1106 OLED (GME12864-80) over I2C. |
| `gps.h`, `gps.cpp` | `Gps` ATGM336H. Reads UTC date and time from a valid RMC sentence (`$GNRMC`). |
| `scanner.h`, `scanner.cpp` | `Scanner` GM865 TTL. Reads decoded barcode and QR payload text. |
| `button.h`, `button.cpp` | `Buttons` 4x4 matrix keypad with debounce. |
| `memory.h`, `memory.cpp` | `OtpStoreEntry`, `OtpStoreEntryBuilder`, and `EepromStore` for board EEPROM. |
| `menu.h`, `menu.cpp` | OLED button menu: accounts, add via QR, settings actions. |
| `HardwareAuthenticator.ino` | Sketch. Starts hardware and runs `MenuController`. |
| `pc/pc_main.cpp` | PC `main`. Uses `time()` instead of `RtcClock`. |
| `test/totp_test.cpp` | Host checks for SHA-1, HMAC, the RFC vectors, and URL parsing. |
| `Makefile` | Builds and runs the PC program, the host checks, and the naming check. |
| `.clang-tidy` | Requires PascalCase types and camelCase identifiers. |
| `lint/Arduino.h` | Stand-in header so `make lint` can read the sketch. |

The Arduino IDE compiles the `.cpp` files next to the sketch. `pc/` and `test/` are outside that build. Hardware modules and `menu.cpp` include Arduino headers, so only the sketch links them.

## How a code is produced

Both programs follow the same steps.

1. `OtpAuth::parse(url, &auth)` reads an `otpauth://` URI into fixed arrays on `OtpAuth`. The rules are those in [draft-andesco-otpauth-uri-01](https://datatracker.ietf.org/doc/draft-andesco-otpauth-uri/01/). The secret stays Base32 text. A missing algorithm, digit count, or TOTP period becomes `SHA1`, 6, and 30. A digit count that is present must be greater than 3. `label` is the account. `issuer` is the issuer parameter, or the label prefix (`Example:alice`) when that parameter is absent. `counter` is kept for HOTP and `period` for TOTP.

2. `Totp::algorithmIsSha1` accepts a null algorithm, an empty string, or `SHA1` in any letter case. `SHA256` and `SHA512` parse, and code generation stops there. This tree only implements HMAC-SHA1.

3. `Totp::base32Decode` turns `auth.secret` into the HMAC key.

4. `Totp::generateSha1` computes the RFC 6238 code. The moving factor is `unixTime / period`, packed as an 8-byte big-endian counter. HMAC-SHA1 and the RFC 4226 truncation produce an integer, which is reduced modulo `10^digits`.

`Totp::selfTest` checks the SHA-1 vectors in RFC 6238 and HOTP counter 0 from RFC 4226. The sketch and the PC program both print whether that test passed. It uses the RFC test secret, so it stays valid when the device URL changes.

## Arduino

Open this folder in the Arduino IDE and set the Serial Monitor to 115200 baud. Connect the GME12864-80 to the board's I2C pins (SDA and SCL) at address `0x3C`.

### Menu

OLED shows **Label** on the top line and **Description** on the bottom. The keypad cluster `2` `8` `4` `6` moves through the menu. `*` matches `4` (back) and `#` matches `6` (confirm).

| Key | Menu | Accounts | Add account | Confirm erase |
| --- | --- | --- | --- | --- |
| 2 / 8 | previous / next item | previous / next account | — | — |
| 6 / # | enter / run | — | — | yes |
| 4 / * | back (from Settings) | back to menu | cancel | no |

Root items: Accounts, Add account, Settings. Settings: Update clock, Set date/time, Self test (if `TOTP_SELF_TEST` in `totp.h`), Erase all, View GPS, View RTC, View icons if `VIEW_ICONS` in `menu.h` (keypad **1** = scale 1, **2** = scale 2, **A** = next page, **\*** back).

Accounts draws the TOTP code (large) and `name` plus remaining seconds. Add account listens on the scanner SoftSerial until an `otpauth://` QR is decoded. Erase all asks for confirmation first.

### Hardware notes

The RUIZHI RTC module (DS3231, I2C address `0x68`) shares SDA and SCL with the OLED. Prefer **Settings > Update clock** once GPS has a fix. You can still set `initialUnixTime` in `clock.cpp` for a one-shot write.

The ATGM336H GPS+BeiDou TX pin connects to Arduino pin 4. The GM865 scanner TX pin connects to pin 6 and its RX pin to pin 5. The 4x4 keypad uses pins 7–12 and A0/A1 (rows on 7–10, columns on 11, 12, A0, A1). Those pins avoid the GPS and scanner serial links.

Credentials use the microcontroller EEPROM (`OtpStoreEntry` / `EepromStore`). The I2C EEPROM on the RTC board at `0x57` is still unused.

## PC

The Makefile needs `make` and `g++` or `clang++`. `make lint` also needs `clang-tidy`.

```bash
make            # build the PC program into build/totp
make run        # print a new code every 30 seconds, Ctrl+C to stop
make once       # print the current code and exit
make once URL='otpauth://...'
make verify SECRET=... CODE=... DIGITS=6
make test       # SHA-1, HMAC, RFC vectors, and URL parsing
make lint       # fail if a name breaks the style
```

With no `URL`, the program uses the default above. `build/` holds the compiled binaries.

## Naming

Types and enumerators use PascalCase (`OtpAuth`, `ButtonId::Up`). Functions, methods, variables, members, parameters, and constants use camelCase (`parse`, `secretUrl`, `stepSeconds`). Property accessors use `get` / `set` prefixes (`getDigits`, `setFlags`). Boolean accessors use `is` / `has` / `was` (`isHotp`, `hasScan`) without a `get` prefix. Private members may end with `_`.

`setup`, `loop`, and `main` stay as they are. The Arduino IDE requires `setup` and `loop`. `.clang-tidy` encodes the rule, and `make lint` reports a name that breaks it.

## Referenced documentation

* [draft-andesco-otpauth-uri-01](https://datatracker.ietf.org/doc/draft-andesco-otpauth-uri/01/) defines the `otpauth://` URI: type, label, and the `secret`, `issuer`, `algorithm`, `digits`, `period`, and `counter` parameters. `OtpAuth::parse` follows that draft.
* [RFC 6238](https://www.rfc-editor.org/rfc/rfc6238) defines TOTP. `Totp::generateSha1` uses it, and `Totp::selfTest` checks its SHA-1 test vectors.
* [RFC 4226](https://www.rfc-editor.org/rfc/rfc4226) defines HOTP. TOTP uses its HMAC truncation, and `Totp::selfTest` checks counter 0 from that RFC.

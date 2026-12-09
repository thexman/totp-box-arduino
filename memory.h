#pragma once

#include <stddef.h>
#include <stdint.h>

// Packed credential stored in the board EEPROM.
//
// flags:
//   bits 0..2  algorithm (OtpStoreAlgorithm)
//   bit  3     type (0 = TOTP, 1 = HOTP)
//   bits 4..7  digits (1..15)
//
// period is always stored; write 30 when the URI omits it.
// secret is raw key bytes after Base32 decode. name is the otpauth label.

enum class OtpStoreAlgorithm : uint8_t { Sha1 = 0, Sha256 = 1, Sha512 = 2 };

class OtpStoreEntry {
 public:
  static const uint8_t secretMax = 64;
  static const uint8_t nameMax = 24;
  static const uint8_t defaultPeriod = 30;
  static const uint8_t maxDigits = 15;

  uint8_t flags = 0;
  uint8_t period = defaultPeriod;
  uint8_t secretLen = 0;
  uint8_t secret[secretMax];
  char name[nameMax];

  void setFlags(OtpStoreAlgorithm algorithm, bool hotp, uint8_t digits);
  void setAlgorithm(OtpStoreAlgorithm algorithm);
  OtpStoreAlgorithm getAlgorithm() const;
  void setHotp(bool hotp);
  bool isHotp() const;
  void setDigits(uint8_t digits);
  uint8_t getDigits() const;

  // Copies label text into name. Returns false when it does not fit.
  bool setName(const char* nameText);
  // Copies raw key bytes into secret and sets secretLen.
  bool setSecret(const uint8_t* secretBytes, uint8_t len);

 private:
  friend class OtpStoreEntryBuilder;

  static const uint8_t algorithmMask = 0x07;
  static const uint8_t hotpFlag = 0x08;
  static const uint8_t digitsShift = 4;
};

// Fluent builder for a packed EEPROM credential.
class OtpStoreEntryBuilder {
 public:
  OtpStoreEntryBuilder();

  OtpStoreEntryBuilder& setAlgorithm(OtpStoreAlgorithm algorithm);
  OtpStoreEntryBuilder& setHotp(bool hotp);
  OtpStoreEntryBuilder& setDigits(uint8_t digits);
  OtpStoreEntryBuilder& setPeriod(uint8_t period);
  OtpStoreEntryBuilder& setName(const char* nameText);
  OtpStoreEntryBuilder& setSecret(const uint8_t* secretBytes, uint8_t len);

  // Writes a complete entry into out. Returns false when a setter failed or a
  // required field is missing or out of range.
  bool build(OtpStoreEntry* out) const;

 private:
  OtpStoreEntry entry_;
  bool hasName_ = false;
  bool hasSecret_ = false;
  bool ok_ = true;
};

class EepromStore {
 public:
  // How many fixed slots fit in the board EEPROM.
  uint8_t getMaxEntries() const;
  // Writes one slot. Returns false for a bad index or an invalid entry.
  bool write(uint8_t index, const OtpStoreEntry& entry);
  // Reads one slot. Returns false for a bad index or an EEPROM read failure.
  bool read(uint8_t index, OtpStoreEntry* entry) const;
  // Marks a slot empty by clearing secretLen and name.
  bool clear(uint8_t index);
  // True when the entry holds a usable secret.
  bool isOccupied(const OtpStoreEntry& entry) const;
  // First free slot index, or getMaxEntries() when full.
  uint8_t getFreeSlot() const;
  // Clears every slot.
  void eraseAll();

 private:
  int entryAddress(uint8_t index) const;
  bool entryValid(const OtpStoreEntry* entry) const;
};

#include "memory.h"

#include "text.h"

#include <EEPROM.h>

int EepromStore::entryAddress(uint8_t index) const {
  return (int)index * (int)sizeof(OtpStoreEntry);
}

bool EepromStore::entryValid(const OtpStoreEntry* entry) const {
  if (entry == 0) {
    return false;
  }
  uint8_t digitCount = entry->getDigits();
  if (digitCount == 0 || digitCount > OtpStoreEntry::maxDigits) {
    return false;
  }
  if (entry->period == 0) {
    return false;
  }
  if (entry->secretLen == 0 || entry->secretLen > OtpStoreEntry::secretMax) {
    return false;
  }
  bool haveNul = false;
  for (uint8_t i = 0; i < OtpStoreEntry::nameMax; i++) {
    if (entry->name[i] == '\0') {
      haveNul = true;
      break;
    }
  }
  return haveNul;
}

void OtpStoreEntry::setFlags(OtpStoreAlgorithm algorithm, bool hotp, uint8_t digits) {
  setAlgorithm(algorithm);
  setHotp(hotp);
  setDigits(digits);
}

void OtpStoreEntry::setAlgorithm(OtpStoreAlgorithm algorithm) {
  flags = (uint8_t)((flags & (uint8_t)~algorithmMask) |
                    (static_cast<uint8_t>(algorithm) & algorithmMask));
}

OtpStoreAlgorithm OtpStoreEntry::getAlgorithm() const {
  return static_cast<OtpStoreAlgorithm>(flags & algorithmMask);
}

void OtpStoreEntry::setHotp(bool hotp) {
  if (hotp) {
    flags = (uint8_t)(flags | hotpFlag);
  } else {
    flags = (uint8_t)(flags & (uint8_t)~hotpFlag);
  }
}

bool OtpStoreEntry::isHotp() const {
  return (flags & hotpFlag) != 0;
}

void OtpStoreEntry::setDigits(uint8_t digits) {
  flags = (uint8_t)((flags & (uint8_t)~(0x0F << digitsShift)) |
                    (uint8_t)((digits & 0x0F) << digitsShift));
}

uint8_t OtpStoreEntry::getDigits() const {
  return (uint8_t)((flags >> digitsShift) & 0x0F);
}

bool OtpStoreEntry::setName(const char* nameText) {
  if (nameText == 0) {
    return false;
  }
  return Text::copy(nameText, name, nameMax);
}

bool OtpStoreEntry::setSecret(const uint8_t* secretBytes, uint8_t len) {
  if (secretBytes == 0 || len == 0 || len > secretMax) {
    return false;
  }
  for (uint8_t i = 0; i < len; i++) {
    secret[i] = secretBytes[i];
  }
  for (uint8_t i = len; i < secretMax; i++) {
    secret[i] = 0;
  }
  secretLen = len;
  return true;
}

OtpStoreEntryBuilder::OtpStoreEntryBuilder() {
  entry_.setFlags(OtpStoreAlgorithm::Sha1, false, 6);
  entry_.period = OtpStoreEntry::defaultPeriod;
  entry_.secretLen = 0;
  for (uint8_t i = 0; i < OtpStoreEntry::secretMax; i++) {
    entry_.secret[i] = 0;
  }
  entry_.name[0] = '\0';
  for (uint8_t i = 1; i < OtpStoreEntry::nameMax; i++) {
    entry_.name[i] = '\0';
  }
}

OtpStoreEntryBuilder& OtpStoreEntryBuilder::setAlgorithm(OtpStoreAlgorithm algorithm) {
  entry_.setAlgorithm(algorithm);
  return *this;
}

OtpStoreEntryBuilder& OtpStoreEntryBuilder::setHotp(bool hotp) {
  entry_.setHotp(hotp);
  return *this;
}

OtpStoreEntryBuilder& OtpStoreEntryBuilder::setDigits(uint8_t digits) {
  if (digits == 0 || digits > OtpStoreEntry::maxDigits) {
    ok_ = false;
    return *this;
  }
  entry_.setDigits(digits);
  return *this;
}

OtpStoreEntryBuilder& OtpStoreEntryBuilder::setPeriod(uint8_t period) {
  if (period == 0) {
    ok_ = false;
    return *this;
  }
  entry_.period = period;
  return *this;
}

OtpStoreEntryBuilder& OtpStoreEntryBuilder::setName(const char* nameText) {
  if (!entry_.setName(nameText)) {
    ok_ = false;
    return *this;
  }
  hasName_ = true;
  return *this;
}

OtpStoreEntryBuilder& OtpStoreEntryBuilder::setSecret(const uint8_t* secretBytes, uint8_t len) {
  if (!entry_.setSecret(secretBytes, len)) {
    ok_ = false;
    return *this;
  }
  hasSecret_ = true;
  return *this;
}

bool OtpStoreEntryBuilder::build(OtpStoreEntry* out) const {
  if (out == 0 || !ok_ || !hasName_ || !hasSecret_) {
    return false;
  }
  if (entry_.getDigits() == 0 || entry_.getDigits() > OtpStoreEntry::maxDigits) {
    return false;
  }
  if (entry_.period == 0) {
    return false;
  }
  *out = entry_;
  return true;
}

uint8_t EepromStore::getMaxEntries() const {
  int bytes = EEPROM.length();
  int entrySize = (int)sizeof(OtpStoreEntry);
  if (bytes <= 0 || entrySize <= 0) {
    return 0;
  }
  int count = bytes / entrySize;
  if (count > 255) {
    return 255;
  }
  return (uint8_t)count;
}

bool EepromStore::write(uint8_t index, const OtpStoreEntry& entry) {
  if (!entryValid(&entry) || index >= getMaxEntries()) {
    return false;
  }
  int address = entryAddress(index);
  const uint8_t* bytes = (const uint8_t*)&entry;
  for (size_t i = 0; i < sizeof(OtpStoreEntry); i++) {
    EEPROM.update(address + (int)i, bytes[i]);
  }
  return true;
}

bool EepromStore::read(uint8_t index, OtpStoreEntry* entry) const {
  if (entry == 0 || index >= getMaxEntries()) {
    return false;
  }
  int address = entryAddress(index);
  uint8_t* bytes = (uint8_t*)entry;
  for (size_t i = 0; i < sizeof(OtpStoreEntry); i++) {
    bytes[i] = EEPROM.read(address + (int)i);
  }
  return true;
}

bool EepromStore::clear(uint8_t index) {
  if (index >= getMaxEntries()) {
    return false;
  }
  OtpStoreEntry entry;
  entry.setFlags(OtpStoreAlgorithm::Sha1, false, 6);
  entry.period = OtpStoreEntry::defaultPeriod;
  entry.secretLen = 0;
  for (uint8_t i = 0; i < OtpStoreEntry::secretMax; i++) {
    entry.secret[i] = 0;
  }
  entry.name[0] = '\0';
  for (uint8_t i = 1; i < OtpStoreEntry::nameMax; i++) {
    entry.name[i] = '\0';
  }
  int address = entryAddress(index);
  const uint8_t* bytes = (const uint8_t*)&entry;
  for (size_t i = 0; i < sizeof(entry); i++) {
    EEPROM.update(address + (int)i, bytes[i]);
  }
  return true;
}

bool EepromStore::isOccupied(const OtpStoreEntry& entry) const {
  return entry.secretLen > 0 && entry.secretLen <= OtpStoreEntry::secretMax;
}

uint8_t EepromStore::getFreeSlot() const {
  uint8_t count = getMaxEntries();
  OtpStoreEntry entry;
  for (uint8_t i = 0; i < count; i++) {
    if (!read(i, &entry) || !isOccupied(entry)) {
      return i;
    }
  }
  return count;
}

void EepromStore::eraseAll() {
  uint8_t count = getMaxEntries();
  for (uint8_t i = 0; i < count; i++) {
    clear(i);
  }
}

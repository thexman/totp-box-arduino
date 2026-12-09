#pragma once

#include <stddef.h>
#include <stdint.h>

// otp-type from draft-andesco-otpauth-uri-01.
enum class OtpAuthType { Totp = 1, Hotp = 2 };

// One otpauth credential (draft-andesco-otpauth-uri-01).
//
// String fields are owned by this object. `secret` is the Base32 text from the
// URI; decode it with Totp::base32Decode. `label` is the account. `issuer` is
// the issuer parameter, or the label's issuer prefix when that parameter is
// absent. Absent algorithm, digits, and totp period are filled with the
// defaults SHA1, 6, and 30. `counter` is set only for hotp. `period` is set
// only for totp.
class OtpAuth {
 public:
  static const size_t labelMax = 64;
  static const size_t issuerMax = 64;
  static const size_t algorithmMax = 8;
  static const size_t secretMax = 128;

  OtpAuth();

  // Parses an otpauth URI into *out. Returns false when the URI is rejected by
  // draft-andesco-otpauth-uri-01 or a string does not fit.
  static bool parse(const char* url, OtpAuth* out);

  const char* getLabel() const;
  const char* getSecret() const;
  const char* getIssuer() const;
  const char* getAlgorithm() const;
  OtpAuthType getType() const;
  uint32_t getDigits() const;
  uint64_t getPeriod() const;
  uint64_t getCounter() const;

 private:
  char label_[labelMax];
  char secret_[secretMax];
  char issuer_[issuerMax];
  char algorithm_[algorithmMax];
  OtpAuthType type_ = OtpAuthType::Totp;
  uint32_t digits_ = 6;
  uint64_t period_ = 30;
  uint64_t counter_ = 0;
};

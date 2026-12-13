#pragma once

#include <stddef.h>
#include <stdint.h>

// RFC 6238 self-test (vectors in totp.cpp) and Settings > Self test.
// Uncomment on the Uno to include it (uses flash). Host `make test` / pc_main
// turn it on automatically because ARDUINO is not defined there.
//#define TOTP_SELF_TEST
#if !defined(TOTP_SELF_TEST) && !defined(ARDUINO)
#define TOTP_SELF_TEST
#endif

// TOTP (RFC 6238) using HMAC-SHA1, which is what authenticator apps use.
class Totp {
 public:
  // `unixTime` is seconds since 1970-01-01 UTC. `stepSeconds` is the moving
  // factor (30 for authenticator apps). `digits` must be greater than 3; a
  // smaller value is treated as 4. A `stepSeconds` of 0 is treated as 30.
  //
  // The returned code is not zero-padded. Print it in a `digits`-wide field.
  static uint32_t generateSha1(const uint8_t* secret, size_t secretLen, uint64_t unixTime,
                               uint32_t stepSeconds, uint32_t digits);

  // True when `algorithm` is null, empty, or SHA1 in any letter case.
  // generateSha1 is only valid in those cases.
  static bool algorithmIsSha1(const char* algorithm);

#ifdef TOTP_SELF_TEST
  // Checks the SHA-1 vectors in RFC 6238, plus HOTP counter 0 from RFC 4226
  // (the same truncation, at unix time 0). Returns true when every vector matches.
  static bool selfTest();
#endif

  // Decodes a Base32 secret (RFC 4648, the form authenticator apps show).
  // Stops at '=' padding. Returns the number of bytes written, or 0 when the
  // text is empty, has a character outside the alphabet, or does not fit in `out`.
  static size_t base32Decode(const char* text, uint8_t* out, size_t outLen);
};

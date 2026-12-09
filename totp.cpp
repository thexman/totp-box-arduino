#include "totp.h"

#include "sha1.h"
#include "text.h"

static int parseBase32Char(char c);

bool Totp::algorithmIsSha1(const char* algorithm) {
  if (algorithm == 0 || algorithm[0] == '\0') {
    return true;
  }
  const char expected[] = "SHA1";
  for (int i = 0; expected[i] != '\0'; i++) {
    char c = Text::upperAscii(algorithm[i]);
    if (c != expected[i]) {
      return false;
    }
  }
  return algorithm[4] == '\0';
}

uint32_t Totp::generateSha1(const uint8_t* secret, size_t secretLen, uint64_t unixTime,
                            uint32_t stepSeconds, uint32_t digits) {
  if (stepSeconds == 0) {
    stepSeconds = 30;
  }
  if (digits <= 3) {
    digits = 4;
  }

  uint64_t counter = unixTime / stepSeconds;
  uint8_t message[8];
  for (int i = 7; i >= 0; i--) {
    message[i] = (uint8_t)(counter & 0xff);
    counter >>= 8;
  }

  uint8_t hmac[20];
  Sha1::hmac(secret, secretLen, message, sizeof(message), hmac);

  // Dynamic truncation (RFC 4226 section 5.3).
  uint8_t offset = hmac[19] & 0x0f;
  uint32_t binary = ((uint32_t)(hmac[offset] & 0x7f) << 24) |
                    ((uint32_t)hmac[offset + 1] << 16) |
                    ((uint32_t)hmac[offset + 2] << 8) |
                    ((uint32_t)hmac[offset + 3]);

  // The truncated value fits in 31 bits, so 10 or more digits leaves it unchanged.
  if (digits >= 10) {
    return binary;
  }
  uint32_t modulus = 1;
  for (uint32_t i = 0; i < digits; i++) {
    modulus *= 10;
  }
  return binary % modulus;
}

bool Totp::selfTest() {
  // ASCII "12345678901234567890" — the shared SHA-1 seed from RFC 6238.
  static const uint8_t secret[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', '0',
                                   '1', '2', '3', '4', '5', '6', '7', '8', '9', '0'};

  struct Rfc6238Vector {
    uint64_t unixTime;
    uint32_t code;
  };
  static const Rfc6238Vector rfc6238[] = {
      {UINT64_C(59), UINT32_C(94287082)},
      {UINT64_C(1111111109), UINT32_C(7081804)},
      {UINT64_C(1111111111), UINT32_C(14050471)},
      {UINT64_C(1234567890), UINT32_C(89005924)},
      {UINT64_C(2000000000), UINT32_C(69279037)},
      {UINT64_C(20000000000), UINT32_C(65353130)},
  };

  for (size_t i = 0; i < sizeof(rfc6238) / sizeof(rfc6238[0]); i++) {
    uint32_t code = generateSha1(secret, sizeof(secret), rfc6238[i].unixTime, 30, 8);
    if (code != rfc6238[i].code) {
      return false;
    }
  }

  // RFC 4226 appendix D: HOTP(secret, 0) = 755224. That counter is TOTP at t = 0.
  if (generateSha1(secret, sizeof(secret), 0, 30, 6) != UINT32_C(755224)) {
    return false;
  }
  return true;
}

size_t Totp::base32Decode(const char* text, uint8_t* out, size_t outLen) {
  if (text == 0 || (out == 0 && outLen != 0)) {
    return 0;
  }

  uint32_t buffer = 0;
  int bits = 0;
  size_t written = 0;

  for (size_t i = 0; text[i] != '\0'; i++) {
    unsigned char c = (unsigned char)text[i];
    if (c == '=') {
      break;
    }

    int value = parseBase32Char((char)c);
    if (value < 0) {
      return 0;
    }

    buffer = (buffer << 5) | (uint32_t)value;
    bits += 5;
    if (bits >= 8) {
      bits -= 8;
      if (written >= outLen) {
        return 0;
      }
      out[written++] = (uint8_t)((buffer >> bits) & 0xff);
    }
  }

  return written;
}

static int parseBase32Char(char c) {
  c = Text::upperAscii(c);
  if (Text::inRange(c, 'A', 'Z')) {
    return c - 'A';
  }
  if (Text::inRange(c, '2', '7')) {
    return c - '2' + 26;
  }
  return -1;
}

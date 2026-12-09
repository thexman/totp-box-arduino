// Host check for the crypto used by the sketch. Not part of the Arduino build.
//
//   make test

#include "sha1.h"
#include "totp.h"
#include "url.h"

#include <stdio.h>
#include <string.h>

static int gFailures = 0;

static void expectDigest(const char* name, const uint8_t got[20], const char* hex) {
  static const char hexDigits[] = "0123456789abcdef";
  char actual[41];
  for (int i = 0; i < 20; i++) {
    actual[i * 2] = hexDigits[got[i] >> 4];
    actual[i * 2 + 1] = hexDigits[got[i] & 0x0f];
  }
  actual[40] = '\0';
  if (strcmp(actual, hex) != 0) {
    printf("FAIL %s\n  got  %s\n  want %s\n", name, actual, hex);
    gFailures++;
  }
}

static void checkSha1(const char* name, const void* data, size_t len, const char* hex) {
  Sha1 hasher;
  uint8_t digest[20];
  hasher.reset();
  hasher.update((const uint8_t*)data, len);
  hasher.final(digest);
  expectDigest(name, digest, hex);
}

static void checkHmac(const char* name, const void* key, size_t keyLen, const void* msg,
                      size_t msgLen, const char* hex) {
  uint8_t digest[20];
  Sha1::hmac((const uint8_t*)key, keyLen, (const uint8_t*)msg, msgLen, digest);
  expectDigest(name, digest, hex);
}

int main(void) {
  checkSha1("sha1 empty", "", 0, "da39a3ee5e6b4b0d3255bfef95601890afd80709");
  checkSha1("sha1 abc", "abc", 3, "a9993e364706816aba3e25717850c26c9cd0d89d");

  uint8_t keyHi[20];
  memset(keyHi, 0x0b, sizeof(keyHi));
  checkHmac("hmac rfc2202 case 1", keyHi, sizeof(keyHi), "Hi There", 8,
            "b617318655057264e28bc0b6fb378c8ef146be00");
  checkHmac("hmac rfc2202 case 2", "Jefe", 4, "what do ya want for nothing?", 28,
            "effcdf6ae5eb2fa2d27416d5f184df9c259a7c79");

  // Key longer than the SHA-1 block size must be hashed first (RFC 2104).
  checkHmac("hmac long key",
            "0123456789012345678901234567890123456789012345678901234567890123456789", 70, "msg", 3,
            "e7016544ff874fe092880eb35a453120a908c28f");

  if (!Totp::selfTest()) {
    printf("FAIL Totp::selfTest\n");
    gFailures++;
  }

  const uint8_t secret[] = "12345678901234567890";
  // sizeof includes the terminating NUL; the RFC seed is 20 bytes.
  uint32_t code = 0;
  if (Totp::algorithmIsSha1(0)) {
    code = Totp::generateSha1(secret, 20, 59, 30, 6);
  }
  if (code != UINT32_C(287082)) {
    printf("FAIL totp 6-digit t=59 got %lu\n", (unsigned long)code);
    gFailures++;
  }

  uint8_t decoded[20];
  size_t decodedLen =
      Totp::base32Decode("GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ", decoded, sizeof(decoded));
  if (decodedLen != 20 || memcmp(decoded, secret, 20) != 0) {
    printf("FAIL base32 rfc secret\n");
    gFailures++;
  }

  const uint8_t deviceKey[] = {0x47, 0xbb, 0x5a, 0x7d, 0x5d, 0xcc, 0x17, 0xfb, 0x07, 0x84};
  decodedLen = Totp::base32Decode("I65VU7K5ZQL7WB4E", decoded, sizeof(decoded));
  if (decodedLen != sizeof(deviceKey) || memcmp(decoded, deviceKey, sizeof(deviceKey)) != 0) {
    printf("FAIL base32 device secret\n");
    gFailures++;
  }
  if (!Totp::algorithmIsSha1(0) || !Totp::algorithmIsSha1("") || !Totp::algorithmIsSha1("SHA1") ||
      !Totp::algorithmIsSha1("sha1") || Totp::algorithmIsSha1("SHA256") ||
      Totp::algorithmIsSha1("SHA1 ")) {
    printf("FAIL algorithm check\n");
    gFailures++;
  }
  if (!Totp::algorithmIsSha1("SHA1") ||
      Totp::generateSha1(deviceKey, sizeof(deviceKey), 0, 30, 6) != UINT32_C(952470) ||
      Totp::generateSha1(deviceKey, sizeof(deviceKey), 0, 30, 4) != UINT32_C(2470) ||
      Totp::generateSha1(deviceKey, sizeof(deviceKey), 0, 30, 2) != UINT32_C(2470)) {
    printf("FAIL device secret t=0\n");
    gFailures++;
  }

  OtpAuth auth;

  const char* url = "otpauth://totp/totp@authenticationtest.com?secret=I65VU7K5ZQL7WB4E";
  if (!OtpAuth::parse(url, &auth) || strcmp(auth.getLabel(), "totp@authenticationtest.com") != 0 ||
      strcmp(auth.getSecret(), "I65VU7K5ZQL7WB4E") != 0 || auth.getIssuer()[0] != '\0' ||
      strcmp(auth.getAlgorithm(), "SHA1") != 0 || auth.getType() != OtpAuthType::Totp ||
      auth.getDigits() != 6 || auth.getPeriod() != 30 || auth.getCounter() != 0) {
    printf("FAIL parse device url\n");
    gFailures++;
  }
  decodedLen = Totp::base32Decode(auth.getSecret(), decoded, sizeof(decoded));
  if (decodedLen != sizeof(deviceKey) || memcmp(decoded, deviceKey, sizeof(deviceKey)) != 0) {
    printf("FAIL url secret bytes\n");
    gFailures++;
  }

  const char* prefixed =
      "otpauth://totp/Example%20Issuer%3A%20alice@example.com?secret=PB4XU&issuer=example.com&"
      "algorithm=sha256&digits=8&period=60";
  if (!OtpAuth::parse(prefixed, &auth) || strcmp(auth.getLabel(), "alice@example.com") != 0 ||
      strcmp(auth.getIssuer(), "example.com") != 0 || strcmp(auth.getSecret(), "PB4XU") != 0 ||
      strcmp(auth.getAlgorithm(), "SHA256") != 0 || auth.getDigits() != 8 ||
      auth.getPeriod() != 60) {
    printf("FAIL parse prefixed url\n");
    gFailures++;
  }
  decodedLen = Totp::base32Decode(auth.getSecret(), decoded, sizeof(decoded));
  if (decodedLen != 3 || memcmp(decoded, "xyz", 3) != 0) {
    printf("FAIL PB4XU\n");
    gFailures++;
  }

  const char* prefixOnly = "otpauth://TOTP/Example%3Aalice?secret=pb4xu";
  if (!OtpAuth::parse(prefixOnly, &auth) || strcmp(auth.getLabel(), "alice") != 0 ||
      strcmp(auth.getIssuer(), "Example") != 0 || strcmp(auth.getSecret(), "pb4xu") != 0) {
    printf("FAIL issuer prefix\n");
    gFailures++;
  }

  const char* hotpUrl =
      "otpauth://hotp/Example?secret=PB4XU&counter=42&issuer=example.com&period=15";
  if (!OtpAuth::parse(hotpUrl, &auth) || auth.getType() != OtpAuthType::Hotp ||
      auth.getCounter() != 42 ||
      auth.getPeriod() != 0 || strcmp(auth.getLabel(), "Example") != 0 ||
      strcmp(auth.getIssuer(), "example.com") != 0) {
    printf("FAIL hotp url\n");
    gFailures++;
  }

  const char* counterMax = "otpauth://hotp/Example?secret=PB4XU&counter=18446744073709551615";
  if (!OtpAuth::parse(counterMax, &auth) || auth.getCounter() != UINT64_MAX) {
    printf("FAIL counter max\n");
    gFailures++;
  }

  // labelMax includes NUL, so 64 account characters must not fit.
  const char* longLabel =
      "otpauth://totp/"
      "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA?secret=PB4XU";
  if (OtpAuth::parse(longLabel, &auth)) {
    printf("FAIL long label accepted\n");
    gFailures++;
  }

  if (!OtpAuth::parse("otpauth://totp/Example?secret=PB4XU&digits=4", &auth) ||
      auth.getDigits() != 4 ||
      !OtpAuth::parse("otpauth://totp/Example?secret=PB4XU&digits=10", &auth) ||
      auth.getDigits() != 10) {
    printf("FAIL digits above 3\n");
    gFailures++;
  }

  const char* rejected[] = {
      "https://example.com?secret=PB4XU",
      "otpauth://totp/label",
      "otpauth://hotp/label?secret=PB4XU",
      "otpauth://totp/Example?secret=PB4XU&secret=PB4XU",
      "otpauth://totp/Example?secret=PB4XU=",
      "otpauth://totp/Example?secret=I65VU7K5ZQL7WB4%45",
      "otpauth://totp/Example?secret=PB4XU&algorithm=MD5",
      "otpauth://totp/Example?secret=PB4XU&digits=3",
      "otpauth://totp/Example?secret=PB4XU&digits=0",
      "otpauth://totp/Example?secret=PB4XU&period=0",
      "otpauth://totp/a%3Ab%3Ac?secret=PB4XU",
      "otpauth://hotp/Example?secret=PB4XU&counter=18446744073709551616",
      "otpauth://foo/Example?secret=PB4XU",
  };
  for (size_t i = 0; i < sizeof(rejected) / sizeof(rejected[0]); i++) {
    if (OtpAuth::parse(rejected[i], &auth)) {
      printf("FAIL accepted %s\n", rejected[i]);
      gFailures++;
    }
  }

  if (gFailures == 0) {
    printf("ok\n");
    return 0;
  }
  printf("%d failure(s)\n", gFailures);
  return 1;
}

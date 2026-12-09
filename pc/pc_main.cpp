#include "totp.h"
#include "url.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

// Same otpauth URL as HardwareAuthenticator.ino.
static const char defaultUrl[] =
    "otpauth://totp/totp@authenticationtest.com?secret=I65VU7K5ZQL7WB4E";

static void waitOneSecond(void) {
#if defined(_WIN32)
  Sleep(1000);
#else
  sleep(1);
#endif
}

static void usage(void) {
  fprintf(stderr, "usage: pc_main [--once] [otpauth-url]\n");
}

int main(int argc, char** argv) {
  int once = 0;
  const char* url = defaultUrl;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--once") == 0) {
      once = 1;
    } else if (strcmp(argv[i], "--help") == 0) {
      usage();
      return 0;
    } else if (argv[i][0] == '-') {
      usage();
      return 1;
    } else if (url != defaultUrl) {
      usage();
      return 1;
    } else {
      url = argv[i];
    }
  }

  printf("Hardware TOTP authenticator (host)\n");
  printf("Secret: %s\n", url);
  if (!Totp::selfTest()) {
    fprintf(stderr, "RFC 6238 self-test: FAIL\n");
    return 1;
  }
  printf("RFC 6238 self-test: PASS\n");

  OtpAuth parsed;
  if (!OtpAuth::parse(url, &parsed) || parsed.getType() != OtpAuthType::Totp ||
      parsed.getPeriod() == 0 || parsed.getPeriod() > UINT32_MAX) {
    fprintf(stderr, "Secret URL parse failed.\n");
    return 1;
  }

  uint8_t secret[64];
  size_t secretLen = Totp::base32Decode(parsed.getSecret(), secret, sizeof(secret));
  if (secretLen == 0) {
    fprintf(stderr, "Secret decode failed.\n");
    return 1;
  }

  uint64_t step = parsed.getPeriod();
  uint64_t shownWindow = UINT64_MAX;
  do {
    uint64_t now = (uint64_t)time(NULL);
    uint64_t window = now / step;
    if (window != shownWindow) {
      if (!Totp::algorithmIsSha1(parsed.getAlgorithm())) {
        fprintf(stderr, "Algorithm is not SHA1.\n");
        return 1;
      }
      uint32_t code =
          Totp::generateSha1(secret, secretLen, now, (uint32_t)step, parsed.getDigits());
      unsigned int remaining = (unsigned int)(step - (now % step));
      char value[10];
      int length = 0;
      uint32_t rest = code;
      if (rest == 0) {
        value[length++] = '0';
      } else {
        while (rest > 0 && length < (int)sizeof(value)) {
          value[length++] = (char)('0' + (rest % 10));
          rest /= 10;
        }
      }
      printf("unix=%llu code=", (unsigned long long)now);
      for (uint32_t i = (uint32_t)length; i < parsed.getDigits(); i++) {
        putchar('0');
      }
      while (length > 0) {
        putchar(value[--length]);
      }
      printf(" valid_for=%us\n", remaining);
      fflush(stdout);
      shownWindow = window;
      if (once) {
        break;
      }
    }
    if (!once) {
      waitOneSecond();
    }
  } while (!once);

  return 0;
}

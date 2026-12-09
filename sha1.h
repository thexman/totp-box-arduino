#pragma once

#include <stddef.h>
#include <stdint.h>

// Streaming SHA-1 (FIPS 180-4). The hasher is about 100 bytes so it can live
// on the stack of a small AVR board.
class Sha1 {
 public:
  void reset();
  void update(const uint8_t* data, size_t len);
  void final(uint8_t digest[20]);

  // HMAC-SHA1 (RFC 2104). `digest` is 20 bytes.
  static void hmac(const uint8_t* key, size_t keyLen, const uint8_t* msg, size_t msgLen,
                    uint8_t digest[20]);

 private:
  uint32_t state_[5];
  uint64_t bitCount_;
  uint8_t buffer_[64];
  uint8_t bufferLen_;

  void block(const uint8_t data[64]);
};

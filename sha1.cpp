#include "sha1.h"

#include <string.h>

static uint32_t rotl32(uint32_t value, uint8_t bits) {
  return (value << bits) | (value >> (32 - bits));
}

static void secureWipe(void* ptr, size_t len) {
  volatile uint8_t* bytes = (volatile uint8_t*)ptr;
  while (len > 0) {
    *bytes++ = 0;
    len--;
  }
}

void Sha1::block(const uint8_t data[64]) {
  uint32_t w[16];
  for (int i = 0; i < 16; i++) {
    w[i] = ((uint32_t)data[i * 4] << 24) | ((uint32_t)data[i * 4 + 1] << 16) |
           ((uint32_t)data[i * 4 + 2] << 8) | ((uint32_t)data[i * 4 + 3]);
  }

  uint32_t a = state_[0];
  uint32_t b = state_[1];
  uint32_t c = state_[2];
  uint32_t d = state_[3];
  uint32_t e = state_[4];

  for (int i = 0; i < 80; i++) {
    uint8_t slot = (uint8_t)(i & 15);
    if (i >= 16) {
      w[slot] = rotl32(w[(slot + 13) & 15] ^ w[(slot + 8) & 15] ^ w[(slot + 2) & 15] ^ w[slot], 1);
    }

    uint32_t f;
    uint32_t k;
    if (i < 20) {
      f = (b & c) | ((~b) & d);
      k = UINT32_C(0x5A827999);
    } else if (i < 40) {
      f = b ^ c ^ d;
      k = UINT32_C(0x6ED9EBA1);
    } else if (i < 60) {
      f = (b & c) | (b & d) | (c & d);
      k = UINT32_C(0x8F1BBCDC);
    } else {
      f = b ^ c ^ d;
      k = UINT32_C(0xCA62C1D6);
    }

    uint32_t temp = rotl32(a, 5) + f + e + k + w[slot];
    e = d;
    d = c;
    c = rotl32(b, 30);
    b = a;
    a = temp;
  }

  state_[0] += a;
  state_[1] += b;
  state_[2] += c;
  state_[3] += d;
  state_[4] += e;

  secureWipe(w, sizeof(w));
}

void Sha1::reset() {
  state_[0] = UINT32_C(0x67452301);
  state_[1] = UINT32_C(0xEFCDAB89);
  state_[2] = UINT32_C(0x98BADCFE);
  state_[3] = UINT32_C(0x10325476);
  state_[4] = UINT32_C(0xC3D2E1F0);
  bitCount_ = 0;
  bufferLen_ = 0;
}

void Sha1::update(const uint8_t* data, size_t len) {
  if (len == 0) {
    return;
  }

  bitCount_ += (uint64_t)len * 8;
  while (len > 0) {
    size_t space = (size_t)(64 - bufferLen_);
    size_t take = len < space ? len : space;
    memcpy(buffer_ + bufferLen_, data, take);
    bufferLen_ = (uint8_t)(bufferLen_ + take);
    data += take;
    len -= take;
    if (bufferLen_ == 64) {
      block(buffer_);
      bufferLen_ = 0;
    }
  }
}

void Sha1::final(uint8_t digest[20]) {
  uint64_t bits = bitCount_;

  buffer_[bufferLen_++] = 0x80;
  if (bufferLen_ > 56) {
    while (bufferLen_ < 64) {
      buffer_[bufferLen_++] = 0;
    }
    block(buffer_);
    bufferLen_ = 0;
  }
  while (bufferLen_ < 56) {
    buffer_[bufferLen_++] = 0;
  }
  for (int shift = 56; shift >= 0; shift -= 8) {
    buffer_[bufferLen_++] = (uint8_t)(bits >> shift);
  }
  block(buffer_);

  for (int i = 0; i < 5; i++) {
    digest[i * 4] = (uint8_t)(state_[i] >> 24);
    digest[i * 4 + 1] = (uint8_t)(state_[i] >> 16);
    digest[i * 4 + 2] = (uint8_t)(state_[i] >> 8);
    digest[i * 4 + 3] = (uint8_t)state_[i];
  }

  secureWipe(this, sizeof(*this));
}

void Sha1::hmac(const uint8_t* key, size_t keyLen, const uint8_t* msg, size_t msgLen,
                uint8_t digest[20]) {
  uint8_t blockBytes[64];
  memset(blockBytes, 0, sizeof(blockBytes));

  if (keyLen > 64) {
    Sha1 hasher;
    hasher.reset();
    hasher.update(key, keyLen);
    hasher.final(blockBytes);
  } else if (keyLen > 0) {
    memcpy(blockBytes, key, keyLen);
  }

  for (int i = 0; i < 64; i++) {
    blockBytes[i] ^= 0x36;
  }

  Sha1 hasher;
  uint8_t inner[20];
  hasher.reset();
  hasher.update(blockBytes, 64);
  hasher.update(msg, msgLen);
  hasher.final(inner);

  // (key ^ ipad) ^ ipad ^ opad == key ^ opad
  for (int i = 0; i < 64; i++) {
    blockBytes[i] ^= (uint8_t)(0x36 ^ 0x5c);
  }

  hasher.reset();
  hasher.update(blockBytes, 64);
  hasher.update(inner, sizeof(inner));
  hasher.final(digest);

  secureWipe(blockBytes, sizeof(blockBytes));
  secureWipe(inner, sizeof(inner));
}

#include "url.h"

#include "flash.h"
#include "text.h"

struct QueryValue {
  const char* data;
  size_t length;
  bool present;
};

// Percent-decodes src into dest when dest is not null. Rejects a decoded
// colon when rejectColon is set, which is the label-component rule.
static bool percentDecodeSpan(const char* src, size_t length, char* dest, size_t destLen,
                              bool rejectColon) {
  if (dest != 0 && destLen == 0) {
    return false;
  }
  size_t written = 0;
  for (size_t i = 0; i < length;) {
    unsigned char c = (unsigned char)src[i];
    if (c == '%') {
      if (i + 2 >= length) {
        return false;
      }
      int hi = Text::hexValue(src[i + 1]);
      int lo = Text::hexValue(src[i + 2]);
      if (hi < 0 || lo < 0) {
        return false;
      }
      c = (unsigned char)((hi << 4) | lo);
      i += 3;
    } else {
      i++;
    }
    if (c == '\0' || (rejectColon && c == ':')) {
      return false;
    }
    if (dest != 0) {
      if (written + 1 >= destLen) {
        return false;
      }
      dest[written++] = (char)c;
    }
  }
  if (dest != 0) {
    dest[written] = '\0';
  }
  return true;
}

static bool isBase32Char(char c) {
  c = Text::upperAscii(c);
  return Text::inRange(c, 'A', 'Z') || Text::inRange(c, '2', '7');
}

static const char* canonicalAlgorithm(const char* text, size_t length) {
  if (Text::equalsFlashCi(text, length, PSTR("sha1"))) {
    return PSTR("SHA1");
  }
  if (Text::equalsFlashCi(text, length, PSTR("sha256"))) {
    return PSTR("SHA256");
  }
  if (Text::equalsFlashCi(text, length, PSTR("sha512"))) {
    return PSTR("SHA512");
  }
  return 0;
}

static bool takeParam(QueryValue* slot, const char* value, size_t length) {
  if (slot->present) {
    return false;
  }
  slot->data = value;
  slot->length = length;
  slot->present = true;
  return true;
}

static bool isPercent3a(const char* text, size_t available) {
  return available >= 3 && text[0] == '%' && text[1] == '3' && Text::upperAscii(text[2]) == 'A';
}

static bool parseUrlParams(const char* query, size_t queryLen, QueryValue* secret,
                           QueryValue* issuer, QueryValue* algorithm, QueryValue* digits,
                           QueryValue* period, QueryValue* counter) {
  const char* end = query + queryLen;
  const char* param = query;
  while (param < end) {
    const char* key = param;
    while (param < end && *param != '=' && *param != '&') {
      param++;
    }
    size_t keyLen = (size_t)(param - key);
    if (param >= end || *param != '=' || keyLen == 0) {
      return false;
    }
    param++;
    const char* value = param;
    while (param < end && *param != '&') {
      param++;
    }
    size_t valueLen = (size_t)(param - value);
    if (param < end && *param == '&') {
      param++;
    }

    bool known = true;
    bool accepted = true;
    if (Text::equalsFlashCi(key, keyLen, PSTR("secret"))) {
      accepted = takeParam(secret, value, valueLen);
    } else if (Text::equalsFlashCi(key, keyLen, PSTR("issuer"))) {
      accepted = takeParam(issuer, value, valueLen);
    } else if (Text::equalsFlashCi(key, keyLen, PSTR("algorithm"))) {
      accepted = takeParam(algorithm, value, valueLen);
    } else if (Text::equalsFlashCi(key, keyLen, PSTR("digits"))) {
      accepted = takeParam(digits, value, valueLen);
    } else if (Text::equalsFlashCi(key, keyLen, PSTR("period"))) {
      accepted = takeParam(period, value, valueLen);
    } else if (Text::equalsFlashCi(key, keyLen, PSTR("counter"))) {
      accepted = takeParam(counter, value, valueLen);
    } else {
      known = false;
    }
    if (known && !accepted) {
      return false;
    }
  }
  return true;
}

struct OtpauthSpans {
  bool totp;
  const char* label;
  size_t labelLen;
  const char* query;
  size_t queryLen;
};

static bool splitOtpauthUrl(const char* url, OtpauthSpans* spans) {
  if (!Text::equalsFlashCi(url, 10, PSTR("otpauth://"))) {
    return false;
  }

  const char* i = url + 10;
  const char* typeStart = i;
  i = Text::skipUntil(i, "/?#");
  size_t typeLen = (size_t)(i - typeStart);
  if (*i != '/') {
    return false;
  }
  bool totp = Text::equalsFlashCi(typeStart, typeLen, PSTR("totp"));
  bool hotp = Text::equalsFlashCi(typeStart, typeLen, PSTR("hotp"));
  if (!totp && !hotp) {
    return false;
  }
  i++;

  const char* labelStart = i;
  i = Text::skipUntil(i, "?#");
  size_t labelLen = (size_t)(i - labelStart);
  if (*i != '?') {
    return false;
  }
  i++;
  const char* query = i;
  i = Text::skipUntil(i, "#");

  spans->totp = totp;
  spans->label = labelStart;
  spans->labelLen = labelLen;
  spans->query = query;
  spans->queryLen = (size_t)(i - query);
  return true;
}

struct LabelPrefix {
  const char* text;
  size_t length;
  bool present;
};

static bool parseUrlLabel(const char* label, size_t labelLen, char* dest, size_t destLen,
                          LabelPrefix* prefix) {
  bool hasSeparator = false;
  size_t separatorAt = 0;
  size_t separatorLen = 0;
  for (size_t i = 0; i < labelLen; i++) {
    if (label[i] == ':') {
      hasSeparator = true;
      separatorAt = i;
      separatorLen = 1;
      break;
    }
    if (isPercent3a(label + i, labelLen - i)) {
      hasSeparator = true;
      separatorAt = i;
      separatorLen = 3;
      break;
    }
  }

  const char* account = label;
  size_t accountLen = labelLen;
  prefix->text = 0;
  prefix->length = 0;
  prefix->present = false;
  if (hasSeparator) {
    if (separatorAt == 0) {
      return false;
    }
    prefix->text = label;
    prefix->length = separatorAt;
    prefix->present = true;
    account = label + separatorAt + separatorLen;
    accountLen = labelLen - separatorAt - separatorLen;
    if (!percentDecodeSpan(prefix->text, prefix->length, 0, 0, true)) {
      return false;
    }
  }
  if (!percentDecodeSpan(account, accountLen, dest, destLen, true)) {
    return false;
  }
  if (hasSeparator && !Text::trimLeadingSpaces(dest)) {
    return false;
  }
  return dest[0] != '\0';
}

static bool copyBase32Secret(const QueryValue* secret, char* dest, size_t destLen) {
  if (!secret->present || secret->length == 0 || secret->length + 1 > destLen) {
    return false;
  }
  for (size_t i = 0; i < secret->length; i++) {
    if (!isBase32Char(secret->data[i])) {
      return false;
    }
    dest[i] = secret->data[i];
  }
  dest[secret->length] = '\0';
  return true;
}

static bool copyUrlIssuer(const QueryValue* issuer, const LabelPrefix* prefix, char* dest,
                          size_t destLen) {
  if (issuer->present) {
    return percentDecodeSpan(issuer->data, issuer->length, dest, destLen, false);
  }
  if (prefix->present) {
    return percentDecodeSpan(prefix->text, prefix->length, dest, destLen, true);
  }
  if (destLen < 1) {
    return false;
  }
  dest[0] = '\0';
  return true;
}

static bool copyUrlAlgorithm(const QueryValue* algorithm, char* dest, size_t destLen) {
  const char* algorithmText = PSTR("SHA1");
  if (algorithm->present) {
    algorithmText = canonicalAlgorithm(algorithm->data, algorithm->length);
    if (algorithmText == 0) {
      return false;
    }
  }
  return Text::copyFlash(algorithmText, dest, destLen);
}

OtpAuth::OtpAuth() {
  label_[0] = '\0';
  secret_[0] = '\0';
  issuer_[0] = '\0';
  algorithm_[0] = '\0';
}

const char* OtpAuth::getLabel() const {
  return label_;
}

const char* OtpAuth::getSecret() const {
  return secret_;
}

const char* OtpAuth::getIssuer() const {
  return issuer_;
}

const char* OtpAuth::getAlgorithm() const {
  return algorithm_;
}

OtpAuthType OtpAuth::getType() const {
  return type_;
}

uint32_t OtpAuth::getDigits() const {
  return digits_;
}

uint64_t OtpAuth::getPeriod() const {
  return period_;
}

uint64_t OtpAuth::getCounter() const {
  return counter_;
}

bool OtpAuth::parse(const char* url, OtpAuth* out) {
  if (url == 0 || out == 0) {
    return false;
  }

  OtpauthSpans spans;
  if (!splitOtpauthUrl(url, &spans)) {
    return false;
  }

  LabelPrefix prefix;
  if (!parseUrlLabel(spans.label, spans.labelLen, out->label_, labelMax, &prefix)) {
    return false;
  }

  QueryValue secretValue = {0, 0, false};
  QueryValue issuerValue = {0, 0, false};
  QueryValue algorithmValue = {0, 0, false};
  QueryValue digitsValue = {0, 0, false};
  QueryValue periodValue = {0, 0, false};
  QueryValue counterValue = {0, 0, false};
  if (!parseUrlParams(spans.query, spans.queryLen, &secretValue, &issuerValue, &algorithmValue,
                      &digitsValue, &periodValue, &counterValue)) {
    return false;
  }
  if (!copyBase32Secret(&secretValue, out->secret_, secretMax)) {
    return false;
  }
  if (!copyUrlIssuer(&issuerValue, &prefix, out->issuer_, issuerMax)) {
    return false;
  }
  if (!copyUrlAlgorithm(&algorithmValue, out->algorithm_, algorithmMax)) {
    return false;
  }

  uint32_t digitCount = 6;
  if (digitsValue.present) {
    uint64_t parsedDigits = 0;
    if (!Text::parseU64(digitsValue.data, digitsValue.length, &parsedDigits) ||
        parsedDigits <= 3 || parsedDigits > UINT32_MAX) {
      return false;
    }
    digitCount = (uint32_t)parsedDigits;
  }

  uint64_t step = 0;
  if (periodValue.present) {
    if (!Text::parseU64(periodValue.data, periodValue.length, &step) || step == 0) {
      return false;
    }
  }
  uint64_t movingFactor = 0;
  if (counterValue.present &&
      !Text::parseU64(counterValue.data, counterValue.length, &movingFactor)) {
    return false;
  }

  out->digits_ = digitCount;
  if (spans.totp) {
    out->type_ = OtpAuthType::Totp;
    out->period_ = periodValue.present ? step : 30;
    out->counter_ = 0;
  } else {
    if (!counterValue.present) {
      return false;
    }
    out->type_ = OtpAuthType::Hotp;
    out->period_ = 0;
    out->counter_ = movingFactor;
  }
  return true;
}

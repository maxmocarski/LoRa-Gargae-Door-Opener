#pragma once

#include <Arduino.h>
#include <SHA256.h>
#include "secrets.h"

namespace Garage {
constexpr char key[] = GARAGE_PAIRING_KEY;
static_assert(sizeof(key) == 65,
              "Set GARAGE_PAIRING_KEY to your private 64-character hex key.");

constexpr uint32_t timeoutMs = 6000;
constexpr size_t nonceChars = 32;
constexpr size_t tagChars = 32;
constexpr size_t bodyChars = 1 + nonceChars;  // Door digit + challenge.
constexpr char hexDigits[] = "0123456789abcdef";

inline void hexEncode(const uint8_t *src, size_t count, char *out) {
  for (size_t i = 0; i < count; ++i) {
    out[2 * i]     = hexDigits[src[i] >> 4];
    out[2 * i + 1] = hexDigits[src[i] & 15];
  }
  out[2 * count] = '\0';
}

inline bool validChallenge(const char *body) {
  if (strlen(body) != bodyChars || (body[0] != '1' && body[0] != '2')) {
    return false;
  }
  for (size_t i = 1; i < bodyChars; ++i) {
    char c = body[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
      return false;
    }
  }
  return true;
}

inline void makeTag(const char *body, char *out) {
  constexpr char purpose[] = "garage-button-v1";
  uint8_t digest[16];  // 128-bit truncated HMAC-SHA256.
  SHA256 hash;
  hash.resetHMAC(key, sizeof(key) - 1);
  hash.update(purpose, sizeof(purpose) - 1);
  hash.update(body, bodyChars);
  hash.finalizeHMAC(key, sizeof(key) - 1, digest, sizeof(digest));
  hexEncode(digest, sizeof(digest), out);
}

inline bool tagMatches(const char *expected, const char *received) {
  if (strlen(received) != tagChars) return false;
  uint8_t difference = 0;
  for (size_t i = 0; i < tagChars; ++i) {
    difference |= expected[i] ^ received[i];
  }
  return difference == 0;
}

// Read complete newline-terminated frames without blocking button handling.
// Discard an oversized or malformed frame through its next newline.
class LineReader {
 public:
  bool next(Stream &port) {
    while (port.available()) {
      int c = port.read();
      if (c < 0) break;
      if (c == '\r') continue;
      if (c == '\n') {
        bool complete = used > 0 && !discard;
        buffer[used] = '\0';
        used = 0;
        discard = false;
        if (complete) return true;
      } else if (!discard) {
        if (c < 32 || c > 126 || used >= sizeof(buffer) - 1) {
          discard = true;
        } else {
          buffer[used++] = static_cast<char>(c);
        }
      }
    }
    return false;
  }

  const char *text() const { return buffer; }

 private:
  char buffer[80] = {};
  size_t used = 0;
  bool discard = false;
};
}  // namespace Garage

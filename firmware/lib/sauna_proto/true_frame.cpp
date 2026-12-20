#include "true_frame.h"

namespace tf {

uint16_t crcXmodem(const uint8_t* d, size_t n) {
  uint16_t c = 0;
  for (size_t i = 0; i < n; i++) {
    c ^= (uint16_t)(d[i] << 8);
    for (int k = 0; k < 8; k++) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1);
  }
  return c;
}

size_t build(const uint8_t* payload, size_t m, uint8_t* out, size_t cap) {
  if (!payload || !out || m == 0 || m > 0x3E || cap < m + 8) return 0;
  const uint8_t kopf[HEAD] = {0x54, BT, (uint8_t)(0x41 + m), 0x09, 0x07, 0x51};
  for (size_t i = 0; i < HEAD; i++) out[i] = kopf[i];
  for (size_t i = 0; i < m; i++) out[HEAD + i] = payload[i];
  uint16_t c = crcXmodem(out + 1, HEAD - 1 + m);
  out[HEAD + m] = (uint8_t)(c >> 8);
  out[HEAD + m + 1] = (uint8_t)(c & 0xFF);
  return m + 8;
}

bool check(const uint8_t* d, size_t n) {
  if (!d || n < 4) return false;
  return crcXmodem(d + 1, n - 3) == (uint16_t)((d[n - 2] << 8) | d[n - 1]);
}

size_t frameLen(const uint8_t* d, size_t n) {
  if (!d || n < 3 || d[0] != 0x54 || (d[1] != BT && d[1] != LE) || d[2] < 0x42 || d[2] > 0x7F) return 0;
  return HEAD + (d[2] - 0x41) + 2;
}

}  // namespace tf

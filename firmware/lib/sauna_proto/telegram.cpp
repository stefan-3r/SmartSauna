#include "telegram.h"
#include "true_frame.h"

static int crcOf(const Half& h) {
  if (!h.len) return -1;
  size_t n = tf::frameLen(h.data, h.len);
  return (n && n == h.len && tf::check(h.data, h.len)) ? 1 : 0;
}

void analyze(Telegram& t) {
  t.crc_a = crcOf(t.a);
  t.crc_b = crcOf(t.b);
  t.code = t.a.code() >= 0 ? t.a.code() : t.b.code();
}

void parseRun(const uint8_t* d, const uint8_t* err, size_t n, Telegram& t) {
  t.junk = 0;
  size_t i = 0;
  while (i < n) {
    size_t want = tf::frameLen(d + i, n - i);
    Half* h = want ? (d[i + 1] == tf::BT ? &t.a : &t.b) : nullptr;
    if (!h || h->len) {   // kein Kopf, oder diese Seite ist schon belegt: Byte überspringen
      if (t.junk < 255) t.junk++;
      i++;
      continue;
    }
    size_t k = 0;
    for (; k < want && i + k < n && k < MAX_HALF; k++) { h->data[k] = d[i + k]; h->err[k] = err ? err[i + k] : 0; }
    h->len = (uint8_t)k;
    i += k;
  }
  analyze(t);
}

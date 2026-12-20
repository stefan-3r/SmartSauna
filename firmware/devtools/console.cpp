#include "console.h"
#include <sys/time.h>
#include <time.h>
#include "esp_timer.h"

#include "line_ring.h"

#ifndef CON_BYTES
#define CON_BYTES 10240   // Byte-Ring auf dem Heap (10 KB): bei Zeilen von im Median 57 B etwa 130 Zeilen; reicht bei wlanlog-Abfrage alle 2 s auch für Bursts
#endif
#ifndef CON_INDEX
#define CON_INDEX 160     // höchstens so viele Zeilen sind einzeln adressierbar (Index je 4 B, statisch)
#endif

static char* ringBuf = nullptr;
static LineRing<CON_INDEX> ring;

Console Con;

SemaphoreHandle_t Console::mtx() {
  if (!mtx_) mtx_ = xSemaphoreCreateRecursiveMutex();   // erster Aufruf aus setup, vor den Tasks
  return mtx_;
}
void Console::lock() { xSemaphoreTakeRecursive(mtx(), portMAX_DELAY); }
void Console::unlock() { xSemaphoreGiveRecursive(mtx_); }

// "hh:mm:ss,ttt": Uhrzeit (NTP) oder, solange sie fehlt, Laufzeit seit dem Start.
static int stamp(char* out, size_t n) {
  struct timeval tv; gettimeofday(&tv, nullptr);
  if (tv.tv_sec > 1700000000) {
    struct tm tm; localtime_r(&tv.tv_sec, &tm);
    return snprintf(out, n, "%02d:%02d:%02d,%03d", tm.tm_hour, tm.tm_min, tm.tm_sec, (int)(tv.tv_usec / 1000));
  }
  int64_t ms = esp_timer_get_time() / 1000;
  return snprintf(out, n, "%02d:%02d:%02d,%03d", (int)(ms / 3600000 % 100), (int)(ms / 60000 % 60), (int)(ms / 1000 % 60), (int)(ms % 1000));
}

void Console::put(uint8_t c) {
  if (!ring.attached()) {   // beim ersten Zeichen und nach release neu anlegen
    ringBuf = (char*)calloc(CON_BYTES, 1);
    if (!ringBuf) return;
    ring.attach(ringBuf, CON_BYTES);
  }
  if (c == '\r') return;
  static bool skipSp = false;   // Infozeilen "# text" werden zu "# hh:mm:ss,ttt text"; JSON-Zeilen bleiben unverändert
  if (curLen == 0 && c == '#') {
    cur[curLen++] = '#'; cur[curLen++] = ' ';
    curLen += stamp(cur + curLen, sizeof cur - curLen - 2);
    cur[curLen++] = ' ';
    skipSp = true;
    return;
  }
  if (skipSp) { skipSp = false; if (c == ' ') return; }
  if (c == '\n') {
    ring.add(cur, curLen);
    curLen = 0;
  } else if (curLen < sizeof cur - 1) {
    cur[curLen++] = (char)c;
  }
}

size_t Console::write(const uint8_t* buf, size_t n) {
  lock();
  Serial.write(buf, n);
  for (size_t i = 0; i < n; i++) put(buf[i]);
  unlock();
  return n;
}

void Console::release() {
  lock();
  ring.detach();
  free(ringBuf); ringBuf = nullptr;
  unlock();
}

uint32_t Console::range(uint32_t since, size_t maxBytes, uint32_t& from) {
  lock();
  uint32_t next = ring.range(since, maxBytes, from);
  unlock();
  return next;
}

bool Console::line(uint32_t seq, char* out, size_t n) {
  lock();
  bool ok = ring.line(seq, out, n);
  unlock();
  return ok;
}

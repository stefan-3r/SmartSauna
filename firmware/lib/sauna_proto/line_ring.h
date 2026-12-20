#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Ringpuffer für Logzeilen unterschiedlicher Länge in einem Byte-Puffer (statt fester Zeilenplätze: Zeilen sind im Median 57 B, ein fester Platz 320 B).
// Jede Zeile hat eine fortlaufende Nummer; ältere fallen heraus, sobald der Puffer voll ist oder der Index (IDX Zeilen) überläuft.
// Rein, ohne Arduino, nicht thread-sicher (der Aufrufer sperrt). Der Puffer gehört dem Aufrufer (attach/detach, z. B. vor OTA freigeben).
template <size_t IDX>
class LineRing {
 public:
  void attach(char* buf, size_t cap) { buf_ = buf; cap_ = cap; pos_ = 0; floor_ = next_; }   // neuer Puffer: ältere Zeilen sind weg
  void detach() { buf_ = nullptr; floor_ = next_; }
  bool attached() const { return buf_ != nullptr; }

  // Eine Zeile ohne Zeilenende ablegen (zu lange Zeilen werden gekürzt)
  void add(const char* s, size_t n) {
    if (!buf_ || cap_ < 2) return;
    if (n + 1 > cap_) n = cap_ - 1;
    start_[next_ % IDX] = total_;
    for (size_t i = 0; i < n; i++) { buf_[pos_] = s[i]; pos_ = (pos_ + 1) % cap_; }
    buf_[pos_] = '\n'; pos_ = (pos_ + 1) % cap_;
    total_ += (uint32_t)(n + 1);
    next_++;
  }

  uint32_t next() const { return next_; }   // Nummer der nächsten Zeile (= Anzahl abgelegter)
  uint32_t oldest() const {                  // älteste noch vollständig vorhandene Zeile
    uint32_t o = next_ > IDX ? next_ - IDX : 0;
    if (o < floor_) o = floor_;
    if (!buf_) return next_;
    while (o < next_ && (uint32_t)(total_ - start_[o % IDX]) > cap_) o++;
    return o;
  }
  // Bereich [from, Rückgabe) ab 'since' mit höchstens maxBytes (mindestens eine Zeile, wenn vorhanden); since > next: Neustart des Zählers, von vorn
  uint32_t range(uint32_t since, size_t maxBytes, uint32_t& from) const {
    uint32_t o = oldest();
    if (since > next_) since = 0;
    if (since < o) since = o;
    from = since;
    uint32_t s = since; size_t bytes = 0;
    while (s < next_ && bytes < maxBytes) { bytes += len(s); s++; }
    return s;
  }
  // Zeile seq samt '\n' nach out kopieren (gekürzt auf n-1); false: nicht mehr vorhanden
  bool line(uint32_t seq, char* out, size_t n) const {
    if (!buf_ || n < 2 || seq < oldest() || seq >= next_) return false;
    size_t l = len(seq), k = l < n - 1 ? l : n - 1;
    size_t at = (pos_ + cap_ - (size_t)(total_ - start_[seq % IDX])) % cap_;
    for (size_t i = 0; i < k; i++) out[i] = buf_[(at + i) % cap_];
    out[k] = 0;
    return true;
  }

 private:
  size_t len(uint32_t seq) const { return (size_t)((seq + 1 < next_ ? start_[(seq + 1) % IDX] : total_) - start_[seq % IDX]); }
  char* buf_ = nullptr;
  size_t cap_ = 0, pos_ = 0;
  uint32_t total_ = 0, next_ = 0, floor_ = 0;
  uint32_t start_[IDX] = {};
};

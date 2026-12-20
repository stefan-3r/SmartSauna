#pragma once
#include <stddef.h>
#include <stdint.h>
#include "telegram.h"

// Setzt die vom UART gelesenen Bytes zu Telegrammen zusammen (docs/de/protokoll.md): alle Bytes zwischen zwei Pausen (> gapUs) bilden einen Lauf, parseRun
// zerlegt ihn in Bedienteil- und LE-Rahmen. Rein, ohne Arduino/FreeRTOS: Zeit (µs) kommt als Parameter; so ist die Logik, die im UART-Treiber steckte
// (Pausen, Überlauf, eigene Sendung als Seite a), gegen Mitschnitte testbar. Der Treiber liest nur noch Bytes und Ereignisse und ruft diese Klasse.
class RunAssembler {
 public:
  explicit RunAssembler(int64_t gapUs) : gapUs_(gapUs) {}

  // Gelesene Bytes (nowUs = Zeitpunkt des Ereignisses). Das erste Byte nach einer Pause startet einen neuen Lauf.
  void feed(const uint8_t* d, size_t n, int64_t nowUs);
  // Angefangener Lauf ist unvollständig (UART-Überlauf): verwerfen, kein Telegramm daraus
  void discard() { have_ = false; own_ = false; len_ = 0; discarded_++; }
  // Eigene Sendung (nach write): steht als Seite a im Lauf, die Antwort der LE folgt im selben Lauf. tStartUs = Sendebeginn, nowUs = jetzt, n <= MAX_HALF.
  void seedOwn(const uint8_t* d, size_t n, int64_t tStartUs, int64_t nowUs);
  // true, wenn der Lauf zu Ende ist (Pause > gapUs nach dem letzten Byte): out ist gefüllt (id fortlaufend, t_us = erstes Byte, own)
  bool poll(int64_t nowUs, Telegram& out);

  uint32_t truncated() const { return truncated_; }   // Läufe, die mehr Bytes hatten als der Puffer (Rest verworfen)
  uint32_t discarded() const { return discarded_; }   // wegen Überlauf verworfene Läufe (auch leere Aufrufe)
  bool busy() const { return have_; }

 private:
  static constexpr size_t CAP = 2 * MAX_HALF;
  uint8_t run_[CAP], err_[CAP];
  size_t len_ = 0;
  bool have_ = false, own_ = false, cut_ = false;
  int64_t startUs_ = 0, lastUs_ = 0, gapUs_;
  uint32_t nextId_ = 1, truncated_ = 0, discarded_ = 0;
};

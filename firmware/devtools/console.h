#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

// Ausgabe-Verteiler: schreibt auf Serial UND in einen Zeilen-Ringpuffer, den der HTTP-Server
// als /log?since=<seq> ausliefert (Monitoring per WLAN, tools/wlanlog.py).
// Mehrere Tasks schreiben: jeder write(buf,len) ist atomar (Mutex); printf liefert eine ganze Zeile in einem Aufruf.
// Zeilen aus mehreren print-Aufrufen mit lock/unlock klammern.
class Console : public Print {
 public:
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* buf, size_t n) override;
  void lock();
  void unlock();
  // Abruf für /log: Zeilen ab Sequenznummer 'since' (0-basiert, fortlaufend). range liefert den Bereich [from, Rückgabe) mit höchstens maxBytes,
  // line kopiert eine Zeile samt Zeilenende (false: inzwischen überschrieben). Die Zeilen werden einzeln gesendet, nie als ein großer String.
  uint32_t range(uint32_t since, size_t maxBytes, uint32_t& from);
  bool line(uint32_t seq, char* out, size_t n);
  void release();   // gibt den Ringpuffer (CON_BYTES) frei, z. B. vor einem OTA-Update; der Puffer wird bei der nächsten Ausgabe neu angelegt
 private:
  void put(uint8_t c);
  SemaphoreHandle_t mtx();
  SemaphoreHandle_t mtx_ = nullptr;
  char cur[320];
  size_t curLen = 0;
};
extern Console Con;

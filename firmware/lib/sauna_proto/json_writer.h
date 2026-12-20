#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// JSON-Schreiber ohne Heap: schreibt in einen Puffer des Aufrufers. Zwei Betriebsarten:
//  - Stückweise (hold = false): ist der Puffer voll, geht er an die Senke (z. B. WebServer::sendContent, chunked).
//  - Sammeln (hold = true): nichts geht an eine Senke; passt die Antwort in den Puffer, kennt der Aufrufer ihre Länge (size) und kann sie mit Content-Length
//    in einem Zug senden, sonst meldet overflowed Übergröße. Beides ohne Heap (Chunked-Framing mit kleinen Schreibvorgängen kostet 100-200 ms je Abruf).
// Vermeidet große String-Objekte, die bei jedem Abruf Heap am Stück anfordern (ohne PSRAM zählen Spitzen).
// Rein, ohne Arduino. Schlüssel sind Literale (keine Maskierung), Texte werden maskiert (", \ und Steuerzeichen < 0x20 entfallen).
class JsonWriter {
 public:
  typedef void (*Sink)(void* ctx, const char* data, size_t n);
  JsonWriter(Sink sink, void* ctx, char* buf, size_t cap, bool hold = false) : sink_(sink), ctx_(ctx), buf_(buf), cap_(cap), hold_(hold) {}

  void begin() { put('{'); depth_ = 1; first_[1] = true; }   // Wurzelobjekt
  void end() { put('}'); flush(); }                          // schließt das Wurzelobjekt und leert den Puffer

  void str(const char* k, const char* v) { key(k); text(v); }
  void num(const char* k, long v) { key(k); char b[16]; snprintf(b, sizeof b, "%ld", v); puts(b); }
  void unum(const char* k, uint32_t v) { key(k); char b[16]; snprintf(b, sizeof b, "%lu", (unsigned long)v); puts(b); }
  void flt(const char* k, float v, int dec) { if (isnan(v)) { null(k); return; } key(k); char b[24]; snprintf(b, sizeof b, "%.*f", dec, (double)v); puts(b); }
  void flag(const char* k, bool v) { key(k); puts(v ? "true" : "false"); }
  void null(const char* k) { key(k); puts("null"); }

  void objectField(const char* k) { key(k); open('{'); }     // "k":{ ... endObject
  void arrayField(const char* k) { key(k); open('['); }      // "k":[ ... endArray
  void elemObject() { sep(); open('{'); }                    // Objekt als Arrayelement
  void endObject() { close('}'); }
  void endArray() { close(']'); }

  void flush() { if (hold_) return; if (n_ && sink_) sink_(ctx_, buf_, n_); n_ = 0; }
  size_t size() const { return n_; }              // Sammeln: Länge des Gesammelten
  bool overflowed() const { return over_; }       // Sammeln: passte nicht in den Puffer (Rest wurde verworfen)

 private:
  void put(char c) {
    if (n_ == cap_) { if (hold_) { over_ = true; return; } flush(); }
    buf_[n_++] = c;
  }
  void puts(const char* s) { for (; *s; s++) put(*s); }
  void sep() { if (!first_[depth_]) put(','); first_[depth_] = false; }
  void key(const char* k) { sep(); put('"'); puts(k); put('"'); put(':'); }
  void open(char c) { put(c); if (depth_ < MAX_DEPTH) depth_++; first_[depth_] = true; }
  void close(char c) { put(c); if (depth_ > 1) depth_--; }
  void text(const char* v) {
    put('"');
    for (; *v; v++) { if (*v == '"' || *v == '\\') put('\\'); if ((uint8_t)*v >= 0x20) put(*v); }   // Steuerzeichen weglassen
    put('"');
  }
  static constexpr int MAX_DEPTH = 5;
  Sink sink_;
  void* ctx_;
  char* buf_;
  size_t cap_;
  bool hold_;
  bool over_ = false;
  size_t n_ = 0;
  int depth_ = 1;
  bool first_[MAX_DEPTH + 1] = {};
};

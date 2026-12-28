#pragma once
#include <stdint.h>

// Kindersicherung: 4-stelliger Code mit Sperre gegen Ausprobieren. Rein, ohne Hardware; alle UI-Instanzen teilen sich ein Objekt (docs/de/ui.md, Abschnitt 12).
namespace sauna {

class IPinStore {
 public:
  virtual ~IPinStore() = default;
  virtual void savePin(uint16_t code, uint8_t fehler) = 0;
};

class PinLock {
 public:
  static constexpr uint16_t AUS = 0xFFFF;
  static constexpr uint8_t FREIE_VERSUCHE = 5;

  void setStore(IPinStore* s) { store_ = s; }
  // Gespeicherter Stand nach dem Start: war gesperrt, beginnt die Sperre von vorn (Stecker ziehen hilft nicht).
  void load(uint16_t code, uint8_t fehler, uint32_t now) { code_ = code <= 9999 ? code : AUS; fehler_ = fehler; sperren(now); }
  bool aktiv() const { return code_ != AUS; }
  uint32_t sperreMs(uint32_t now) const { return gesperrt_ && (int32_t)(bis_ - now) > 0 ? bis_ - now : 0; }
  void tick(uint32_t now) { if (gesperrt_ && (int32_t)(now - bis_) >= 0) gesperrt_ = false; }
  bool pruefen(uint16_t eingabe, uint32_t now) {
    tick(now);
    if (!aktiv() || gesperrt_) return false;
    if (eingabe == code_) { if (fehler_) { fehler_ = 0; speichern(); } return true; }
    if (fehler_ < 255) fehler_++;
    speichern();
    sperren(now);
    return false;
  }
  void setzen(uint16_t code) { code_ = code; fehler_ = 0; gesperrt_ = false; speichern(); }
  void loeschen() { setzen(AUS); }

 private:
  void sperren(uint32_t now) {   // ab dem 5. Fehlversuch 1 min, dann 5 min, dann jeweils 15 min
    gesperrt_ = aktiv() && fehler_ >= FREIE_VERSUCHE;
    if (gesperrt_) bis_ = now + (fehler_ == FREIE_VERSUCHE ? 1u : fehler_ == FREIE_VERSUCHE + 1 ? 5u : 15u) * 60000u;
  }
  void speichern() { if (store_) store_->savePin(code_, fehler_); }
  IPinStore* store_ = nullptr;
  uint16_t code_ = AUS;
  uint8_t fehler_ = 0;
  bool gesperrt_ = false;
  uint32_t bis_ = 0;
};

}  // namespace sauna

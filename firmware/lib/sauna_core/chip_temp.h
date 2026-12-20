#pragma once
#include <math.h>
#include <stdint.h>

namespace sauna {

// Chiptemperatur des ESP32 (interner Sensor, Rohwert aus temperatureRead): glättet, wendet einen Kalibrier-Offset an
// und meldet Überhitzung mit Hysterese. Rein, ohne Arduino; Messung, NVS und MQTT liegen in platform/esp32/mqtt_adapter.cpp.
// Der Sensor des klassischen ESP32 ist ungenau (Schritte von ca. 0,56 K, Abweichung mehrere K): ein Ein-Punkt-Offset reicht für eine Warnung.
class ChipTemp {
 public:
  static constexpr float WARN_C = 70.0f;       // ab hier Überhitzung (Messwert nach Offset)
  static constexpr float CLEAR_C = 65.0f;      // darunter fällt das Flag wieder (Hysterese 5 K, kein Flackern)
  static constexpr float RAW_MIN_C = 0.0f;     // Rohwerte außerhalb gelten als Sensorfehler (Sensor liefert bei Ausfall -17,8 oder 148,9)
  static constexpr float RAW_MAX_C = 125.0f;
  static constexpr uint8_t MIN_SAMPLES = 5;    // so viele Messungen, bevor ein Wert gilt (Glättung eingeschwungen)

  void setOffset(float o) { offset_ = isnan(o) ? 0.0f : o; }
  float offset() const { return offset_; }

  // Eine Rohmessung einspeisen (Takt 1 s). Ungültige Werte werden verworfen.
  void sample(float raw) {
    if (isnan(raw) || raw < RAW_MIN_C || raw > RAW_MAX_C) return;
    smooth_ = n_ == 0 ? raw : smooth_ + 0.2f * (raw - smooth_);   // EMA, Zeitkonstante ca. 5 s
    if (n_ < 255) n_++;
    if (!valid()) return;
    float v = value();
    if (v >= WARN_C) over_ = true;
    else if (v < CLEAR_C) over_ = false;
  }

  bool valid() const { return n_ >= MIN_SAMPLES; }
  float raw() const { return valid() ? smooth_ : NAN; }
  float value() const { return valid() ? smooth_ + offset_ : NAN; }   // kalibriert, NaN ohne gültige Messung
  bool overheat() const { return over_; }

  // Ein-Punkt-Kalibrierung: ref = tatsächliche Temperatur des Chips (z. B. Raumtemperatur nach langer Ruhezeit, kurz nach dem Start).
  // false ohne gültige Messung oder bei unplausibler Referenz (Offset bleibt).
  bool calibrate(float ref) {
    if (!valid() || isnan(ref) || ref < 0.0f || ref > 60.0f) return false;
    offset_ = ref - smooth_;
    over_ = value() >= WARN_C;
    return true;
  }

 private:
  float smooth_ = 0.0f;
  float offset_ = 0.0f;
  uint8_t n_ = 0;
  bool over_ = false;
};

}  // namespace sauna

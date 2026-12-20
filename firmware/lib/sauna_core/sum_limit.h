#pragma once
#include "types.h"

namespace sauna {

enum class Changed : uint8_t { TEMP, FEUCHTE };
struct TempFeuchte { float t, h; };

// UI-Regel: Übernimmt der Nutzer eine Temperatur oder Feuchte, die die Summengrenze (Config.tPlusHMax) überschreitet,
// wird der ANDERE Wert automatisch verringert. Gilt nur bei Feuchtbetrieb (h > 0). Der Controller lehnt Überschreitungen trotzdem ab
// (Absicherung, auch für MQTT/Web); die Anpassung ist reine Bedienhilfe der Frontends.
inline TempFeuchte applySumLimit(TempFeuchte v, Changed changed, const Config& cfg) {
  if (v.h <= 0 || v.t + v.h <= cfg.tPlusHMax) return v;
  if (changed == Changed::TEMP) {
    v.h = cfg.tPlusHMax - v.t;
    if (v.h < cfg.hMin) v.h = cfg.hMin;
  } else {
    v.t = cfg.tPlusHMax - v.h;
    if (v.t < cfg.tMin) v.t = cfg.tMin;
  }
  return v;
}

}  // namespace sauna

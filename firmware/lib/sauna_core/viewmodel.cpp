#include "viewmodel.h"
#include <stdio.h>
#include "eta.h"

namespace sauna {

size_t formatHM(char* buf, size_t n, uint32_t sek) {
  uint32_t min = (sek + 59) / 60;
  int w = snprintf(buf, n, "%lu:%02lu", (unsigned long)(min / 60), (unsigned long)(min % 60));
  return w < 0 ? 0 : (size_t)w;
}

static void fmtVal(char* buf, size_t n, float v) {
  if (isnan(v)) snprintf(buf, n, "--");
  else snprintf(buf, n, "%d", (int)lroundf(v));
}

static uint8_t pct(float v, float start, float soll) {
  if (isnan(v) || isnan(start) || soll <= start) return v >= soll && !isnan(v) ? 100 : 0;
  float p = (v - start) / (soll - start) * 100.0f;
  return p <= 0 ? 0 : p >= 100 ? 100 : (uint8_t)p;
}

ViewModel buildViewModel(const SaunaSnapshot& s) {
  ViewModel v;
  if (s.zeitAn) { snprintf(v.zeitstart, sizeof v.zeitstart, "%02u:%02u", (unsigned)(s.zeitMin / 60 % 24), (unsigned)(s.zeitMin % 60)); v.zeitProg = s.zeitProg; }
  v.screen = s.state;
  v.busStoerung = (s.fehler & ERR_BUS) != 0;
  v.veraltet = v.busStoerung;
  v.wasserLeer = (s.fehler & ERR_WASSER) != 0;
  v.ungeluefet = s.ungeluefet;
  v.sync = (uint8_t)s.sync;
  v.heiztOfen = s.heiztOfen; v.heiztVerdampfer = s.heiztVerdampfer;
  fmtVal(v.istTemp, sizeof v.istTemp, s.tIst);
  fmtVal(v.istFeuchte, sizeof v.istFeuchte, s.hIst);

  bool betrieb = s.state == State::AUFHEIZEN || s.state == State::BETRIEBSBEREIT;
  if (betrieb) {
    v.ziele = true;
    v.zeigeFeuchte = HAS_STEAMER && s.feuchteAktiv;
    v.modus = s.program == Program::HEISS ? Symbol::FLAMME : (s.hSoll > 0 ? Symbol::TROPFEN : Symbol::FLAMME);
    fmtVal(v.sollTemp, sizeof v.sollTemp, s.tSoll);
    if (s.hSoll > 0) fmtVal(v.sollFeuchte, sizeof v.sollFeuchte, s.hSoll);
    if (s.state == State::AUFHEIZEN && s.etaSek != 0xFFFFFFFFu) {
      formatHM(v.fertigIn, sizeof v.fertigIn, s.etaSek);
      v.fertigGrob = s.etaLaeufe < EtaModel::GUT_AB;
      if (s.etaModell) {
        v.etaAnzeige = true;
        uint32_t m = (s.etaSek + 59) / 60; v.etaMin = m > 0xFFFF ? 0xFFFF : (uint16_t)m;
        if (s.uhrMin != 0xFFFF) { uint32_t t = (s.uhrMin + m) % 1440; snprintf(v.bereitUm, sizeof v.bereitUm, "%02u:%02u", (unsigned)(t / 60), (unsigned)(t % 60)); }
      }
    }
    v.balkenTemp = pct(s.tIst, s.tStart, s.tSoll);
    if (v.etaAnzeige) {   // Balken der Restzeitkarte: Anteil der verbleibenden Prognose, wird kürzer (Anzeige von rechts verankert)
      uint32_t b = s.etaStartSek ? s.etaSek * 100u / s.etaStartSek : 100u;
      v.balkenZeit = b > 100 ? 100 : (uint8_t)b;
    }
    if (s.feuchteAktiv) v.balkenFeuchte = pct(s.hIst, s.hStart, s.hSoll);
  } else if (s.state == State::LUEFTEN_NACHHEIZEN) {
    v.modus = Symbol::LUEFTER;
  }
  if (s.state != State::AUS) {
    formatHM(v.restzeit, sizeof v.restzeit, v.etaAnzeige ? s.etaSek : s.restSek);   // Aufheizen mit Modell: Prognose bis bereit statt Restlaufzeit
    formatHM(v.gesamt, sizeof v.gesamt, s.gesamtSek);
    v.restSek = s.restSek;
    if (!v.etaAnzeige) v.balkenZeit = s.gesamtSek ? (uint8_t)((uint64_t)s.restSek * 100 / s.gesamtSek) : 0;
  }
  return v;
}

}  // namespace sauna

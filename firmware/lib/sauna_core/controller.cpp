#include "controller.h"
#include <stdlib.h>

namespace sauna {

static bool feq(float a, float b) { return (isnan(a) && isnan(b)) || a == b; }
static bool same(const SaunaSnapshot& a, const SaunaSnapshot& b) {   // ohne seq
  return a.state == b.state && a.program == b.program && feq(a.tIst, b.tIst) && feq(a.hIst, b.hIst) && feq(a.tSoll, b.tSoll) &&
         feq(a.hSoll, b.hSoll) && feq(a.tStart, b.tStart) && feq(a.hStart, b.hStart) && a.feuchteAktiv == b.feuchteAktiv &&
         a.restSek == b.restSek && a.gesamtSek == b.gesamtSek && a.etaSek == b.etaSek && a.etaLaeufe == b.etaLaeufe && a.etaModell == b.etaModell && a.etaStartSek == b.etaStartSek && a.modellAktiv == b.modellAktiv && a.ungeluefet == b.ungeluefet && a.letzterGang == b.letzterGang && a.fehler == b.fehler &&
         a.tuerSensor == b.tuerSensor && a.tuerBekannt == b.tuerBekannt && a.tuerOffen == b.tuerOffen &&
         a.ofen == b.ofen && a.verdampfer == b.verdampfer && a.luefter == b.luefter && a.licht == b.licht && a.heiztOfen == b.heiztOfen && a.heiztVerdampfer == b.heiztVerdampfer &&
         a.zeitAn == b.zeitAn && a.zeitProg == b.zeitProg && a.zeitMin == b.zeitMin && a.zeitStartMin == b.zeitStartMin && a.zeitAuto == b.zeitAuto && a.zeitErg == b.zeitErg && a.leerlaufAus == b.leerlaufAus && a.sync == b.sync;
}

void SaunaController::begin(uint32_t now) {
  ungeluefet_ = HAS_FAN && storage_.loadUngeluefet();
  { EtaModel m; if (storage_.loadEta(m)) eta_ = m; }
  modellAktiv_ = storage_.loadModellAktiv();
  hasMemo_ = storage_.loadProgram(memo_);
  letzterGang_ = storage_.loadLetzterGang();
  { ZeitStart z; if (storage_.loadZeitStart(z) && z.min < 1440 && (z.prog == 1 || z.prog == 2)) zs_ = z; }
  zsSaved_ = zs_;
  saved_ = hasMemo_ ? memo_ : ProgramMemo();
  state_ = State::AUS;
  PlantStatus ps = plant_.status();
  syncPlant(ps, now);
  publish(ps, now);
}

void SaunaController::reset(uint32_t now) {
  state_ = State::AUS;
  program_ = Program::KEINS;
  tSoll_ = hSoll_ = 0; tStart_ = hStart_ = NAN;
  reachedPending_ = false;
  haveSent_ = false;
  tick(now);
}

void SaunaController::setLetzterGang(uint8_t g) {
  if (g != 1 && g != 2) return;
  letzterGang_ = g;
  storage_.saveLetzterGang(g);
}

void SaunaController::etaZuruecksetzen(int i) {
  for (int k = 0; k < 3; k++) if (i < 0 || i == k) { eta_.sek[k] = 0; eta_.n[k] = 0; }
  storage_.saveEta(eta_);
}

void SaunaController::ladeGespeichertes() {
  ungeluefet_ = HAS_FAN && storage_.loadUngeluefet();
  eta_ = EtaModel();
  { EtaModel m; if (storage_.loadEta(m)) eta_ = m; }
  letzterGang_ = storage_.loadLetzterGang();
  zs_ = ZeitStart();   // Zeitstart wie beim Start laden (ein simulierter bleibt nicht scharf)
  { ZeitStart z; if (storage_.loadZeitStart(z) && z.min < 1440 && (z.prog == 1 || z.prog == 2)) zs_ = z; }
  zsSaved_ = zs_;
}

void SaunaController::merkeGang() {   // Ziele erreicht (BETRIEBSBEREIT): Feucht = Programm mit Feuchteziel (wie Symbol in viewmodel.cpp), sonst Heiß
  uint8_t g = (program_ != Program::HEISS && hSoll_ > 0) ? 2 : 1;
  if (g != letzterGang_) { letzterGang_ = g; storage_.saveLetzterGang(g); }
  naechstesVorlegen();
}

void SaunaController::naechstesVorlegen() {
  if (!(HAS_STEAMER && NEXT_PROGRAM_HINT) || zs_.an) return;   // scharf: die Wahl gehört dem Nutzer
  zs_.prog = letzterGang_ == 1 ? 2 : 1;
  zsProgMs_ = 0;
  zeitSpeichern();
}

void SaunaController::setMerker(bool v) {
  if (ungeluefet_ == v) return;
  ungeluefet_ = v;
  storage_.saveUngeluefet(v);   // nur bei Änderung (Flash-Verschleiß)
}

bool SaunaController::valuesOk(float t, float h) const {
#if !HAS_STEAMER
  if (h > 0) return false;   // Ofen ohne Verdampfer: keine Feuchte
#endif
  if (!(t >= cfg_.tMin && t <= cfg_.tMax)) return false;
  if (h != 0 && !(h >= cfg_.hMin && h <= cfg_.hMax)) return false;
  if (h != 0 && t + h > cfg_.tPlusHMax) return false;   // Temperatur + Feuchte begrenzt
  return true;
}

void SaunaController::enter(State s, uint32_t now) {
  state_ = s;
  reachedPending_ = false;
  ventWait_ = false;
  (void)now;
}

bool SaunaController::ofenLaeuft(const PlantStatus& ps) const { return ps.valid && ps.ofen; }

void SaunaController::lichtSetzen(bool an, uint32_t now) {
  lichtSoll_ = an; lichtNr_++;
  lichtOffen_ = true; lichtBisMs_ = now + LICHT_WARTE_MS;
}

void SaunaController::switchOff(uint32_t now) {
  if (HAS_LIGHT && cfg_.lichtNachMin >= 0) { lichtTimer_ = true; lichtAusMs_ = now + cfg_.lichtNachMin * 60000u; }
  program_ = Program::KEINS;
#if !HAS_FAN
  enter(State::AUS, now);
  return;
#endif
  setMerker(true);
  totalMs_ = cfg_.wartetimerMin * 60000u;
  endMs_ = now + totalMs_;
  enter(State::WARTET_AUF_LUEFTUNG, now);
}

void SaunaController::startVent(uint32_t now) {
  program_ = Program::KEINS;
  totalMs_ = cfg_.luftdauerMin * 60000u;
  endMs_ = now + totalMs_;
  enter(State::LUEFTEN_NACHHEIZEN, now);
}

CmdResult SaunaController::startProgram(const Cmd& c, uint32_t now) {
  if (state_ != State::AUS && state_ != State::WARTET_AUF_LUEFTUNG) return CmdResult::FALSCHER_ZUSTAND;
  ProgramValues v;
  switch (c.program) {
    case Program::HEISS: v = cfg_.heiss; v.hSoll = 0; break;
    case Program::FEUCHT:
#if !HAS_STEAMER
      return CmdResult::WERT_UNZULAESSIG;   // kein Verdampfer
#endif
      v = cfg_.feucht; break;
    case Program::FREI: v = {c.tSoll, c.hSoll, c.minuten}; break;
    default: return CmdResult::WERT_UNZULAESSIG;
  }
  PlantStatus ps = plant_.status();
  // Reihenfolge der Ablehnungen: Tür, Bus, Wasser, Werte. Alle Quellen laufen hier durch; die Tür sperrt nur den Fernstart (Display zeigt nur an).
  if (c.source != Source::TOUCH && sensors_.doorPresent()) {
    if (!sensors_.doorKnown()) return CmdResult::TUER_UNBEKANNT;
    if (sensors_.doorOpen()) return CmdResult::TUER_OFFEN;
  }
  if (!ps.valid) return CmdResult::BUS_AUSGEFALLEN;
  if (v.hSoll > 0 && (ps.wasserLeer || wasserWarn_)) return CmdResult::WASSER_LEER;
  if (!valuesOk(v.tSoll, v.hSoll) || v.minuten < 1 || v.minuten > cfg_.restMaxMin) return CmdResult::WERT_UNZULAESSIG;
  if (c.program == Program::FEUCHT && v.hSoll <= 0) return CmdResult::WERT_UNZULAESSIG;

  zsAuto_ = false;   // manueller Start (der Zeitstart setzt das Flag danach)
  doorSeen_ = false; leerlaufAus_ = false; readyMs_ = 0;
  program_ = c.program;
  tSoll_ = v.tSoll; hSoll_ = v.hSoll;
  tStart_ = ps.tIst; hStart_ = ps.hIst;
  totalMs_ = v.minuten * 60000u;
  endMs_ = now + totalMs_;   // Annahme: eigener Timer führt die Restzeit (Quelle bei Busrückkehr offen, architektur.md Abschnitt 5)
  startMs_ = now; tDone_ = hDone_ = false; humidAtStart_ = v.hSoll > 0; learnOk_ = true; leRan_ = false; leOffSinceMs_ = 0;
  modellInit(ps, now, false);
  lichtTimer_ = false;
  if (HAS_LIGHT && cfg_.lichtNachMin >= 0) lichtSetzen(true, now);
  enter(State::AUFHEIZEN, now);   // Merker bleibt gesetzt
  return CmdResult::OK;
}

CmdResult SaunaController::submit(const Cmd& c, uint32_t now) {
  CmdResult r = CmdResult::OK;
  if (!HAS_FAN && (c.type == CmdType::JETZT_LUEFTEN || c.type == CmdType::UEBERSPRINGEN || c.type == CmdType::LUEFTEN_ABBRECHEN)) return CmdResult::WERT_UNZULAESSIG;
  bool running = state_ == State::AUFHEIZEN || state_ == State::BETRIEBSBEREIT;
  switch (c.type) {
    case CmdType::START: r = startProgram(c, now); break;
    case CmdType::AUS:
      if (running) switchOff(now);
      else if (state_ == State::LUEFTEN_NACHHEIZEN) { setMerker(false); enter(State::AUS, now); }
      break;   // in AUS/WARTET: nichts zu tun, kein Fehler (idempotent, z. B. für MQTT)
    case CmdType::JETZT_LUEFTEN:
      if (state_ == State::AUS || state_ == State::WARTET_AUF_LUEFTUNG) {
        if (ofenLaeuft(plant_.status())) ventWait_ = true;   // Nachlauf klappt erst bei echt ausgeschaltetem Ofen: in tick starten, sobald die LE "Ofen aus" meldet
        else startVent(now);
      }
      else r = CmdResult::FALSCHER_ZUSTAND;
      break;
    case CmdType::UEBERSPRINGEN:
      if (state_ == State::WARTET_AUF_LUEFTUNG) { setMerker(false); enter(State::AUS, now); }
      else r = CmdResult::FALSCHER_ZUSTAND;
      break;
    case CmdType::LUEFTEN_ABBRECHEN:
      if (state_ == State::LUEFTEN_NACHHEIZEN) { setMerker(false); enter(State::AUS, now); }
      else r = CmdResult::FALSCHER_ZUSTAND;
      break;
    case CmdType::SET_RESTZEIT:
      if (!running) r = CmdResult::FALSCHER_ZUSTAND;
      else if (c.minuten < 1 || c.minuten > cfg_.restMaxMin) r = CmdResult::WERT_UNZULAESSIG;
      else { totalMs_ = c.minuten * 60000u; endMs_ = now + totalMs_; }
      break;
    case CmdType::SET_ZIELE:
      if (!running) r = CmdResult::FALSCHER_ZUSTAND;
      else {
        float h = (program_ == Program::HEISS) ? 0.0f : c.hSoll;
        if (program_ == Program::FEUCHT && h <= 0) r = CmdResult::WERT_UNZULAESSIG;
        else if (h > 0 && (lastPs_.wasserLeer || wasserWarn_)) r = CmdResult::WASSER_LEER;
        else if (!valuesOk(c.tSoll, h)) r = CmdResult::WERT_UNZULAESSIG;
        else { tSoll_ = c.tSoll; hSoll_ = h; learnOk_ = false; }   // kein Rückweg nach AUFHEIZEN
      }
      break;
    case CmdType::SET_TEMPERATUR:   // MQTT: nur ein Wert, der andere bleibt; keine automatische Anpassung (Summengrenze lehnt ab)
      if (!running) r = CmdResult::FALSCHER_ZUSTAND;
      else if (!valuesOk(c.tSoll, hSoll_)) r = CmdResult::WERT_UNZULAESSIG;
      else { tSoll_ = c.tSoll; learnOk_ = false; }
      break;
    case CmdType::SET_FEUCHTE:
      if (!running) r = CmdResult::FALSCHER_ZUSTAND;
      else if (program_ == Program::HEISS) r = CmdResult::WERT_UNZULAESSIG;            // Heiß hat keine Feuchte
      else if (program_ == Program::FEUCHT && c.hSoll <= 0) r = CmdResult::WERT_UNZULAESSIG;
      else if (c.hSoll > 0 && (lastPs_.wasserLeer || wasserWarn_)) r = CmdResult::WASSER_LEER;
      else if (!valuesOk(tSoll_, c.hSoll)) r = CmdResult::WERT_UNZULAESSIG;
      else { hSoll_ = c.hSoll; learnOk_ = false; }
      break;
    case CmdType::SET_MODELL:
      if (modellAktiv_ != (c.minuten != 0)) { modellAktiv_ = c.minuten != 0; storage_.saveModellAktiv(modellAktiv_); prognoseMs_ = 0; }
      break;
    case CmdType::LICHT:
      if (!HAS_LIGHT) r = CmdResult::WERT_UNZULAESSIG;
      else if (!plant_.status().valid) r = CmdResult::BUS_AUSGEFALLEN;
      else { lichtTimer_ = false; lichtSetzen(c.minuten != 0, now); }   // von Hand hat Vorrang vor der Automatik
      break;
    case CmdType::ZEIT_AN:
      zs_.an = c.minuten != 0;
      zsProgMs_ = 0; zsErg_ = ZE_KEIN;
      zeitSpeichern();
      break;
    case CmdType::ZEIT_UHR:
      if (c.minuten >= 1440) r = CmdResult::WERT_UNZULAESSIG;
      else { zs_.min = (uint16_t)c.minuten; zsErg_ = ZE_KEIN; zeitSpeichern(); }
      break;
    case CmdType::ZEIT_PROG:
      if (c.program != Program::HEISS && !(HAS_STEAMER && c.program == Program::FEUCHT)) r = CmdResult::WERT_UNZULAESSIG;
      else { zs_.prog = c.program == Program::HEISS ? 1 : 2; zsProgMs_ = 0; zsErg_ = ZE_KEIN; zeitSpeichern(); }
      break;
    case CmdType::WASSER_GEFUELLT:   // Nutzer hat nachgefüllt: Warnung weg; der Planer schaltet den Verdampfer einmal aus und wieder ein wie am Bedienteil (50 00 quittiert den Alarm der LE)
      if (!wasserWarn_ && !lastPs_.wasserLeer) r = CmdResult::FALSCHER_ZUSTAND;
      else { wasserWarn_ = false; wasserLeer_ = false; wasserIgnore_ = true; wasserIgnoreUntilMs_ = now + WASSER_IGNORE_MS; wasserQuit_++; }
      break;
  }
  if (r == CmdResult::OK) tick(now);   // Zustand und Snapshot sofort aktualisieren
  return r;
}

bool SaunaController::reached(const PlantStatus& ps) const {
  if (!ps.valid || isnan(ps.tIst)) return false;
  if (ps.tIst < tSoll_ - cfg_.zielToleranz) return false;
  bool humid = humidWanted() && !wasserLeer_;   // bei leerem Wasser zählt die Feuchte nicht
  if (humid && (isnan(ps.hIst) || ps.hIst < hSoll_ - cfg_.zielToleranz)) return false;
  return true;
}

// Neustart des ESP bei laufender Leistungseinheit (Absturz, Brownout, OTA): das Programm wird übernommen, nichts abgeschaltet. Die LE meldet ihre Sollwerte nicht;
// sie kommen aus dem gesehenen Befehl, sonst aus dem gespeicherten Programm, sonst konservativ aus den Ist-Werten (Temperatur abgerundet, nie heißer als jetzt).
void SaunaController::adopt(const PlantStatus& ps, uint32_t now) {
  if (HAS_FAN && ps.valid && ps.nachlauf && !ps.ofen) {   // Lüftungsphase (Nachlauf der LE) läuft: übernehmen, Restzeit aus der LE, sonst die Lüftdauer
    uint32_t rest = !isnan(ps.nachlaufMin) && ps.nachlaufMin > 0 ? (uint32_t)ceilf(ps.nachlaufMin) : cfg_.luftdauerMin;
    program_ = Program::KEINS;
    totalMs_ = (rest > cfg_.luftdauerMin ? rest : cfg_.luftdauerMin) * 60000u;
    endMs_ = now + rest * 60000u;
    enter(State::LUEFTEN_NACHHEIZEN, now);
    return;
  }
  if (!ps.valid || !ps.ofen || isnan(ps.restMin) || ps.restMin <= 0) return;
  uint32_t rest = (uint32_t)ceilf(ps.restMin);
  if (rest > cfg_.restMaxMin) rest = cfg_.restMaxMin;
  bool memoOk = hasMemo_ && memo_.program != (uint8_t)Program::KEINS && (float)memo_.minuten + 1.0f >= ps.restMin;
  float t, h;
  if (!isnan(ps.tSoll)) t = ps.tSoll; else if (memoOk) t = memo_.tSoll; else t = isnan(ps.tIst) ? cfg_.tMin : floorf(ps.tIst);
  if (!isnan(ps.hSoll)) h = ps.verdampfer ? ps.hSoll : 0.0f; else if (memoOk) h = memo_.hSoll; else h = (ps.verdampfer && !isnan(ps.hIst)) ? floorf(ps.hIst) : 0.0f;
  if (t < cfg_.tMin) t = cfg_.tMin;
  if (t > cfg_.tMax) t = cfg_.tMax;
  if (h > 0 && (h < cfg_.hMin || h > cfg_.hMax || t + h > cfg_.tPlusHMax)) h = 0;
  program_ = memoOk ? (Program)memo_.program : Program::FREI;
  if (program_ == Program::HEISS) h = 0;
  tSoll_ = t; hSoll_ = h;
  tStart_ = ps.tIst; hStart_ = ps.hIst;
  uint32_t total = memoOk && memo_.minuten > rest ? memo_.minuten : rest;
  totalMs_ = total * 60000u;
  endMs_ = now + rest * 60000u;
  doorSeen_ = false; leerlaufAus_ = false; readyMs_ = 0;   // Türfenster beginnt nach der Übernahme neu
  startMs_ = now; tDone_ = hDone_ = false; humidAtStart_ = h > 0; learnOk_ = false;   // Zeiten eines übernommenen Laufs werden nicht gelernt
  modellInit(ps, now, ps.verdampfer);
  leRan_ = true; leOffSinceMs_ = 0;
  enter(State::AUFHEIZEN, now);
}

// Niemand da? Öffnet im Fenster von Start + 10 min bis Bereit + 30 min keiner die Tür, geht die Sauna aus.
// Braucht einen Türsensor mit bekanntem Zustand; ohne ihn entfällt die Abschaltung (kein Beleg, dass jemand da war oder nicht).
bool SaunaController::leerlaufAbschaltung(uint32_t now) {
  if (!sensors_.doorPresent() || !sensors_.doorKnown()) return false;
  if ((uint32_t)(now - startMs_) < LEERLAUF_AB_MS) return false;
  if (sensors_.doorOpen()) doorSeen_ = true;
  return state_ == State::BETRIEBSBEREIT && !doorSeen_ && (uint32_t)(now - readyMs_) >= LEERLAUF_NACH_BEREIT_MS;
}

void SaunaController::zeitSpeichern() {
  if (zs_ != zsSaved_) { zsSaved_ = zs_; storage_.saveZeitStart(zs_); }
}

// Zeitstart: Zielzeit = "bereit um". Startzeit = Zielzeit - Heizprognose aus dem Heizmodell (Testparameter, Ungenauigkeit vom Nutzer hingenommen).
// Beim Start gelten die Prüfungen des normalen Fernstarts (Tür, Bus, Wasser). Jeder Versuch, auch ein abgelehnter, schaltet den Zeitstart aus ("verfällt ersatzlos", kein Nachholen).
// Liegt die Startzeit schon hinter uns, startet er sofort: so früh wie möglich.
void SaunaController::zeitstart(const PlantStatus& ps, uint32_t now) {
  zsStartMin_ = 0xFFFF;
  if (!zs_.an || tagSek_ == NO_TIME || !adoptDone_) return;
  const ProgramValues& v = zs_.prog == 2 ? cfg_.feucht : cfg_.heiss;
  const bool humid = zs_.prog == 2 && v.hSoll > 0;
  const bool laeuft = state_ == State::AUFHEIZEN || state_ == State::BETRIEBSBEREIT;
  // Im Betrieb bleibt die Prognose stehen: von der heißen Kabine aus gerechnet rückte die Startzeit bis an die Zielzeit.
  if (!(laeuft && zsProgMs_) && ps.valid && !isnan(ps.tIst) && modell_.valid() && (!zsProgMs_ || (uint32_t)(now - zsProgMs_) >= 30000)) {
    HeizSim sim; sim.init(ps.tIst, ps.hIst);
    float p = heizPrognose(modell_, sim, v.tSoll, humid ? v.hSoll : 0.0f, humid, cfg_.zielToleranz);
    if (!isnan(p)) zsProgSek_ = p;
    zsProgMs_ = now ? now : 1;
  }
  const int32_t ziel = (int32_t)zs_.min * 60;
  int32_t bis = ziel - (int32_t)tagSek_;   // Sekunden bis zur nächsten Zielzeit
  if (bis < 0) bis += 86400;
  { int32_t st = ziel - (int32_t)zsProgSek_; while (st < 0) st += 86400; zsStartMin_ = (uint16_t)((st / 60) % 1440); }
  if (laeuft) {   // Sauna läuft zur Startzeit schon: verfällt. Mindestens 1 min vor der Zielzeit, sonst bliebe er bei Prognose 0 für morgen scharf.
    if ((float)bis <= fmaxf(zsProgSek_, 60.0f)) { zs_.an = false; zeitSpeichern(); zsStartMin_ = 0xFFFF; zsErg_ = ZE_ZUSTAND; naechstesVorlegen(); }
    return;
  }
  if (state_ != State::AUS && state_ != State::WARTET_AUF_LUEFTUNG) return;
  if ((float)bis > zsProgSek_) return;   // Startzeit noch nicht erreicht
  zs_.an = false; zeitSpeichern(); zsStartMin_ = 0xFFFF;
  CmdResult r = startProgram(Cmd::start(zs_.prog == 2 ? Program::FEUCHT : Program::HEISS, Source::INTERN), now);
  switch (r) {
    case CmdResult::OK: zsErg_ = ZE_GESTARTET; zsAuto_ = true; break;
    case CmdResult::FALSCHER_ZUSTAND: zsErg_ = ZE_ZUSTAND; break;
    case CmdResult::TUER_OFFEN: case CmdResult::TUER_UNBEKANNT: zsErg_ = ZE_TUER; break;
    case CmdResult::WASSER_LEER: zsErg_ = ZE_WASSER; break;
    case CmdResult::BUS_AUSGEFALLEN: zsErg_ = ZE_BUS; break;
    default: zsErg_ = ZE_WERT; break;
  }
}

void SaunaController::saveMemo() {
  if (!adoptDone_) return;   // sonst würde das Start-AUS den gespeicherten Stand überschreiben, bevor über die Übernahme entschieden ist
  ProgramMemo m;
  if (state_ == State::AUFHEIZEN || state_ == State::BETRIEBSBEREIT) {
    m.program = (uint8_t)program_; m.tSoll = tSoll_; m.hSoll = hSoll_; m.minuten = totalMs_ / 60000u;
  }
  if (m != saved_) { saved_ = m; storage_.saveProgram(m); }
}

void SaunaController::tick(uint32_t now) {
  PlantStatus ps = plant_.status();
  lastPs_ = ps;
  if (wasserIgnore_ && (!ps.wasserLeer || (int32_t)(now - wasserIgnoreUntilMs_) >= 0)) wasserIgnore_ = false;   // alter Alarm quittiert oder Frist um: ab jetzt zählt ein Alarm wieder
  if (ps.wasserLeer && !wasserIgnore_) wasserWarn_ = true;
  wasserLeer_ = wasserWarn_;
  if (!adoptDone_) {
    if (state_ != State::AUS) adoptDone_ = true;                 // Programm wurde selbst gestartet
    else if (ps.valid) {                                         // erster gültiger Busstand: läuft die LE schon, übernehmen
      if (!adoptSeen_) { adoptSeen_ = true; adoptSeenMs_ = now; }
      bool warte = ((ps.ofen && isnan(ps.tSoll)) || (ps.nachlauf && isnan(ps.nachlaufMin))) && (uint32_t)(now - adoptSeenMs_) < ADOPT_WAIT_MS;   // die Soll-Abfragen (23/51/29/53) kommen im ersten Zyklus der Sitzung
      if (!warte) { adoptDone_ = true; adopt(ps, now); }
    }
  }
  if (state_ == State::AUFHEIZEN || state_ == State::BETRIEBSBEREIT) {   // die LE hat das Programm von selbst beendet (Netz aus/ein, Übertemperatur, Dauerende): nachziehen
    if (ps.valid && ps.ofen) { leRan_ = true; leOffSinceMs_ = 0; }
    else if (ps.valid && leRan_) {
      if (!leOffSinceMs_) leOffSinceMs_ = now ? now : 1;
      else if ((uint32_t)(now - leOffSinceMs_) >= LE_AUS_MS) { leRan_ = false; leOffSinceMs_ = 0; switchOff(now); }
    }
  }

  if (lichtTimer_ && due(now, lichtAusMs_)) { lichtTimer_ = false; lichtSetzen(false, now); }
  if (lichtOffen_ && (due(now, lichtBisMs_) || (ps.valid && ps.licht == lichtSoll_ && due(now, lichtBisMs_ - LICHT_WARTE_MS + LICHT_STATUS_MS)))) lichtOffen_ = false;
  zeitstart(ps, now);
  if (state_ != State::AUFHEIZEN && state_ != State::BETRIEBSBEREIT) zsAuto_ = false;

  switch (state_) {
    case State::AUFHEIZEN:
    case State::BETRIEBSBEREIT:
      if (due(now, endMs_)) { switchOff(now); break; }
      if (leerlaufAbschaltung(now)) { leerlaufAus_ = true; switchOff(now); break; }   // danach wie jedes Ausschalten: Wartezeit, automatisches Lüften
      if (state_ == State::AUFHEIZEN) {
        trackEta(ps, now);
        modellStep(ps, now);
        if (reached(ps)) {
          if (!reachedPending_) { reachedPending_ = true; reachedSinceMs_ = now; }
          if ((uint32_t)(now - reachedSinceMs_) >= cfg_.zielHaltenMs) { learnEta(now); merkeGang(); readyMs_ = now; enter(State::BETRIEBSBEREIT, now); }
        } else {
          reachedPending_ = false;
        }
      }
      break;
    case State::WARTET_AUF_LUEFTUNG:
      if ((ventWait_ || due(now, endMs_)) && !ofenLaeuft(ps)) startVent(now);   // Ofen noch an: warten
      break;
    case State::LUEFTEN_NACHHEIZEN:
      if (due(now, endMs_)) { setMerker(false); enter(State::AUS, now); }
      break;
    case State::AUS:
      if (ventWait_ && !ofenLaeuft(ps)) startVent(now);
      break;
  }
  syncPlant(ps, now);
  publish(ps, now);
  saveMemo();
}

void SaunaController::trackEta(const PlantStatus& ps, uint32_t now) {
  if (!ps.valid) { learnOk_ = false; return; }   // Busausfall im Lauf: Zeiten sind nicht verlässlich
  if (!tDone_ && !isnan(ps.tIst) && ps.tIst >= tSoll_) { tDone_ = true; tDoneMs_ = now; }
  if (!hDone_ && humidWanted() && !wasserLeer_ && !isnan(ps.hIst) && ps.hIst >= hSoll_) { hDone_ = true; hDoneMs_ = now; }
}

void SaunaController::learnEta(uint32_t now) {
  (void)now;
  if (!learnOk_ || !tDone_ || (humidAtStart_ && !hDone_) || (humidAtStart_ != humidWanted())) return;
  EtaModel before = eta_;
  eta_.learn(humidAtStart_ ? 1 : 0, (tDoneMs_ - startMs_) / 1000.0f, tSoll_ - tStart_);
  if (humidAtStart_) eta_.learn(2, (hDoneMs_ - startMs_) / 1000.0f, hSoll_ - hStart_);
  if (eta_.n[0] != before.n[0] || eta_.n[1] != before.n[1] || eta_.n[2] != before.n[2]) storage_.saveEta(eta_);
  learnOk_ = false;
}

void SaunaController::modellInit(const PlantStatus& ps, uint32_t now, bool dampfLaeuft) {
  hsim_.init(ps.tIst, ps.hIst);
  frei_ = hsim_;
  const bool heiss = dampfGesehen_ && (uint32_t)(now - dampfMs_) < WASSER_HEISS_MS;
  if (dampfLaeuft || heiss) { hsim_.tVerd = modell_.tSiede; hsim_.siedet = true; }   // Übernahme: Sieden unbekannt, als vorbei annehmen
  simMs_ = now; prognoseMs_ = 0; prognoseSek_ = NAN; etaMaxSek_ = 0;
}

// Modell im 1-s-Takt mit den Schaltbits (Ofen, Verdampfer; nicht den Heizbits) füttern und mit den Messwerten nachführen.
void SaunaController::modellStep(const PlantStatus& ps, uint32_t now) {
  uint32_t ms = now - simMs_;
  if (ms < 1000) return;
  simMs_ = now;
  if (!ps.valid || !hsim_.ok) return;   // Busausfall: Modell steht
  float dt = ms > 30000 ? 30.0f : ms / 1000.0f;
  bool verd = ps.verdampfer && humidWanted() && !wasserLeer_;
  frei_.step(modell_, dt, tSoll_, ps.ofen, verd);
  hsim_.step(modell_, dt, tSoll_, ps.ofen, verd);
  hsim_.korrigiere(modell_, ps.tIst, ps.hIst, dt);
  hsim_.tempo(frei_, ps.tIst, dt);
  if (verd && hsim_.siedet) { dampfGesehen_ = true; dampfMs_ = now; }
}

bool SaunaController::modellPrognose(uint32_t now, float& sek) {
  if (!modellAktiv_ || !modell_.valid() || !hsim_.ok) return false;
  if (!prognoseMs_ || (uint32_t)(now - prognoseMs_) >= 2000) {
    bool humid = humidWanted() && !wasserLeer_;
    prognoseSek_ = heizPrognose(modell_, hsim_, tSoll_, hSoll_, humid, cfg_.zielToleranz);
    prognoseMs_ = now ? now : 1;
  }
  if (isnan(prognoseSek_)) return false;
  float rest = prognoseSek_ - (now - prognoseMs_) / 1000.0f;
  sek = rest > 0 ? rest : 0;
  return true;
}

// Zeit bis bereit: mit aktivem, gültigem Heizmodell dessen Prognose, sonst die lernende Schätzung (eta.h). Beides auf volle Minuten aufgerundet (ruhige Anzeige).
void SaunaController::estimateEta(const PlantStatus& ps, uint32_t now, SaunaSnapshot& s) {
  if (!ps.valid) return;
  float m;
  if (modellPrognose(now, m)) {
    uint32_t sek = (uint32_t)((m + 59.0f) / 60.0f) * 60u;
    s.etaSek = sek < 60 ? 60 : sek;
    s.etaLaeufe = 0; s.etaModell = true;
    if (s.etaSek > etaMaxSek_) etaMaxSek_ = s.etaSek;
    s.etaStartSek = etaMaxSek_;
    return;
  }
  float el = (now - startMs_) / 1000.0f;
  bool humid = humidWanted() && !wasserLeer_;
  float t = etaTeil(ps.tIst, tStart_, tSoll_, el, eta_.sek[humid ? 1 : 0]);
  float eta = t;
  uint16_t n = eta_.n[humid ? 1 : 0];
  if (humid) {
    float h = etaTeil(ps.hIst, hStart_, hSoll_, el, eta_.sek[2]);
    if (isnan(t) || isnan(h)) eta = NAN; else eta = fmaxf(t, h);
    if (eta_.n[2] < n) n = eta_.n[2];
  }
  if (isnan(eta)) return;
  s.etaSek = (uint32_t)((eta + 59.0f) / 60.0f) * 60u;
  s.etaLaeufe = n > 255 ? 255 : (uint8_t)n;
}

void SaunaController::syncPlant(const PlantStatus& ps, uint32_t now) {
  PlantCommand c;
  switch (state_) {
    case State::AUFHEIZEN:
    case State::BETRIEBSBEREIT:
      c.mode = PlantMode::HEIZEN;
      c.tSoll = tSoll_;
      c.hSoll = humidWanted() ? hSoll_ : 0;   // Wasser leer: Verdampfer bleibt an, die LE heizt ihn selbst nicht mehr; erst "Wasser aufgefüllt" quittiert
      c.luefter = false;
      break;
    case State::LUEFTEN_NACHHEIZEN:
      c.mode = PlantMode::LUEFTEN; c.tSoll = cfg_.luftTempC; c.hSoll = 0; c.luefter = true;
      break;
    default: break;   // AUS: alles aus, Lüfter bleibt aus (Offen 7: per Bus unterdrückbar?)
  }
  c.wasserQuit = wasserQuit_;
  c.licht = lichtSoll_; c.lichtNr = lichtNr_;
  if (c.mode != PlantMode::AUS) { uint32_t m = (remainingSec(now, endMs_) + 59) / 60; c.dauerMin = (uint16_t)(m > 0xFFFF ? 0xFFFF : m); }   // Totmannfunktion: die LE beendet nach der Restzeit selbst
  // Dauer in der LE läuft mit; weicht die Restzeit des Controllers (z. B. 'ctl rest') um mehr als 1 min ab, Befehl neu senden
  bool drift = haveSent_ && c.mode != PlantMode::AUS && lastCmd_.mode != PlantMode::AUS &&
               abs((int)lastCmd_.dauerMin - (int)((now - lastCmdMs_) / 60000u) - (int)c.dauerMin) > 1;
  // Senden bei Änderung und nach Wiederkehr des Busses (Bus-Ausfall selbst: kein Eingriff, nur nachführen)
  if (!haveSent_ || c != lastCmd_ || c.lichtNr != lastCmd_.lichtNr || drift || (ps.valid && !lastValid_)) {
    plant_.command(c);
    lastCmd_ = c; lastCmdMs_ = now; haveSent_ = true;
  }
  lastValid_ = ps.valid;
}

void SaunaController::publish(const PlantStatus& ps, uint32_t now) {
  SaunaSnapshot s;
  s.state = state_;
  s.program = program_;
  s.tIst = ps.tIst; s.hIst = ps.hIst;
  s.tSoll = (state_ == State::AUFHEIZEN || state_ == State::BETRIEBSBEREIT) ? tSoll_ : 0;
  s.hSoll = (state_ == State::AUFHEIZEN || state_ == State::BETRIEBSBEREIT) ? hSoll_ : 0;
  s.tStart = tStart_; s.hStart = hStart_;
  s.feuchteAktiv = (state_ == State::AUFHEIZEN || state_ == State::BETRIEBSBEREIT) && humidWanted();   // auch bei Wasser leer: das Programm bleibt Feucht, die Anzeige meldet "Wasser leer"
  if (state_ == State::AUFHEIZEN) estimateEta(ps, now, s);
  if (state_ != State::AUS) { s.restSek = remainingSec(now, endMs_); s.gesamtSek = totalMs_ / 1000; }
  s.modellAktiv = modellAktiv_;
  s.ungeluefet = ungeluefet_;
  s.letzterGang = letzterGang_;
  s.fehler = (ps.valid ? 0 : ERR_BUS) | (wasserWarn_ ? ERR_WASSER : 0);
  s.tuerSensor = sensors_.doorPresent();
  s.tuerBekannt = s.tuerSensor && sensors_.doorKnown();
  s.tuerOffen = s.tuerBekannt && sensors_.doorOpen();
  s.ofen = ps.ofen; s.verdampfer = ps.verdampfer; s.luefter = ps.luefter;
  s.licht = HAS_LIGHT && (lichtOffen_ ? lichtSoll_ : ps.licht);
  s.sync = ps.valid ? ps.sync : SyncState::OK;
  s.heiztOfen = ps.valid && ps.heiztOfen; s.heiztVerdampfer = ps.valid && ps.heiztVerdampfer;
  s.zeitAn = zs_.an; s.zeitProg = zs_.prog; s.zeitMin = zs_.min; s.zeitStartMin = zsStartMin_; s.zeitAuto = zsAuto_; s.zeitErg = zsErg_; s.leerlaufAus = leerlaufAus_;
  s.seq = snap_.seq;
  if (!same(s, snap_)) { s.seq = snap_.seq + 1; snap_ = s; }
}

}  // namespace sauna

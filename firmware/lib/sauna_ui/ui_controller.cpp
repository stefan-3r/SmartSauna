#include "ui_controller.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "lang_gen.h"
#include "sum_limit.h"

namespace sauna {

static void copy(char* d, size_t n, const char* s) { snprintf(d, n, "%s", s); }

static bool running(State s) { return s == State::AUFHEIZEN || s == State::BETRIEBSBEREIT; }

void UiController::setConnectivity(bool wlan, bool mqttEnabled, bool mqttConnected) {
  wlan_ = wlan; mqttEnabled_ = mqttEnabled; mqttConnected_ = mqttConnected;
}

void UiController::wake(uint32_t now) { lastTouch_ = now; bl_ = Bl::AWAKE; }

void UiController::setSnapshot(const SaunaSnapshot& s, uint32_t now) {
  now_ = now;
  bool first = !haveSnap_;
  snap_ = s; haveSnap_ = true;
  if (!first) {
    // Zustandswechsel (auch von außen, z. B. MQTT) und neue Fehler wecken das Display (Störung/Warnung weckt von selbst)
    if (s.state != prevState_ || (s.fehler & ~prevFehler_)) wake(now);
  }
  if (!first && s.state != prevState_ && pinZweck_ == PinZweck::BEFEHL) pinSchliessen();   // der wartende Befehl passt nicht mehr
  prevState_ = s.state; prevFehler_ = s.fehler;
  // Menüs, die zum Zustand nicht mehr passen, verlassen (z. B. Betrieb-Liste nach Ablauf des Programms)
  if (ctx_ == EditCtx::BETRIEB && (m_.screen == UiScreen::WERT_LISTE || m_.screen == UiScreen::WERT_DIALOG) && !running(s.state)) { depth_ = 0; m_.screen = UiScreen::HOME; }
  rebuild();
}

void UiController::melde(const char* text, MsgArt art, uint32_t ms) {
  copy(m_.message, sizeof m_.message, text); m_.messageArt = art; msgUntil_ = now_ + ms;
}

void UiController::onCmdResult(CmdType c, CmdResult r, uint32_t now) {
  const char* t = nullptr;
  MsgArt art = r == CmdResult::BUS_AUSGEFALLEN ? MsgArt::STOERUNG : MsgArt::WARNUNG;
  if (c == CmdType::WASSER_GEFUELLT && r == CmdResult::FALSCHER_ZUSTAND) { t = TR_MSG_NO_WATER_WARNING; art = MsgArt::INFO; }
  else switch (r) {
    case CmdResult::TUER_OFFEN: t = TR_MSG_DOOR_OPEN; break;
    case CmdResult::TUER_UNBEKANNT: t = TR_MSG_DOOR_UNKNOWN; break;
    case CmdResult::WASSER_LEER: t = TR_MSG_REFILL_STEAMER; break;
    case CmdResult::BUS_AUSGEFALLEN: t = TR_MSG_NO_POWER_UNIT; break;
    case CmdResult::WERT_UNZULAESSIG: t = TR_MSG_VALUE_INVALID; break;
    default: break;
  }
  now_ = now;
  if (t) melde(t, art, 5000);
}

UiController::Spec UiController::spec(EditTarget t) const {
  switch (t) {
    case EditTarget::TEMP: return {cfg_.tMin, cfg_.tMax, 1};
    case EditTarget::FEUCHTE: return {cfg_.hMin, cfg_.hMax, 1};
    case EditTarget::LAUFZEIT: return {10, (float)cfg_.restMaxMin, 10};   // Soll-Dauer: Raster 10 min wie am Griffin
    case EditTarget::RESTZEIT: return {5, (float)cfg_.restMaxMin, 5};
    case EditTarget::WARTETIMER: return {5, 240, 5};
    case EditTarget::LUEFTDAUER: return {5, 120, 5};
    case EditTarget::NACHHEIZ_T: return {cfg_.tMin, 60, 1};
    case EditTarget::SLEEP_AFTER: return {30, 600, 30};
    case EditTarget::BRIGHT_NORMAL: return {10, 100, 10};
    case EditTarget::BRIGHT_DIM: return {5, 50, 5};
    case EditTarget::LICHT_NACH: return {0, 60, 5};   // darunter noch "aus" (-1)
  }
  return {0, 0, 1};
}

float UiController::get(EditCtx c, EditTarget t) const {
  switch (c) {
    case EditCtx::HEISS: return t == EditTarget::TEMP ? cfg_.heiss.tSoll : (float)cfg_.heiss.minuten;
    case EditCtx::FEUCHT: return t == EditTarget::TEMP ? cfg_.feucht.tSoll : t == EditTarget::FEUCHTE ? cfg_.feucht.hSoll : (float)cfg_.feucht.minuten;
    case EditCtx::FREI: return t == EditTarget::TEMP ? free_.tSoll : t == EditTarget::FEUCHTE ? free_.hSoll : (float)free_.minuten;
    case EditCtx::BETRIEB:
      if (t == EditTarget::TEMP) return snap_.tSoll;
      if (t == EditTarget::FEUCHTE) return snap_.hSoll;
      return (float)((snap_.restSek + 59) / 60);   // aktuelle Restzeit, nicht die Gesamtlaufzeit
    case EditCtx::SYSTEM:
      switch (t) {
        case EditTarget::WARTETIMER: return (float)cfg_.wartetimerMin;
        case EditTarget::LUEFTDAUER: return (float)cfg_.luftdauerMin;
        case EditTarget::NACHHEIZ_T: return cfg_.luftTempC;
        case EditTarget::SLEEP_AFTER: return ui_.sleepAfterSec;
        case EditTarget::BRIGHT_NORMAL: return ui_.brightNormal;
        case EditTarget::LICHT_NACH: return (float)cfg_.lichtNachMin;
        default: return ui_.brightDim;
      }
  }
  return 0;
}

void UiController::fmtValue(EditTarget t, float v, char* b, size_t n) const {
  switch (t) {
    case EditTarget::TEMP: case EditTarget::NACHHEIZ_T: snprintf(b, n, "%d °C", (int)v); break;
    case EditTarget::FEUCHTE: if (v <= 0) snprintf(b, n, "%s", TR_VALUE_OFF); else snprintf(b, n, "%d %%", (int)v); break;
    case EditTarget::BRIGHT_NORMAL: case EditTarget::BRIGHT_DIM: snprintf(b, n, "%d %%", (int)v); break;
    case EditTarget::LICHT_NACH: if (v < 0) snprintf(b, n, "%s", TR_VALUE_OFF); else snprintf(b, n, "%d min", (int)v); break;
    case EditTarget::SLEEP_AFTER: snprintf(b, n, "%d s", (int)v); break;
    default: snprintf(b, n, "%d:%02d", (int)v / 60, (int)v % 60); break;   // Zeiten als H:MM (Minuten)
  }
}

void UiController::setItem(int i, UiId id, const char* label, const char* value, bool enabled, uint8_t level, uint8_t kind, uint8_t sel) {
  if (i >= (int)(sizeof m_.items / sizeof m_.items[0])) return;
  m_.items[i].level = level;
  m_.items[i].kind = kind;
  m_.items[i].id = id;
  m_.items[i].sel = sel;
  copy(m_.items[i].label, sizeof m_.items[i].label, label);
  copy(m_.items[i].value, sizeof m_.items[i].value, value);
  m_.items[i].enabled = enabled;
  if (i + 1 > m_.itemCount) m_.itemCount = (uint8_t)(i + 1);
}

void UiController::go(UiScreen s) {
  if (depth_ < 4) stack_[depth_++] = m_.screen;
  m_.screen = s;
}

void UiController::back() {
  m_.screen = depth_ ? stack_[--depth_] : UiScreen::HOME;
}

bool UiController::senden(const Cmd& c, const char* was, bool dannHome) {
  if (!lock_ || !lock_->aktiv()) { sink_.submit(c); return true; }
  // Fernstart: erst die Tür, dann der Code (wie im Controller gilt die Tür nur für den Fernstart)
  if (c.type == CmdType::START && src_ != Source::TOUCH && snap_.tuerSensor && (!snap_.tuerBekannt || snap_.tuerOffen)) {
    onCmdResult(c.type, snap_.tuerBekannt ? CmdResult::TUER_OFFEN : CmdResult::TUER_UNBEKANNT, now_);
    return false;
  }
  pinCmd_ = c; pinHome_ = dannHome;
  pinOeffnen(PinZweck::BEFEHL, was);
  return false;
}

void UiController::pinOeffnen(PinZweck z, const char* unterzeile) {
  pinZweck_ = z; pinSub_ = unterzeile; pinWert_ = 0; pinLen_ = 0; pinFehler_ = false;
  m_.message[0] = 0;
  go(UiScreen::PIN);
}

void UiController::pinPruefenNochGueltig() {
  if (m_.screen != UiScreen::PIN || !lock_) return;
  const bool neu = pinZweck_ == PinZweck::NEU || pinZweck_ == PinZweck::NEU_WDH;
  if (neu == lock_->aktiv()) pinSchliessen();
}

void UiController::pinTaste(int taste) {
  if (!lock_ || lock_->sperreMs(now_)) return;
  if (taste == 10) { if (pinLen_) { pinLen_--; pinWert_ /= 10; } return; }
  if (taste < 0 || taste > 9) return;
  if (pinFehler_) { pinFehler_ = false; pinSub_ = pinZweck_ == PinZweck::NEU ? TR_CODE_STEP1 : ""; }
  pinWert_ = (uint16_t)(pinWert_ * 10 + taste);
  if (++pinLen_ < 4) return;
  const uint16_t wert = pinWert_;
  pinWert_ = 0; pinLen_ = 0;
  auto meldung = [this](const char* t) { back(); melde(t, MsgArt::INFO, 4000); };
  switch (pinZweck_) {
    case PinZweck::NEU: pinErster_ = wert; pinZweck_ = PinZweck::NEU_WDH; pinSub_ = TR_CODE_STEP2; break;
    case PinZweck::NEU_WDH:
      if (wert == pinErster_) { lock_->setzen(wert); meldung(TR_MSG_LOCK_ON); }
      else { pinZweck_ = PinZweck::NEU; pinSub_ = TR_CODE_MISMATCH; pinFehler_ = true; }
      break;
    case PinZweck::AUSSCHALTEN: case PinZweck::BEFEHL:
      if (!lock_->pruefen(wert, now_)) { pinSub_ = TR_CODE_WRONG; pinFehler_ = true; break; }
      if (pinZweck_ == PinZweck::AUSSCHALTEN) { lock_->loeschen(); meldung(TR_MSG_LOCK_OFF); break; }
      back();
      if (pinHome_) { depth_ = 0; m_.screen = UiScreen::HOME; }
      sink_.submit(pinCmd_);
      break;
  }
}

void UiController::rebuild() {
  char v[16];
  m_.home = buildViewModel(snap_);
  m_.feuchtGesperrt = (snap_.fehler & ERR_WASSER) != 0;
  m_.status.bus = (snap_.fehler & ERR_BUS) != 0;
  m_.status.wasser = (snap_.fehler & ERR_WASSER) != 0;
  m_.status.wlan = wlan_;
  m_.status.mqtt = mqttConnected_;
  m_.status.mqttAktiv = mqttEnabled_;
  m_.status.sync = m_.home.sync;
  m_.status.licht = snap_.licht;
  m_.status.tuer = snap_.tuerSensor && snap_.tuerOffen && (snap_.state == State::AUS || snap_.state == State::BETRIEBSBEREIT);
  m_.empfohlen = (HAS_STEAMER && NEXT_PROGRAM_HINT && snap_.letzterGang && snap_.state == State::AUS) ? (snap_.letzterGang == 1 ? 2 : 1) : 0;
  if (m_.screen != UiScreen::INFO) m_.infoFokus = -1;
  {
    char t[8];
    formatHM(t, sizeof t, cfg_.heiss.minuten * 60);
    snprintf(m_.heissInfo, sizeof m_.heissInfo, "%d °C · %s h", (int)cfg_.heiss.tSoll, t);
    formatHM(t, sizeof t, cfg_.feucht.minuten * 60);
    snprintf(m_.feuchtInfo, sizeof m_.feuchtInfo, "%d °C · %d %% · %s h", (int)cfg_.feucht.tSoll, (int)cfg_.feucht.hSoll, t);
  }
  m_.itemCount = 0; m_.showStart = false; m_.title[0] = 0;
  if (m_.message[0] && (int32_t)(now_ - msgUntil_) >= 0) m_.message[0] = 0;
  m_.kindersicherung = lock_ && lock_->aktiv();
  m_.pinLen = 0; m_.pinFehler = false; m_.pinSperreSek = 0;

  switch (m_.screen) {
    case UiScreen::HOME: break;
    case UiScreen::PIN: {
      copy(m_.title, sizeof m_.title, pinZweck_ == PinZweck::NEU ? TR_CODE_TITLE_NEW : pinZweck_ == PinZweck::NEU_WDH ? TR_CODE_TITLE_REPEAT : TR_CODE_TITLE_ENTER);
      copy(m_.dlgLabel, sizeof m_.dlgLabel, pinSub_);
      m_.pinLen = pinLen_; m_.pinFehler = pinFehler_;
      m_.pinSperreSek = lock_ ? (uint16_t)((lock_->sperreMs(now_) + 999) / 1000) : 0;
      break;
    }
    case UiScreen::INFO: {   // nur Anzeige: Ursachen von Leiste und Störung im Klartext
      bool bus = (snap_.fehler & ERR_BUS) != 0, wasser = (snap_.fehler & ERR_WASSER) != 0;
      copy(m_.title, sizeof m_.title, TR_PAGE_INFO);
      setItem(0, UiId::NONE, TR_INFO_BUS, bus ? TR_INFO_NO_REPLY : TR_INFO_OK, false, bus ? 2 : 0);
      if (wasser) setItem(1, UiId::NONE, TR_INFO_WATER_EMPTY, TR_INFO_REFILLED_Q, true, 1);   // antippen = nachgefüllt bestätigen (Planer quittiert den Alarm an der LE und startet die Feuchte neu)
      else setItem(1, UiId::NONE, TR_INFO_WATER, TR_INFO_OK, false);
      setItem(2, UiId::NONE, TR_INFO_DOOR, !snap_.tuerSensor ? TR_INFO_NO_SENSOR : !snap_.tuerBekannt ? TR_INFO_UNKNOWN : snap_.tuerOffen ? TR_INFO_OPEN : TR_INFO_CLOSED, false, snap_.tuerSensor && !snap_.tuerBekannt ? 1 : 0);
      {
        char w[16];
        if (wlan_ && sys_.rssi < 0) snprintf(w, sizeof w, "%d dBm", (int)sys_.rssi);
        else copy(w, sizeof w, wlan_ ? TR_INFO_CONNECTED : TR_INFO_DISCONNECTED);
        setItem(3, UiId::NONE, TR_INFO_WLAN, w, false, (wlan_ && sys_.rssi < 0 && sys_.rssi < -75) ? 1 : 0);
      }
      setItem(4, UiId::NONE, TR_INFO_IP, sys_.ip[0] ? sys_.ip : "-", false);
      setItem(5, UiId::NONE, TR_INFO_MQTT, !mqttEnabled_ ? TR_VALUE_OFF : mqttConnected_ ? TR_INFO_CONNECTED : TR_INFO_DISCONNECTED, false);
      setItem(6, UiId::NONE, TR_INFO_FIRMWARE, sys_.firmware[0] ? sys_.firmware : "-", false);
      break;
    }
    case UiScreen::MENU: {   // Zahnrad: immer dieses Menü, die Zeilen bleiben an ihrer Stelle; nur "Programm" und "Lüften" passen sich dem Zustand an
      copy(m_.title, sizeof m_.title, TR_PAGE_MENU);
      bool laeuft = running(snap_.state);
      int o = 0;
      if (snap_.fehler & ERR_WASSER) setItem(o++, UiId::WATER_FILLED, TR_PAGE_WATER_REFILLED, "", true, 1);   // gelbe Zeile ganz oben, nur bei Wasserwarnung
      setItem(o++, UiId::PROGRAM, TR_PROGRAM_LABEL, laeuft ? (snap_.program == Program::HEISS ? TR_PROGRAM_DRY : snap_.program == Program::FEUCHT ? TR_PROGRAM_STEAM : TR_PROGRAM_CUSTOM) : "");
      { char z[16]; copy(z, sizeof z, TR_VALUE_OFF); if (snap_.zeitAn) snprintf(z, sizeof z, "%02d:%02d", snap_.zeitMin / 60, snap_.zeitMin % 60); setItem(o++, UiId::TIMER, TR_TIMER_LABEL, z); }
      if (HAS_FAN) setItem(o++, snap_.state == State::LUEFTEN_NACHHEIZEN ? UiId::VENT_ABORT : UiId::VENT_NOW, snap_.state == State::LUEFTEN_NACHHEIZEN ? TR_VENT_STOP : TR_VENT_NOW, "", !laeuft);
      setItem(o++, UiId::SYSTEM, TR_PAGE_SYSTEM, "");
      setItem(o++, UiId::INFO, TR_PAGE_INFO, "");
      break;
    }
    case UiScreen::ZEITSTART: {   // Zielzeit "bereit um"; der Controller rechnet mit der Heizprognose zurück und startet selbst (einmalig)
      copy(m_.title, sizeof m_.title, TR_TIMER_LABEL);
      char z[8];
      int o = 0;
      setItem(o++, UiId::NONE, TR_TIMER_ACTIVE, snap_.zeitAn ? TR_STATE_ON : TR_STATE_OFF, true, 0, 1, snap_.zeitAn);   // Schalter
#if HAS_STEAMER
      setItem(o++, UiId::PROGRAM, TR_PROGRAM_LABEL, snap_.zeitProg == 2 ? TR_PROGRAM_STEAM : TR_PROGRAM_DRY, true, 0, 3, snap_.zeitProg == 2 ? 2 : 1);   // Kacheln
#endif
      snprintf(z, sizeof z, "%02d:%02d", snap_.zeitMin / 60, snap_.zeitMin % 60); setItem(o++, UiId::READY_AT, TR_TIMER_READY_AT, z);
      if (snap_.zeitAn && snap_.zeitStartMin != 0xFFFF) { snprintf(z, sizeof z, "%02d:%02d", snap_.zeitStartMin / 60, snap_.zeitStartMin % 60); setItem(o++, UiId::NONE, TR_TIMER_START_AT, z, true, 0, 2); }
      else setItem(o++, UiId::NONE, TR_TIMER_START_AT, "--:--", true, 0, 2);
      if (snap_.zeitErg != ZE_KEIN) {
        static const char* const T[] = {"", TR_TIMER_STARTED, TR_TIMER_MISSED_BUSY, TR_TIMER_MISSED_DOOR, TR_TIMER_MISSED_WATER, TR_TIMER_MISSED_BUS, TR_TIMER_MISSED_VALUE};
        setItem(o++, UiId::NONE, TR_TIMER_LAST, T[snap_.zeitErg < 7 ? snap_.zeitErg : 6], true, snap_.zeitErg == ZE_GESTARTET ? 0 : 1, 2);
      }
      if (snap_.uhrMin == 0xFFFF && snap_.zeitAn) setItem(o++, UiId::NONE, TR_TIMER_CLOCK, TR_INFO_UNKNOWN, true, 1, 2);
      break;
    }
    case UiScreen::ZEIT_DIALOG: {
      copy(m_.title, sizeof m_.title, TR_TIMER_READY_AT);
      copy(m_.dlgLabel, sizeof m_.dlgLabel, TR_TIMER_READY_AT);
      snprintf(m_.dlgValue, sizeof m_.dlgValue, "%02d:%02d", zeitH_, zeitM_);
      break;
    }
    case UiScreen::PROGRAMM_WAHL: {   // Programmwerte einstellen (nicht starten: das geht auf der Startseite); nur "Frei starten" enthält Werte und Start
      copy(m_.title, sizeof m_.title, TR_PROGRAM_LABEL);
#if HAS_STEAMER
      snprintf(v, sizeof v, "%d °C", (int)cfg_.heiss.tSoll); setItem(0, UiId::HOT, TR_PROGRAM_DRY, v);
      snprintf(v, sizeof v, "%d °C %d %%", (int)cfg_.feucht.tSoll, (int)cfg_.feucht.hSoll); setItem(1, UiId::HUMID, TR_PROGRAM_STEAM, v);
      setItem(2, UiId::FREE, TR_PROGRAM_CUSTOM_START, "");
#else
      snprintf(v, sizeof v, "%d °C", (int)cfg_.heiss.tSoll); setItem(0, UiId::HOT, TR_PROGRAM_STANDARD, v);
      setItem(1, UiId::FREE, TR_PROGRAM_CUSTOM_START, "");
#endif
      break;
    }
    case UiScreen::WERT_LISTE: case UiScreen::WERT_DIALOG: {
      if (m_.screen == UiScreen::WERT_DIALOG) {   // Liste darunter bleibt für das Zurückkehren gültig, Dialog zeigt nur den Wert
        Spec sp = spec(target_);
        fmtValue(target_, dlg_, v, sizeof v);
        copy(m_.dlgValue, sizeof m_.dlgValue, v);
        float lo = (target_ == EditTarget::FEUCHTE && ctx_ == EditCtx::FREI) ? 0 : sp.min;
        float pos = dlg_;
        if (target_ == EditTarget::LICHT_NACH) { lo = -sp.step; if (pos < 0) pos = lo; }   // "aus" ist eine Stufe unter 0
        m_.dlgFill = sp.max > lo ? (uint8_t)((pos - lo) * 100 / (sp.max - lo)) : 0;
        { float n = sp.step > 0 ? (sp.max - lo) / sp.step + 0.5f : 0; m_.dlgSteps = n > 255 ? 255 : (uint8_t)n; }   // Schritte über den ganzen Ring (für die Kreisgeste)
        m_.dlgColor = (target_ == EditTarget::TEMP || target_ == EditTarget::NACHHEIZ_T) ? UiColor::ORANGE : target_ == EditTarget::FEUCHTE ? UiColor::BLAU : UiColor::SCHWARZ;
        const char* names[] = {TR_SETTING_TEMPERATURE, TR_SETTING_HUMIDITY, TR_SETTING_DURATION, TR_SETTING_REMAINING, TR_SETTING_VENT_AFTER, TR_SETTING_VENTING_TIME, TR_SETTING_DRYING_HEAT, TR_SETTING_DISPLAY_OFF, TR_SETTING_BRIGHTNESS, TR_SETTING_DIMMED, TR_SETTING_AUTO_LIGHT};
        copy(m_.dlgLabel, sizeof m_.dlgLabel, names[(int)target_]);
        const bool licht = target_ == EditTarget::LICHT_NACH;
        m_.dlgInfo[0][0] = m_.dlgInfo[1][0] = 0;
        if (licht && dlg_ < 0) copy(m_.dlgInfo[0], sizeof m_.dlgInfo[0], TR_LIGHT_AUTO_OFF);
        else if (licht) {
          copy(m_.dlgInfo[0], sizeof m_.dlgInfo[0], TR_LIGHT_ON_AT_START);
          if (dlg_ > 0) snprintf(m_.dlgInfo[1], sizeof m_.dlgInfo[1], TR_LIGHT_OFF_AFTER, (unsigned)dlg_);
          else copy(m_.dlgInfo[1], sizeof m_.dlgInfo[1], TR_LIGHT_OFF_AT_END);
        }
        break;
      }
      listCount_ = 0;
      const char* ttl = ctx_ == EditCtx::HEISS ? (HAS_STEAMER ? TR_PROGRAM_DRY : TR_PROGRAM_STANDARD) : ctx_ == EditCtx::FEUCHT ? TR_PROGRAM_STEAM : ctx_ == EditCtx::FREI ? TR_PROGRAM_CUSTOM_START : TR_PAGE_CURRENT_SESSION;
      copy(m_.title, sizeof m_.title, ttl);
      listTargets_[listCount_++] = EditTarget::TEMP;
      bool withH = HAS_STEAMER && (ctx_ == EditCtx::FEUCHT || ctx_ == EditCtx::FREI || (ctx_ == EditCtx::BETRIEB && snap_.hSoll > 0));
      if (withH) listTargets_[listCount_++] = EditTarget::FEUCHTE;
      listTargets_[listCount_++] = ctx_ == EditCtx::BETRIEB ? EditTarget::RESTZEIT : EditTarget::LAUFZEIT;
      const char* names[] = {TR_SETTING_TEMPERATURE, TR_SETTING_HUMIDITY, TR_SETTING_DURATION, TR_SETTING_REMAINING};
      static const UiId ids[] = {UiId::TEMP, UiId::HUMIDITY, UiId::DURATION, UiId::REMAINING};
      for (int i = 0; i < listCount_; i++) {
        fmtValue(listTargets_[i], get(ctx_, listTargets_[i]), v, sizeof v);
        setItem(i, ids[(int)listTargets_[i]], names[(int)listTargets_[i]], v);
      }
      m_.showStart = ctx_ == EditCtx::FREI;
      break;
    }
    case UiScreen::SYSTEM_LISTE: {
      copy(m_.title, sizeof m_.title, TR_PAGE_SYSTEM);
      int o = 0;
      auto wert = [&](UiId id, const char* name, EditTarget t) { fmtValue(t, get(EditCtx::SYSTEM, t), v, sizeof v); setItem(o++, id, name, v); };
      if (HAS_FAN) {
        wert(UiId::VENT_AFTER, TR_SETTING_VENT_AFTER, EditTarget::WARTETIMER);
        wert(UiId::VENT_DURATION, TR_SETTING_VENTING_TIME, EditTarget::LUEFTDAUER);
        wert(UiId::AFTERHEAT, TR_SETTING_DRYING_HEAT, EditTarget::NACHHEIZ_T);
      }
      if (HAS_LIGHT) wert(UiId::LIGHT_AFTER, TR_SETTING_AUTO_LIGHT, EditTarget::LICHT_NACH);
      wert(UiId::SLEEP_AFTER, TR_SETTING_DISPLAY_OFF, EditTarget::SLEEP_AFTER);
      setItem(o++, UiId::CLOCK_OFF, TR_SETTING_CLOCK_WHEN_OFF, ui_.uhr ? TR_STATE_ON : TR_STATE_OFF, true, 0, 1, ui_.uhr);   // Schalter
      wert(UiId::BRIGHT_NORMAL, TR_SETTING_BRIGHTNESS, EditTarget::BRIGHT_NORMAL);
      wert(UiId::BRIGHT_DIM, TR_SETTING_DIMMED, EditTarget::BRIGHT_DIM);
      const bool scharf = restartUntil_ != 0 && (int32_t)(restartUntil_ - now_) > 0;
      if (lock_) setItem(o++, UiId::CHILD_LOCK, TR_SETTING_CHILD_LOCK, lock_->aktiv() ? TR_STATE_ON : TR_STATE_OFF, true, 0, 1, lock_->aktiv());   // Schalter
      setItem(o++, UiId::RESTART, TR_SETTING_RESTART, "", true, scharf ? 1 : 0, 4);   // Taster   // zwei Tipps, damit nichts versehentlich neu startet
      break;
    }
  }
  m_.sleeping = bl_ == Bl::OFF;
  m_.uhr = m_.sleeping && ui_.uhr && tagSek_ < 86400;
  m_.uhrStd = m_.uhr ? (uint8_t)(tagSek_ / 3600) : 0;
  m_.uhrMin = m_.uhr ? (uint8_t)(tagSek_ / 60 % 60) : 0;
  m_.uhrSek = m_.uhr ? (uint8_t)(tagSek_ % 60) : 0;
  m_.backlight = bl_ == Bl::OFF ? (m_.uhr ? ui_.brightDim : 0) : bl_ == Bl::DIM ? ui_.brightDim : ui_.brightNormal;
  // Helligkeits-Dialog: der eingestellte Wert wirkt sofort (Vorschau), auch der gedimmte; Zurück ohne Fertig stellt den gespeicherten Wert wieder her
  if (bl_ != Bl::OFF && m_.screen == UiScreen::WERT_DIALOG && ctx_ == EditCtx::SYSTEM && (target_ == EditTarget::BRIGHT_NORMAL || target_ == EditTarget::BRIGHT_DIM)) m_.backlight = (uint8_t)dlg_;
}

void UiController::openDialog(EditTarget t) {
  target_ = t;
  dlg_ = get(ctx_, t);
  if (t == EditTarget::LAUFZEIT) { Spec sp = spec(t); dlg_ = fmaxf(sp.min, floorf(dlg_ / sp.step + 0.5f) * sp.step); }   // auf Raster einrasten
  go(UiScreen::WERT_DIALOG);
}

void UiController::commit() {
  Spec sp = spec(target_);
  float v = dlg_;
  switch (ctx_) {
    case EditCtx::HEISS:
      if (target_ == EditTarget::TEMP) cfg_.heiss.tSoll = v; else cfg_.heiss.minuten = (uint32_t)v;
      { sink_.applyConfig(cfg_); cfgBlockUntil_ = now_ + 1000; }
      break;
    case EditCtx::FEUCHT: {
      ProgramValues& p = cfg_.feucht;
      if (target_ == EditTarget::TEMP) p.tSoll = v; else if (target_ == EditTarget::FEUCHTE) p.hSoll = v; else p.minuten = (uint32_t)v;
      if (target_ != EditTarget::LAUFZEIT) {   // Summenregel: der ANDERE Wert wird verringert
        TempFeuchte r = applySumLimit({p.tSoll, p.hSoll}, target_ == EditTarget::TEMP ? Changed::TEMP : Changed::FEUCHTE, cfg_);
        p.tSoll = r.t; p.hSoll = r.h;
      }
      { sink_.applyConfig(cfg_); cfgBlockUntil_ = now_ + 1000; }
      break;
    }
    case EditCtx::FREI: {
      if (target_ == EditTarget::TEMP) free_.tSoll = v; else if (target_ == EditTarget::FEUCHTE) free_.hSoll = v; else free_.minuten = (uint32_t)v;
      if (target_ != EditTarget::LAUFZEIT) {
        TempFeuchte r = applySumLimit({free_.tSoll, free_.hSoll}, target_ == EditTarget::TEMP ? Changed::TEMP : Changed::FEUCHTE, cfg_);
        free_.tSoll = r.t; free_.hSoll = r.h;
      }
      break;
    }
    case EditCtx::BETRIEB:
      if (target_ == EditTarget::RESTZEIT) { sink_.submit(Cmd::restzeit((uint32_t)v, src_)); break; }
      {
        TempFeuchte r{snap_.tSoll, snap_.hSoll};
        if (target_ == EditTarget::TEMP) r.t = v; else r.h = v;
        r = applySumLimit(r, target_ == EditTarget::TEMP ? Changed::TEMP : Changed::FEUCHTE, cfg_);
        sink_.submit(Cmd::ziele(r.t, r.h, src_));
      }
      break;
    case EditCtx::SYSTEM:
      switch (target_) {
        case EditTarget::WARTETIMER: cfg_.wartetimerMin = (uint32_t)v; { sink_.applyConfig(cfg_); cfgBlockUntil_ = now_ + 1000; } break;
        case EditTarget::LUEFTDAUER: cfg_.luftdauerMin = (uint32_t)v; { sink_.applyConfig(cfg_); cfgBlockUntil_ = now_ + 1000; } break;
        case EditTarget::NACHHEIZ_T: cfg_.luftTempC = v; { sink_.applyConfig(cfg_); cfgBlockUntil_ = now_ + 1000; } break;
        case EditTarget::LICHT_NACH: cfg_.lichtNachMin = (int32_t)v; { sink_.applyConfig(cfg_); cfgBlockUntil_ = now_ + 1000; } break;
        case EditTarget::SLEEP_AFTER: ui_.sleepAfterSec = (uint16_t)v; break;
        case EditTarget::BRIGHT_NORMAL: ui_.brightNormal = (uint8_t)v; break;
        default: ui_.brightDim = (uint8_t)v; break;
      }
      break;
  }
  (void)sp;
}

void UiController::zeitDialogOeffnen() {
  zeitH_ = (uint8_t)(snap_.zeitMin / 60 % 24); zeitM_ = (uint8_t)(snap_.zeitMin % 60 / 5 * 5);   // Minuten im 5er-Raster
  go(UiScreen::ZEIT_DIALOG);
}

void UiController::zeitDialogStep(int index) {   // 0/1 Stunde +/- (Schritt 1), 2/3 Minute +/- (Schritt 5); mit Umlauf, ohne Übertrag
  const bool up = (index & 1) == 0;
  if (index >= 2) zeitM_ = (uint8_t)(up ? (zeitM_ / 5 + 1) % 12 * 5 : (zeitM_ >= 5 ? zeitM_ / 5 - 1 : 11) * 5);
  else zeitH_ = (uint8_t)(up ? (zeitH_ + 1) % 24 : (zeitH_ + 23) % 24);
}

void UiController::wasserBestaetigen() {   // ohne eigene Vorprüfung: ob es passt, entscheidet der Controller (Ablehnung kommt als Meldung)
  sink_.submit(Cmd::simple(CmdType::WASSER_GEFUELLT, src_));
  depth_ = 0; m_.screen = UiScreen::HOME;
  melde(TR_MSG_WATER_CONFIRMED, MsgArt::INFO, 4000);
}

void UiController::listItem(int idx) {
  const UiId id = idx >= 0 && idx < m_.itemCount ? m_.items[idx].id : UiId::NONE;
  if (m_.screen == UiScreen::MENU) {
    bool laeuft = running(snap_.state);
    switch (id) {
      case UiId::WATER_FILLED: wasserBestaetigen(); break;
      case UiId::PROGRAM:
        if (laeuft) { ctx_ = EditCtx::BETRIEB; go(UiScreen::WERT_LISTE); } else go(UiScreen::PROGRAMM_WAHL);
        break;
      case UiId::TIMER: go(UiScreen::ZEITSTART); break;
      case UiId::VENT_ABORT: sink_.submit(Cmd::simple(CmdType::LUEFTEN_ABBRECHEN, src_)); depth_ = 0; m_.screen = UiScreen::HOME; break;
      case UiId::VENT_NOW:   // im Betrieb gesperrt (die Web-Zeile ist trotz "grau" antippbar)
        if (!laeuft && senden(Cmd::simple(CmdType::JETZT_LUEFTEN, src_), TR_VENT_NOW, true)) { depth_ = 0; m_.screen = UiScreen::HOME; }
        break;
      case UiId::SYSTEM: ctx_ = EditCtx::SYSTEM; go(UiScreen::SYSTEM_LISTE); break;
      case UiId::INFO: ctx_ = EditCtx::SYSTEM; go(UiScreen::INFO); break;
      default: break;
    }
  } else if (m_.screen == UiScreen::ZEITSTART) {
    if (!HAS_STEAMER && idx >= 1 && idx < 10) idx++;   // ohne Programmzeile rutschen die Zeilen nach oben
    switch (idx) {
      case 0:   // scharf schalten braucht den Code, ausschalten nicht
        if (snap_.zeitAn) sink_.submit(Cmd::zeitAn(false, src_)); else senden(Cmd::zeitAn(true, src_), TR_TIMER_LABEL);
        break;
      case 10: case 11: {   // Kacheln Heiß, Feucht; Änderung an einem scharfen Zeitstart braucht den Code
        const Cmd c = Cmd::zeitProg(idx == 10 ? Program::HEISS : Program::FEUCHT, src_);
        if (snap_.zeitAn && (idx == 11) != (snap_.zeitProg == 2)) senden(c, TR_TIMER_LABEL); else sink_.submit(c);
        break;
      }
      case 2: zeitDialogOeffnen(); break;
    }
  } else if (m_.screen == UiScreen::PROGRAMM_WAHL) {
    if (!HAS_STEAMER && idx == 1) idx = 2;   // ohne Feucht: Zeile 1 ist "Frei starten"
    switch (idx) {
      case 0: ctx_ = EditCtx::HEISS; go(UiScreen::WERT_LISTE); break;
      case 1: ctx_ = EditCtx::FEUCHT; go(UiScreen::WERT_LISTE); break;
      case 2: ctx_ = EditCtx::FREI; go(UiScreen::WERT_LISTE); break;
    }
  } else if (m_.screen == UiScreen::INFO) {
    if (idx == 1) wasserBestaetigen();   // Zeile "Wasser leer / aufgefüllt?" (nur bei Warnung antippbar)
  } else if (m_.screen == UiScreen::WERT_LISTE) {
    if (idx >= 0 && idx < listCount_) openDialog(listTargets_[idx]);
  } else if (m_.screen == UiScreen::SYSTEM_LISTE) {
    auto dialog = [this](EditTarget t) { ctx_ = EditCtx::SYSTEM; openDialog(t); };
    switch (id) {
      case UiId::VENT_AFTER: dialog(EditTarget::WARTETIMER); break;
      case UiId::VENT_DURATION: dialog(EditTarget::LUEFTDAUER); break;
      case UiId::AFTERHEAT: dialog(EditTarget::NACHHEIZ_T); break;
      case UiId::LIGHT_AFTER: dialog(EditTarget::LICHT_NACH); break;
      case UiId::SLEEP_AFTER: dialog(EditTarget::SLEEP_AFTER); break;
      case UiId::BRIGHT_NORMAL: dialog(EditTarget::BRIGHT_NORMAL); break;
      case UiId::BRIGHT_DIM: dialog(EditTarget::BRIGHT_DIM); break;
      case UiId::CLOCK_OFF: ui_.uhr = ui_.uhr ? 0 : 1; break;
      case UiId::CHILD_LOCK: if (lock_) pinOeffnen(lock_->aktiv() ? PinZweck::AUSSCHALTEN : PinZweck::NEU, lock_->aktiv() ? TR_CODE_DISABLE_LOCK : TR_CODE_STEP1); break;
      case UiId::RESTART:
        if (restartUntil_ != 0 && (int32_t)(restartUntil_ - now_) > 0) { restartUntil_ = 0; sink_.restartDevice(); }
        else restartUntil_ = now_ + 4000;
        break;
      default: break;
    }
  }
}

void UiController::home(UiEventType t, int index, uint32_t now) {
  State st = snap_.state;
  bool idle = st == State::AUS || st == State::WARTET_AUF_LUEFTUNG;
  switch (t) {
    case UiEventType::HOME_HEISS: if (idle) senden(Cmd::start(Program::HEISS, src_), TR_SETTING_CHILD_LOCK); break;
    case UiEventType::HOME_FEUCHT:
      if (!idle) break;
      if (m_.feuchtGesperrt) { melde(TR_MSG_REFILL_STEAMER, MsgArt::WARNUNG, 5000); break; }
      senden(Cmd::start(Program::FEUCHT, src_), TR_SETTING_CHILD_LOCK);
      break;
    case UiEventType::HOME_AUS: if (running(st)) sink_.submit(Cmd::simple(CmdType::AUS, src_)); break;   // ohne Bestätigung
    case UiEventType::HOME_LUEFTEN: if (st == State::WARTET_AUF_LUEFTUNG) senden(Cmd::simple(CmdType::JETZT_LUEFTEN, src_), TR_VENT_NOW); break;
    case UiEventType::HOME_SKIP: if (st == State::WARTET_AUF_LUEFTUNG) sink_.submit(Cmd::simple(CmdType::UEBERSPRINGEN, src_)); break;
    case UiEventType::HOME_ABBRECHEN: if (st == State::LUEFTEN_NACHHEIZEN) sink_.submit(Cmd::simple(CmdType::LUEFTEN_ABBRECHEN, src_)); break;
    case UiEventType::SOLL: {   // Tipp auf Soll: direkt zum Dialog dieses Werts, Zurück und Fertig führen wieder hierher
      if (st == State::LUEFTEN_NACHHEIZEN && index == 2) {   // Lüften-Ansicht: Restzeit führt zur Lüftdauer (System-Einstellung)
        depth_ = 0; ctx_ = EditCtx::SYSTEM; openDialog(EditTarget::LUEFTDAUER);
        break;
      }
      if (!running(st)) break;
      EditTarget tg = index == 0 ? EditTarget::TEMP : index == 1 ? EditTarget::FEUCHTE : EditTarget::RESTZEIT;
      if (tg == EditTarget::FEUCHTE && snap_.hSoll <= 0) break;
      depth_ = 0; ctx_ = EditCtx::BETRIEB;
      openDialog(tg);
      break;
    }
    default: break;
  }
}

void UiController::onEvent(const UiEvent& e, uint32_t now) {
  now_ = now;
  if (e.type == UiEventType::SHOW) return;   // nur Ausgabe, kein Eingriff
  const bool gesperrt = tastenGesperrt();
  if (bl_ == Bl::OFF) wakeGuardUntil_ = now + 800;   // weckende Berührung löst keine Taste aus, ein zweiter Tipp, weil das Display noch nicht leuchtet, auch nicht
  wake(now);
  if (gesperrt) { rebuild(); return; }
  if (m_.screen == UiScreen::PIN) {   // Code-Eingabe: nur Ziffern und Abbrechen
    if (e.type == UiEventType::PIN) pinTaste(e.index); else if (e.type == UiEventType::BACK) back();
    rebuild(); return;
  }
  switch (e.type) {
    case UiEventType::TOUCH: break;
    case UiEventType::BACK: back(); break;
    case UiEventType::GEAR:   // von jeder Seite zum Menü (Zurück führt auf die Startseite); im Wert-Dialog gilt das Zahnrad nicht
      if (m_.screen != UiScreen::MENU && m_.screen != UiScreen::WERT_DIALOG && m_.screen != UiScreen::ZEIT_DIALOG) { depth_ = 0; stack_[depth_++] = UiScreen::HOME; m_.screen = UiScreen::MENU; }
      break;
    case UiEventType::STATUS:
      if (m_.screen == UiScreen::HOME && e.index == 6) {   // Zeitstart-Chip der Leiste: direkt in die Zeitsteuerung (Zurück führt auf die Startseite)
        depth_ = 0; go(UiScreen::ZEITSTART);
      } else if (m_.screen == UiScreen::HOME && e.index == 8) {   // Schloss: direkt zur Systemseite mit der Kindersicherung
        depth_ = 0; ctx_ = EditCtx::SYSTEM; go(UiScreen::SYSTEM_LISTE);
      } else if (m_.screen == UiScreen::HOME) {   // von der Startseite; Zurück führt dorthin
        depth_ = 0; ctx_ = EditCtx::SYSTEM; go(UiScreen::INFO);
        m_.infoFokus = (e.index >= 0 && e.index < 8) ? (int8_t)e.index : -1;
      }
      break;
    case UiEventType::ITEM: listItem(e.index); break;
    case UiEventType::LICHT: if (HAS_LIGHT) sink_.submit(Cmd::licht(!snap_.licht, src_)); break;   // ohne Code: Licht ist harmlos
    case UiEventType::PLUS: case UiEventType::MINUS:
      if (m_.screen == UiScreen::WERT_DIALOG) {
        Spec sp = spec(target_);
        float lo = sp.min;
        const bool licht = target_ == EditTarget::LICHT_NACH;
        const bool allowOff = licht || (target_ == EditTarget::FEUCHTE && ctx_ == EditCtx::FREI);   // Feuchte "aus" = nur Ofen
        const float aus = licht ? -1 : 0;
        float d = e.type == UiEventType::PLUS ? sp.step : -sp.step;
        float v = dlg_ + d;
        if (allowOff) { if (dlg_ <= aus && d > 0) v = lo; else if (v < lo) v = aus; }
        if (!allowOff && v < lo) v = lo;
        if (v > sp.max) v = sp.max;
        dlg_ = v;
      }
      break;
    case UiEventType::ZEIT:
      if (m_.screen == UiScreen::ZEIT_DIALOG && e.index >= 0 && e.index < 4) zeitDialogStep(e.index);
      break;
    case UiEventType::FERTIG:
      if (m_.screen == UiScreen::WERT_DIALOG) { commit(); back(); }
      else if (m_.screen == UiScreen::ZEIT_DIALOG) {
        const uint32_t min = (uint32_t)zeitH_ * 60 + zeitM_;
        back();
        if (snap_.zeitAn && min != snap_.zeitMin) senden(Cmd::zeitUhr(min, src_), TR_TIMER_LABEL); else sink_.submit(Cmd::zeitUhr(min, src_));
      }
      break;
    case UiEventType::START:
      if (m_.screen == UiScreen::WERT_LISTE && ctx_ == EditCtx::FREI) {
        if (free_.hSoll > 0 && m_.feuchtGesperrt) { melde(TR_MSG_REFILL_STEAMER, MsgArt::WARNUNG, 5000); break; }
        if (senden(Cmd::startFrei(free_.tSoll, free_.hSoll, free_.minuten, src_), TR_PROGRAM_CUSTOM_START, true)) { depth_ = 0; m_.screen = UiScreen::HOME; }
      }
      break;
    default:
      if (m_.screen == UiScreen::HOME) home(e.type, e.index, now);
      else if (e.type == UiEventType::GEAR) {}   // im Menü ohne Wirkung
      break;
  }
  rebuild();
}

void UiController::updateSleep(uint32_t now) {
  uint32_t idle = now - lastTouch_;
  State st = snap_.state;
  bool laufend = running(st) || st == State::LUEFTEN_NACHHEIZEN || st == State::WARTET_AUF_LUEFTUNG;
  if (laufend) {
    bl_ = !neverSleep_ && idle > ui_.dimAfterSec * 1000u ? Bl::DIM : Bl::AWAKE;   // laufend nur dimmen, nie abschalten
  } else {
    if (!neverSleep_ && bl_ != Bl::OFF && idle > ui_.sleepAfterSec * 1000u) { bl_ = Bl::OFF; depth_ = 0; m_.screen = UiScreen::HOME; }
    if (bl_ == Bl::DIM) bl_ = Bl::AWAKE;
  }
}

void UiController::tick(uint32_t now) {
  now_ = now;
  if (wakeGuardUntil_ && (int32_t)(now - wakeGuardUntil_) >= 0) wakeGuardUntil_ = 0;
  if (haveSnap_) updateSleep(now);
  if (lock_) lock_->tick(now);
  if (m_.screen == UiScreen::PIN && now - lastTouch_ > 30000) pinSchliessen();
  pinPruefenNochGueltig();
  rebuild();
}

}  // namespace sauna

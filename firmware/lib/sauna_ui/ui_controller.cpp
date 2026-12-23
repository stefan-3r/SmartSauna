#include "ui_controller.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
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
  prevState_ = s.state; prevFehler_ = s.fehler;
  // Menüs, die zum Zustand nicht mehr passen, verlassen (z. B. Betrieb-Liste nach Ablauf des Programms)
  if (ctx_ == EditCtx::BETRIEB && (m_.screen == UiScreen::WERT_LISTE || m_.screen == UiScreen::WERT_DIALOG) && !running(s.state)) { depth_ = 0; m_.screen = UiScreen::HOME; }
  rebuild();
}

void UiController::onCmdResult(CmdType c, CmdResult r, uint32_t now) {
  const char* t = nullptr;
  if (c == CmdType::WASSER_GEFUELLT && r == CmdResult::FALSCHER_ZUSTAND) t = "Keine Wasserwarnung";
  else switch (r) {
    case CmdResult::TUER_OFFEN: t = "Tür nicht geschlossen"; break;
    case CmdResult::TUER_UNBEKANNT: t = "Türsensor ohne Meldung"; break;
    case CmdResult::WASSER_LEER: t = "Verdampfer nachfüllen"; break;
    case CmdResult::BUS_AUSGEFALLEN: t = "Keine Verbindung zur Leistungseinheit"; break;
    case CmdResult::WERT_UNZULAESSIG: t = "Wert nicht zulässig"; break;
    default: break;
  }
  if (t) { copy(m_.message, sizeof m_.message, t); msgUntil_ = now + 5000; }
  now_ = now;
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
        default: return ui_.brightDim;
      }
  }
  return 0;
}

void UiController::fmtValue(EditTarget t, float v, char* b, size_t n) const {
  switch (t) {
    case EditTarget::TEMP: case EditTarget::NACHHEIZ_T: snprintf(b, n, "%d °C", (int)v); break;
    case EditTarget::FEUCHTE: if (v <= 0) snprintf(b, n, "aus"); else snprintf(b, n, "%d %%", (int)v); break;
    case EditTarget::BRIGHT_NORMAL: case EditTarget::BRIGHT_DIM: snprintf(b, n, "%d %%", (int)v); break;
    case EditTarget::SLEEP_AFTER: snprintf(b, n, "%d s", (int)v); break;
    default: snprintf(b, n, "%d:%02d", (int)v / 60, (int)v % 60); break;   // Zeiten als H:MM (Minuten)
  }
}

void UiController::setItem(int i, const char* label, const char* value, bool enabled, uint8_t level, uint8_t kind) {
  if (i >= 8) return;
  m_.items[i].level = level;
  m_.items[i].kind = kind;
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

  switch (m_.screen) {
    case UiScreen::HOME: break;
    case UiScreen::INFO: {   // nur Anzeige: Ursachen von Leiste und Störung im Klartext
      bool bus = (snap_.fehler & ERR_BUS) != 0, wasser = (snap_.fehler & ERR_WASSER) != 0;
      copy(m_.title, sizeof m_.title, "Info");
      setItem(0, "Bus", bus ? "keine Antwort" : "ok", false, bus ? 2 : 0);
      if (wasser) setItem(1, "Wasser leer", "aufgefüllt?", true, 1);   // antippen = nachgefüllt bestätigen (Planer quittiert den Alarm an der LE und startet die Feuchte neu)
      else setItem(1, "Wasser", "ok", false);
      setItem(2, "Tür", !snap_.tuerSensor ? "kein Sensor" : !snap_.tuerBekannt ? "unbekannt" : snap_.tuerOffen ? "offen" : "zu", false, snap_.tuerSensor && !snap_.tuerBekannt ? 1 : 0);
      {
        char w[16];
        if (wlan_ && sys_.rssi < 0) snprintf(w, sizeof w, "%d dBm", (int)sys_.rssi);
        else copy(w, sizeof w, wlan_ ? "verbunden" : "getrennt");
        setItem(3, "WLAN", w, false, (wlan_ && sys_.rssi < 0 && sys_.rssi < -75) ? 1 : 0);
      }
      setItem(4, "IP-Adresse", sys_.ip[0] ? sys_.ip : "-", false);
      setItem(5, "MQTT", !mqttEnabled_ ? "aus" : mqttConnected_ ? "verbunden" : "getrennt", false);
      setItem(6, "Firmware", sys_.firmware[0] ? sys_.firmware : "-", false);
      break;
    }
    case UiScreen::MENU: {   // Zahnrad: immer dieses Menü, die Zeilen bleiben an ihrer Stelle; nur "Programm" und "Lüften" passen sich dem Zustand an
      copy(m_.title, sizeof m_.title, "Menü");
      bool laeuft = running(snap_.state);
      int o = 0;
      if (snap_.fehler & ERR_WASSER) setItem(o++, "Wasser aufgefüllt", "", true, 1);   // gelbe Zeile ganz oben, nur bei Wasserwarnung
      setItem(o++, "Programm", laeuft ? (snap_.program == Program::HEISS ? "Heiß" : snap_.program == Program::FEUCHT ? "Feucht" : "Frei") : "");
      { char z[8] = "aus"; if (snap_.zeitAn) snprintf(z, sizeof z, "%02d:%02d", snap_.zeitMin / 60, snap_.zeitMin % 60); setItem(o++, "Zeitstart", z); }
      setItem(o++, snap_.state == State::LUEFTEN_NACHHEIZEN ? "Lüften abbrechen" : "Jetzt lüften", "", !laeuft);
      setItem(o++, "System", "");
      setItem(o++, "Info", "");
      break;
    }
    case UiScreen::ZEITSTART: {   // Zielzeit "bereit um"; der Controller rechnet mit der Heizprognose zurück und startet selbst (einmalig)
      copy(m_.title, sizeof m_.title, "Zeitstart");
      char z[8];
      int o = 0;
      setItem(o++, "Aktiv", snap_.zeitAn ? "Ein" : "Aus", true, 0, 1);   // Schalter
#if HAS_STEAMER
      setItem(o++, "Programm", snap_.zeitProg == 2 ? "Feucht" : "Heiß", true, 0, 3);   // Kacheln
#endif
      snprintf(z, sizeof z, "%02d:%02d", snap_.zeitMin / 60, snap_.zeitMin % 60); setItem(o++, "Fertig um", z);
      if (snap_.zeitAn && snap_.zeitStartMin != 0xFFFF) { snprintf(z, sizeof z, "%02d:%02d", snap_.zeitStartMin / 60, snap_.zeitStartMin % 60); setItem(o++, "Start ca.", z, true, 0, 2); }
      else setItem(o++, "Start ca.", "--:--", true, 0, 2);
      if (snap_.zeitErg != ZE_KEIN) {
        static const char* const T[] = {"", "gestartet", "verf.: Zustand", "verf.: Tür", "verf.: Wasser", "verf.: Bus", "verf.: Wert"};
        setItem(o++, "Zuletzt", T[snap_.zeitErg < 7 ? snap_.zeitErg : 6], true, snap_.zeitErg == ZE_GESTARTET ? 0 : 1, 2);
      }
      if (snap_.uhrMin == 0xFFFF && snap_.zeitAn) setItem(o++, "Uhrzeit", "unbekannt", true, 1, 2);
      break;
    }
    case UiScreen::ZEIT_DIALOG: {
      copy(m_.title, sizeof m_.title, "Fertig um");
      copy(m_.dlgLabel, sizeof m_.dlgLabel, "Fertig um");
      snprintf(m_.dlgValue, sizeof m_.dlgValue, "%02d:%02d", zeitH_, zeitM_);
      break;
    }
    case UiScreen::PROGRAMM_WAHL: {   // Programmwerte einstellen (nicht starten: das geht auf der Startseite); nur "Frei starten" enthält Werte und Start
      copy(m_.title, sizeof m_.title, "Programm");
#if HAS_STEAMER
      snprintf(v, sizeof v, "%d °C", (int)cfg_.heiss.tSoll); setItem(0, "Heiß", v);
      snprintf(v, sizeof v, "%d °C %d %%", (int)cfg_.feucht.tSoll, (int)cfg_.feucht.hSoll); setItem(1, "Feucht", v);
      setItem(2, "Frei starten", "");
#else
      snprintf(v, sizeof v, "%d °C", (int)cfg_.heiss.tSoll); setItem(0, "Standard", v);
      setItem(1, "Frei starten", "");
#endif
      break;
    }
    case UiScreen::WERT_LISTE: case UiScreen::WERT_DIALOG: {
      if (m_.screen == UiScreen::WERT_DIALOG) {   // Liste darunter bleibt für das Zurückkehren gültig, Dialog zeigt nur den Wert
        Spec sp = spec(target_);
        fmtValue(target_, dlg_, v, sizeof v);
        copy(m_.dlgValue, sizeof m_.dlgValue, v);
        float lo = (target_ == EditTarget::FEUCHTE && ctx_ == EditCtx::FREI) ? 0 : sp.min;
        m_.dlgFill = sp.max > lo ? (uint8_t)((dlg_ - lo) * 100 / (sp.max - lo)) : 0;
        { float n = sp.step > 0 ? (sp.max - lo) / sp.step + 0.5f : 0; m_.dlgSteps = n > 255 ? 255 : (uint8_t)n; }   // Schritte über den ganzen Ring (für die Kreisgeste)
        m_.dlgColor = (target_ == EditTarget::TEMP || target_ == EditTarget::NACHHEIZ_T) ? UiColor::ORANGE : target_ == EditTarget::FEUCHTE ? UiColor::BLAU : UiColor::SCHWARZ;
        const char* names[] = {"Temperatur", "Feuchte", "Laufzeit", "Restzeit", "Lüften nach", "Lüftdauer", "Nachheizen", "Display aus", "Hell normal", "Hell gedimmt"};
        copy(m_.dlgLabel, sizeof m_.dlgLabel, names[(int)target_]);
        break;
      }
      listCount_ = 0;
      const char* ttl = ctx_ == EditCtx::HEISS ? (HAS_STEAMER ? "Heiß" : "Standard") : ctx_ == EditCtx::FEUCHT ? "Feucht" : ctx_ == EditCtx::FREI ? "Frei starten" : "Aktueller Gang";
      copy(m_.title, sizeof m_.title, ttl);
      listTargets_[listCount_++] = EditTarget::TEMP;
      bool withH = HAS_STEAMER && (ctx_ == EditCtx::FEUCHT || ctx_ == EditCtx::FREI || (ctx_ == EditCtx::BETRIEB && snap_.hSoll > 0));
      if (withH) listTargets_[listCount_++] = EditTarget::FEUCHTE;
      listTargets_[listCount_++] = ctx_ == EditCtx::BETRIEB ? EditTarget::RESTZEIT : EditTarget::LAUFZEIT;
      const char* names[] = {"Temperatur", "Feuchte", "Laufzeit", "Restzeit"};
      for (int i = 0; i < listCount_; i++) {
        fmtValue(listTargets_[i], get(ctx_, listTargets_[i]), v, sizeof v);
        setItem(i, names[(int)listTargets_[i]], v);
      }
      m_.showStart = ctx_ == EditCtx::FREI;
      break;
    }
    case UiScreen::SYSTEM_LISTE: {
      copy(m_.title, sizeof m_.title, "System");
      static const EditTarget sys[] = {EditTarget::WARTETIMER, EditTarget::LUEFTDAUER, EditTarget::NACHHEIZ_T, EditTarget::SLEEP_AFTER, EditTarget::BRIGHT_NORMAL, EditTarget::BRIGHT_DIM};
      static const char* nm[] = {"Lüften nach", "Lüftdauer", "Nachheizen", "Display aus", "Hell normal", "Hell gedimmt"};
      for (int i = 0; i < 6; i++) { fmtValue(sys[i], get(EditCtx::SYSTEM, sys[i]), v, sizeof v); setItem(i, nm[i], v); }
      const bool scharf = restartUntil_ != 0 && (int32_t)(restartUntil_ - now_) > 0;
      setItem(6, "Neustart", scharf ? "nochmal tippen" : "", true, scharf ? 1 : 0, 4);   // Taster   // zwei Tipps, damit nichts versehentlich neu startet
      break;
    }
  }
  m_.sleeping = bl_ == Bl::OFF;
  m_.backlight = bl_ == Bl::OFF ? 0 : bl_ == Bl::DIM ? ui_.brightDim : ui_.brightNormal;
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
  copy(m_.message, sizeof m_.message, "Wasser bestätigt"); msgUntil_ = now_ + 4000;
}

void UiController::listItem(int idx) {
  if (m_.screen == UiScreen::MENU) {
    bool wasser = (snap_.fehler & ERR_WASSER) != 0;
    if (wasser && idx == 0) { wasserBestaetigen(); return; }
    bool laeuft = running(snap_.state);
    switch (idx - (wasser ? 1 : 0)) {
      case 0:
        if (laeuft) { ctx_ = EditCtx::BETRIEB; go(UiScreen::WERT_LISTE); } else go(UiScreen::PROGRAMM_WAHL);
        break;
      case 1: go(UiScreen::ZEITSTART); break;
      case 2:   // Lüften: im Betrieb gesperrt (die Web-Zeile ist trotz "grau" antippbar)
        if (snap_.state == State::LUEFTEN_NACHHEIZEN) { sink_.submit(Cmd::simple(CmdType::LUEFTEN_ABBRECHEN, src_)); depth_ = 0; m_.screen = UiScreen::HOME; }
        else if (!laeuft) { sink_.submit(Cmd::simple(CmdType::JETZT_LUEFTEN, src_)); depth_ = 0; m_.screen = UiScreen::HOME; }
        break;
      case 3: ctx_ = EditCtx::SYSTEM; go(UiScreen::SYSTEM_LISTE); break;
      case 4: ctx_ = EditCtx::SYSTEM; go(UiScreen::INFO); break;
    }
  } else if (m_.screen == UiScreen::ZEITSTART) {
    if (!HAS_STEAMER && idx >= 1 && idx < 10) idx++;   // ohne Programmzeile rutschen die Zeilen nach oben
    switch (idx) {
      case 0: sink_.submit(Cmd::zeitAn(!snap_.zeitAn, src_)); break;
      case 10: sink_.submit(Cmd::zeitProg(Program::HEISS, src_)); break;    // Kachel Heiß
      case 11: sink_.submit(Cmd::zeitProg(Program::FEUCHT, src_)); break;   // Kachel Feucht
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
    static const EditTarget sys[] = {EditTarget::WARTETIMER, EditTarget::LUEFTDAUER, EditTarget::NACHHEIZ_T, EditTarget::SLEEP_AFTER, EditTarget::BRIGHT_NORMAL, EditTarget::BRIGHT_DIM};
    if (idx >= 0 && idx < 6) { ctx_ = EditCtx::SYSTEM; openDialog(sys[idx]); }
    else if (idx == 6) {
      if (restartUntil_ != 0 && (int32_t)(restartUntil_ - now_) > 0) { restartUntil_ = 0; sink_.restartDevice(); }
      else restartUntil_ = now_ + 4000;
    }
  }
}

void UiController::home(UiEventType t, int index, uint32_t now) {
  State st = snap_.state;
  bool idle = st == State::AUS || st == State::WARTET_AUF_LUEFTUNG;
  switch (t) {
    case UiEventType::HOME_HEISS: if (idle) sink_.submit(Cmd::start(Program::HEISS, src_)); break;
    case UiEventType::HOME_FEUCHT:
      if (!idle) break;
      if (m_.feuchtGesperrt) { copy(m_.message, sizeof m_.message, "Verdampfer nachfüllen"); msgUntil_ = now + 5000; break; }
      sink_.submit(Cmd::start(Program::FEUCHT, src_));
      break;
    case UiEventType::HOME_AUS: if (running(st)) sink_.submit(Cmd::simple(CmdType::AUS, src_)); break;   // ohne Bestätigung
    case UiEventType::HOME_LUEFTEN: if (st == State::WARTET_AUF_LUEFTUNG) sink_.submit(Cmd::simple(CmdType::JETZT_LUEFTEN, src_)); break;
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
  switch (e.type) {
    case UiEventType::TOUCH: break;
    case UiEventType::BACK: back(); break;
    case UiEventType::GEAR:   // von jeder Seite zum Menü (Zurück führt auf die Startseite); im Wert-Dialog gilt das Zahnrad nicht
      if (m_.screen != UiScreen::MENU && m_.screen != UiScreen::WERT_DIALOG && m_.screen != UiScreen::ZEIT_DIALOG) { depth_ = 0; stack_[depth_++] = UiScreen::HOME; m_.screen = UiScreen::MENU; }
      break;
    case UiEventType::STATUS:
      if (m_.screen == UiScreen::HOME && e.index == 6) {   // Zeitstart-Chip der Leiste: direkt in die Zeitsteuerung (Zurück führt auf die Startseite)
        depth_ = 0; go(UiScreen::ZEITSTART);
      } else if (m_.screen == UiScreen::HOME) {   // von der Startseite; Zurück führt dorthin
        depth_ = 0; ctx_ = EditCtx::SYSTEM; go(UiScreen::INFO);
        m_.infoFokus = (e.index >= 0 && e.index < 8) ? (int8_t)e.index : -1;
      }
      break;
    case UiEventType::ITEM: listItem(e.index); break;
    case UiEventType::PLUS: case UiEventType::MINUS:
      if (m_.screen == UiScreen::WERT_DIALOG) {
        Spec sp = spec(target_);
        float lo = sp.min;
        bool allowOff = target_ == EditTarget::FEUCHTE && ctx_ == EditCtx::FREI;   // Feuchte "aus" = nur Ofen
        float d = e.type == UiEventType::PLUS ? sp.step : -sp.step;
        float v = dlg_ + d;
        if (allowOff) { if (dlg_ <= 0 && d > 0) v = lo; else if (v < lo) v = 0; }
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
      else if (m_.screen == UiScreen::ZEIT_DIALOG) { sink_.submit(Cmd::zeitUhr((uint32_t)zeitH_ * 60 + zeitM_, src_)); back(); }
      break;
    case UiEventType::START:
      if (m_.screen == UiScreen::WERT_LISTE && ctx_ == EditCtx::FREI) {
        if (free_.hSoll > 0 && m_.feuchtGesperrt) { copy(m_.message, sizeof m_.message, "Verdampfer nachfüllen"); msgUntil_ = now + 5000; break; }
        sink_.submit(Cmd::startFrei(free_.tSoll, free_.hSoll, free_.minuten, src_));
        depth_ = 0; m_.screen = UiScreen::HOME;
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
  rebuild();
}

}  // namespace sauna

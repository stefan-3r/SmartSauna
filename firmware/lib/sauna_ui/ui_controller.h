#pragma once
#include "pin_lock.h"
#include "ui_types.h"

namespace sauna {

class UiController {
 public:
  // src: Quelle der erzeugten Befehle (TOUCH für das Display, WEB für die Web-UI); jede Instanz hat eigene Navigation und eigenen Schlafmodus.
  UiController(ICmdSink& sink, const Config& cfg, Source src = Source::TOUCH) : sink_(sink), cfg_(cfg), src_(src) { free_ = cfg.feucht; }

  void setPinLock(PinLock* l) { lock_ = l; }                       // ohne: keine Kindersicherung, keine Systemzeile
  void setSnapshot(const SaunaSnapshot& s, uint32_t nowMs);
  void setConnectivity(bool wlan, bool mqttEnabled, bool mqttConnected);
  void setSystemInfo(const SystemInfo& i) { sys_ = i; }
  void setUhr(uint32_t tagSek) { tagSek_ = tagSek; }               // Sekunden seit Mitternacht (SNTP), UINT32_MAX unbekannt
  void onEvent(const UiEvent& e, uint32_t nowMs);                  // schluckt das Ereignis, wenn das Display schlief
  void onCmdResult(CmdType t, CmdResult r, uint32_t nowMs);        // Meldung bei Ablehnung
  void tick(uint32_t nowMs);
  // Konfiguration vom Controller übernehmen (NVS beim Start, Änderungen durch andere Frontends). Gilt nicht für 1 s nach einer eigenen Änderung (Rennen mit der Warteschlange).
  void setConfig(const Config& c, uint32_t nowMs) {
    if (!cfgInit_) { cfg_ = c; free_ = c.feucht; cfgInit_ = true; return; }
    if ((int32_t)(nowMs - cfgBlockUntil_) >= 0) cfg_ = c;
  }

  const UiModel& model() const { return m_; }
  const Config& config() const { return cfg_; }
  UiSettings& settings() { return ui_; }
  void setNeverSleep(bool v) { neverSleep_ = v; }   // Web-Instanz: nie dimmen/abschalten, Einstellungen bleiben unberührt
  // Display aus oder kurz nach dem Aufwecken: Tipps lösen nichts aus. Einzige Regel dafür; onEvent schluckt danach, der Touch-Treiber
  // meldet eine so begonnene Berührung LVGL bis zum Loslassen als nicht gedrückt (kein Druck-Stil unter dem Finger).
  bool tastenGesperrt() const { return bl_ == Bl::OFF || (wakeGuardUntil_ && (int32_t)(wakeGuardUntil_ - now_) > 0); }

 private:
  struct Spec { float min, max, step; };
  void wake(uint32_t now);
  void melde(const char* text, MsgArt art, uint32_t ms);
  enum class PinZweck : uint8_t { BEFEHL, NEU, NEU_WDH, AUSSCHALTEN };
  bool senden(const Cmd& c, const char* was, bool dannHome = false);   // sofort, oder (Sicherung aktiv) erst nach richtigem Code; true: sofort gesendet
  void pinOeffnen(PinZweck z, const char* unterzeile);
  void pinTaste(int taste);
  void pinSchliessen() { if (m_.screen == UiScreen::PIN) back(); }
  void pinPruefenNochGueltig();             // die andere Instanz kann die Sicherung inzwischen ein- oder ausgeschaltet haben
  void go(UiScreen s);
  void back();
  void rebuild();
  Spec spec(EditTarget t) const;
  float get(EditCtx c, EditTarget t) const;
  void commit();
  void setItem(int i, UiId id, const char* label, const char* value, bool enabled = true, uint8_t level = 0, uint8_t kind = 0, uint8_t sel = 0);
  void fmtValue(EditTarget t, float v, char* b, size_t n) const;
  void openDialog(EditTarget t);
  void listItem(int idx);
  void zeitDialogOeffnen();
  void zeitDialogStep(int index);
  void wasserBestaetigen();                 // Nutzer bestätigt: Wasserbehälter gefüllt
  void home(UiEventType t, int index, uint32_t now);
  void updateSleep(uint32_t now);

  ICmdSink& sink_;
  Config cfg_;
  Source src_;
  bool cfgInit_ = false;
  uint32_t cfgBlockUntil_ = 0;
  UiSettings ui_;
  bool neverSleep_ = false;
  ProgramValues free_;                 // zuletzt gewählte freie Werte (Startwerte fürs nächste Mal)
  SaunaSnapshot snap_;
  bool haveSnap_ = false;
  uint8_t prevFehler_ = 0;
  State prevState_ = State::AUS;
  UiScreen stack_[4];
  uint8_t depth_ = 0;
  EditCtx ctx_ = EditCtx::HEISS;
  EditTarget target_ = EditTarget::TEMP;
  EditTarget listTargets_[4];
  uint8_t listCount_ = 0;
  float dlg_ = 0;
  uint8_t zeitH_ = 0, zeitM_ = 0;       // Uhrzeit-Dialog (Zeitstart)
  uint32_t lastTouch_ = 0, msgUntil_ = 0;
  uint32_t wakeGuardUntil_ = 0;        // kurz nach dem Aufwecken aus dem Schlaf nimmt die UI keine Tasten an (Doppeltipp); 0 = keine Sperre (tick setzt nach Ablauf zurück, überlauffest)
  uint32_t restartUntil_ = 0;          // Neustart ist bis dahin "scharf" (zweiter Tipp löst aus); 0 = nicht scharf
  enum class Bl : uint8_t { AWAKE, DIM, OFF } bl_ = Bl::AWAKE;
  SystemInfo sys_;
  PinLock* lock_ = nullptr;
  PinZweck pinZweck_ = PinZweck::BEFEHL;
  Cmd pinCmd_{};
  const char* pinSub_ = "";
  uint16_t pinWert_ = 0, pinErster_ = 0;
  uint8_t pinLen_ = 0;
  bool pinFehler_ = false, pinHome_ = false;
  uint32_t tagSek_ = UINT32_MAX;
  bool wlan_ = true, mqttEnabled_ = false, mqttConnected_ = false;
  uint32_t now_ = 0;
  UiModel m_;
};

}  // namespace sauna

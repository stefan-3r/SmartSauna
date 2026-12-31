#pragma once
#include "lvgl.h"
#include "../sauna_ui/ui_types.h"
#include "effects.h"
#include "../sauna_core/sauna_features.h"
#if HAS_HAPTIC
#include "../sauna_ui/haptic.h"
#endif

// LVGL-View der Sauna-UI. Rendert nur das UiModel (Presenter-Muster, docs/de/architektur.md Abschnitt 4), kennt keine Hardware.
// Eingaben (Tipps) kommen als UiEvent über den Callback zurück. Aufruf nur aus dem ui-Task.
// Gleiche Seiten und Maße wie die Web-UI (webui_sauna.h); Symbole daraus als A8-Bitmaps (icons_gen.cpp).
namespace sauna {
using EventCb = void (*)(const UiEvent&, void* user);
#if HAS_HAPTIC
using HapticCb = void (*)(HapticEvent);
#endif
class UiView {
 public:
  void build(lv_obj_t* screen, EventCb cb, void* user);
  void setBlink(bool hell);        // Blinkphase des Abgleichslichts (Timer 500 ms; Simulator und Tests setzen sie von Hand)
  void update(const UiModel& m);   // baut die Seite nur bei geändertem Modell neu; der Wert-Dialog wird an Ort und Stelle aktualisiert (Dauerdruck auf Plus/Minus)
 static void onClick(lv_event_t* e);   // intern (LVGL-Callback)
  static void onPress(lv_event_t* e);
#if HAS_HAPTIC
  void setHaptic(HapticCb cb) { haptic_ = cb; }   // Rückmeldung an den Treiber; ohne Aufruf passiert nichts
  static void onHaptic(lv_event_t* e);            // intern: Farbwechsel einer Taste (Drücken, Loslassen)
#endif
  void otaBildschirm(bool an);      // Vollbild "Update läuft" über allem (lv_layer_sys), nicht antippbar
  UiEffects& effects() { return fx_; }  // Simulator und Tests
  static void onDial(lv_event_t* e);    // Kreisgeste im Wert-Dialog
  // Diagnose (Touch-Log): Neuaufbauten, ausgelöste Klicks, Ereignis-Code des Klickziels von o oder seinen Eltern (-1 = keins)
  uint32_t rebuilds() const { return rebuilds_; }
  uint32_t inPlace() const { return inPlace_; }   // Aktualisierungen ohne Neuaufbau
  static uint32_t clicks() { return clicks_; }
  bool pinSichtbar() const { return pinPunkte_ != nullptr; }   // Touch-Log verschweigt dann die Koordinaten
  static int clickCode(lv_obj_t* o);
 private:
  void uhr();
  void uhrNachfuehren(const UiModel& m);
  static void zeichneUhr(lv_event_t* e);
  lv_obj_t* uhr_ = nullptr;
  void bar(const UiModel& m);
  void home(const UiModel& m);
  void liste(const UiModel& m);
  void dialog(const UiModel& m);
  void zeitDialog(const UiModel& m);   // Uhrzeit: Stunden und Minuten mit Plus über und Minus unter der Zahl
  void info(const UiModel& m);
  void toast(const UiModel& m);
  void pinSeite(const UiModel& m);
  void pinNachfuehren(const UiModel& m);   // nur Punkte und Unterzeile, die Tasten bleiben stehen (schnelles Tippen)
  void emit(UiEventType t, int index = 0);
  void wirken(const UiModel& m);        // Dauer-Effekte (Glühen, Blasen) und Konfetti aus dem Modell ableiten; bei jedem update()
  void setDlgValue(const char* v);      // Zahl groß, Einheit klein daneben
  void setDlgInfo(const UiModel& m);
  void dial(lv_event_code_t c);
  static void onBlink(lv_timer_t* t);
  UiEffects fx_;
  lv_obj_t* ota_ = nullptr;
  State fxState_ = State::AUS;
  lv_obj_t* syncDot_ = nullptr;     // blinkendes Abgleichslicht der Leiste (nur bei sync == 1), sonst nullptr
  bool blinkHell_ = true;
  lv_obj_t* root_ = nullptr;
  lv_obj_t* liste_ = nullptr;      // scrollbare Liste der aktuellen Seite
  lv_obj_t* pinPunkte_ = nullptr; lv_obj_t* pinSub_ = nullptr; lv_obj_t* pinZeit_ = nullptr;
  lv_obj_t* zeitH_ = nullptr; lv_obj_t* zeitM_ = nullptr;
  lv_obj_t* arc_ = nullptr; lv_obj_t* dlgValue_ = nullptr; lv_obj_t* dlgUnit_ = nullptr; lv_obj_t* dlgHint_ = nullptr;
  float gestA_ = 0, gestAcc_ = 0; bool gestOk_ = false;   // Kreisgeste: letzter Winkel, aufgelaufener Winkel seit dem letzten Schritt
  UiModel prev_;
  bool have_ = false;
  uint32_t rebuilds_ = 0, inPlace_ = 0;
  // Laufende Werte der Startseite: beim Aufbau gemerkt und ohne Neuaufbau nachgeführt (Restzeit, Ist-Werte, Balken, Heizsymbole). Jede andere Änderung baut neu auf.
  enum Dyn : uint8_t { IST_T, IST_H, REST, VON, BAR_T, BAR_H, BAR_Z, ICON_T, ICON_H, WARTET, DYN_N };
  lv_obj_t* dyn_[DYN_N] = {};
  bool nurLaufendeWerte(const UiModel& m) const;
  void nachfuehren(const UiModel& m);
  static uint32_t clicks_;
  uint32_t aufschubSeit_ = 0;   // Neuaufbau wartet seit (lv_tick), solange der Touch gedrückt ist; 0 = kein Aufschub
  EventCb cb_ = nullptr; void* user_ = nullptr;
#if HAS_HAPTIC
  void vibriere(HapticEvent e) { if (haptic_) haptic_(e); }
  HapticCb haptic_ = nullptr;
  uint32_t drehSchritt_ = 0;   // lv_tick des letzten Drehrad-Schritts, 0 = keiner
#endif
};
}  // namespace sauna

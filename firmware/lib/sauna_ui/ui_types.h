#pragma once
#include <stdint.h>
#include "types.h"
#include "viewmodel.h"

// UI-Navigation ist ein eigener Automat neben dem Betriebsautomaten (docs/de/architektur.md, Abschnitt 4). Rein, ohne LVGL.
namespace sauna {

enum class UiScreen : uint8_t { HOME, PROGRAMM_WAHL, WERT_LISTE, WERT_DIALOG, SYSTEM_LISTE, INFO, MENU,   // MENU: Ziel des Zahnrads in jedem Zustand
                           ZEITSTART, ZEIT_DIALOG, PIN };   // PIN: Code-Eingabe der Kindersicherung; Zeitstart: Liste (Ein/Aus, Programm, Zielzeit) und Uhrzeit-Dialog mit Stunden/Minuten-Pfeilen
enum class EditCtx : uint8_t { HEISS, FEUCHT, FREI, BETRIEB, SYSTEM };
enum class EditTarget : uint8_t { TEMP, FEUCHTE, LAUFZEIT, RESTZEIT, WARTETIMER, LUEFTDAUER, NACHHEIZ_T, SLEEP_AFTER, BRIGHT_NORMAL, BRIGHT_DIM, LICHT_NACH };
enum class UiColor : uint8_t { SCHWARZ, ORANGE, BLAU };
// Art einer Meldung: erledigt (weiß auf Schwarz), nicht ausgeführt und behebbar (Gelb), Anlage nicht erreichbar (Rot)
enum class MsgArt : uint8_t { INFO, WARNUNG, STOERUNG };

// Logische Eingaben (die LVGL-Views übersetzen Berührungen in diese Ereignisse).
enum class UiEventType : uint8_t {
  TOUCH,                                           // irgendeine Berührung (Aufwecken, Leerlauf zurücksetzen)
  HOME_HEISS, HOME_FEUCHT, HOME_AUS, HOME_LUEFTEN, HOME_SKIP, HOME_ABBRECHEN,
  GEAR, BACK, ITEM, PLUS, MINUS, FERTIG, START,
  SOLL,                                            // Tipp auf einen Sollwert im laufenden Betrieb: öffnet direkt dessen Wert-Dialog, index 0 Temperatur, 1 Feuchte, 2 Restzeit
  STATUS,                                          // Tipp auf ein Leistensymbol: öffnet Info, index = Zeile (0 Bus, 1 Wasser, 2 Tür, 3 WLAN, 5 MQTT); 6 = Zeitstart-Chip: öffnet die Zeitsteuerung, 8 = Schloss: öffnet System
  ZEIT,                                            // Uhrzeit-Dialog (Zeitstart): index 0 Stunde +, 1 Stunde -, 2 Minute +, 3 Minute - (Minuten im 5er-Raster)
  PIN,                                             // Code-Eingabe: index 0..9 Ziffer, 10 letzte Ziffer löschen (Abbrechen: BACK); Ziffern nie loggen
  LICHT,                                           // Lampe in der Leiste: Saunalicht an/aus
  SHOW                                             // nur DevMode: Modell ausgeben
};
struct UiEvent { UiEventType type = UiEventType::TOUCH; int index = 0; };
constexpr int UI_EVENT_TYPES = (int)UiEventType::SHOW + 1;

// Namen der Ereignisse (Befehle `ui <name>`, POST /ui/event, Log) und Bildschirme (Log, GET /ui). switch: der Compiler meldet fehlende Fälle (-Wswitch).
inline const char* uiEventName(UiEventType t) {
  switch (t) {
    case UiEventType::TOUCH: return "touch"; case UiEventType::HOME_HEISS: return "heiss"; case UiEventType::HOME_FEUCHT: return "feucht";
    case UiEventType::HOME_AUS: return "aus"; case UiEventType::HOME_LUEFTEN: return "lueften"; case UiEventType::HOME_SKIP: return "skip";
    case UiEventType::HOME_ABBRECHEN: return "abbrechen"; case UiEventType::GEAR: return "gear"; case UiEventType::BACK: return "back";
    case UiEventType::ITEM: return "item"; case UiEventType::PLUS: return "plus"; case UiEventType::MINUS: return "minus";
    case UiEventType::FERTIG: return "fertig"; case UiEventType::START: return "start"; case UiEventType::SOLL: return "soll";
    case UiEventType::STATUS: return "status"; case UiEventType::ZEIT: return "zeit"; case UiEventType::PIN: return "pin"; case UiEventType::LICHT: return "licht"; case UiEventType::SHOW: return "show";
  }
  return "?";
}
inline const char* uiScreenName(UiScreen s) {
  switch (s) {
    case UiScreen::HOME: return "HOME"; case UiScreen::PROGRAMM_WAHL: return "PROGRAMM_WAHL"; case UiScreen::WERT_LISTE: return "WERT_LISTE";
    case UiScreen::WERT_DIALOG: return "WERT_DIALOG"; case UiScreen::SYSTEM_LISTE: return "SYSTEM_LISTE"; case UiScreen::INFO: return "INFO"; case UiScreen::MENU: return "MENU";
    case UiScreen::ZEITSTART: return "ZEITSTART"; case UiScreen::ZEIT_DIALOG: return "ZEIT_DIALOG"; case UiScreen::PIN: return "PIN";
  }
  return "?";
}

// Sprachneutrale Kennung einer Listenzeile (Symbol, Verhalten); label und value sind nur Anzeige und je Sprache verschieden.
#define UI_ITEM_IDS(X) X(NONE) X(HOT) X(HUMID) X(FREE) X(VENT_NOW) X(VENT_ABORT) X(PROGRAM) X(TIMER) X(READY_AT) X(SYSTEM) X(INFO) X(WATER_FILLED) \
  X(TEMP) X(HUMIDITY) X(DURATION) X(REMAINING) X(VENT_AFTER) X(VENT_DURATION) X(AFTERHEAT) X(SLEEP_AFTER) X(CLOCK_OFF) X(BRIGHT_NORMAL) X(BRIGHT_DIM) X(RESTART) X(CHILD_LOCK) X(LIGHT_AFTER)
#define UI_ID_ENUM(n) n,
enum class UiId : uint8_t { UI_ITEM_IDS(UI_ID_ENUM) };
#undef UI_ID_ENUM
inline const char* uiIdName(UiId id) {
#define UI_ID_NAME(n) #n,
  static const char* const names[] = { UI_ITEM_IDS(UI_ID_NAME) };
#undef UI_ID_NAME
  return names[(int)id];
}

struct UiItem { char label[20] = ""; char value[16] = ""; bool enabled = true; uint8_t level = 0; uint8_t kind = 0; UiId id = UiId::NONE; uint8_t sel = 0; };   // kind: 0 Untermenü/Aktion (Pfeil >), 1 Schalter (sel 1 = ein), 2 reine Anzeige (kein Pfeil, nicht antippbar), 3 Kacheln Heiß/Feucht (sel 1 Heiß, 2 Feucht; Tipp = ITEM 10 bzw. 11), 4 Taster (Neustart; level 1 = scharf)   // level: 0 normal, 1 Warnung (gelb), 2 Störung (rot); nur Info-Seite

struct UiSettings {                                // reine Anzeige-Einstellungen
  uint16_t sleepAfterSec = 120;                    // AUS: danach Display aus
  uint16_t dimAfterSec = 60;                       // laufende Zustände: danach dimmen
  uint8_t brightNormal = 100, brightDim = 20;
  uint8_t uhr = 1;                                 // 1: im Ruhezustand Analoguhr (gedimmt) statt Display aus
  uint8_t reserve = 0;                             // hält die Struktur ohne Füllbytes (Vergleich und NVS)
};

struct SystemInfo {                                // Angaben für die Info-Seite, von der Plattform gesetzt
  char ip[16] = "";                                // leer: kein WLAN
  char firmware[16] = "";
  bool sim = false;
  int16_t rssi = 0;                                // WLAN-Empfang in dBm, 0 = unbekannt/kein WLAN
};

struct StatusBar {                                 // bus: Störung (rote Leiste), wasser/tuer: Warnung (gelb), wlan/mqtt: false = grau durchgestrichen (Hinweis)
  bool bus = false, wasser = false, wlan = true, mqtt = true;
  bool licht = false;                              // Saunalicht an (Lampe nur mit HAS_LIGHT)
  bool tuer = false;                               // Tür offen, nur in AUS und BETRIEBSBEREIT sichtbar (sonst ist Ein- und Ausgehen normal)
  bool mqttAktiv = false;                          // MQTT einkompiliert und eingeschaltet: nur dann gibt es ein Symbol
  uint8_t sync = 0;                                // Abgleich mit der Leistungseinheit: 0 im Soll (kein Licht), 1 setzt den Befehl noch um (Licht blinkt, 1 Hz), 2 setzt ihn nicht um (Dauerlicht rot)
};

struct UiModel {
  UiScreen screen = UiScreen::HOME;
  ViewModel home;                                  // Inhalt von HOME (je Betriebszustand)
  uint8_t empfohlen = 0;                           // 0 keine, 1 Heiß, 2 Feucht: Starttaste fett umrahmt (das andere Programm als zuletzt bis "bereit" gekommen), nur AUS
  bool feuchtGesperrt = false;                     // Wasser leer: Feucht-Start nicht möglich
  char heissInfo[24] = "";                         // Beschriftung der Starttaste: "90 °C · 3:00 h"
  char feuchtInfo[32] = "";                        // "55 °C · 75 % · 3:00 h"
  char title[24] = "";
  UiItem items[10];
  uint8_t itemCount = 0;
  bool showStart = false;                          // große Taste "Starten" (Frei starten)
  char dlgLabel[16] = "";
  char dlgValue[12] = "";
  char dlgInfo[2][48] = {};                        // Wert-Dialog: Erklärung in zwei Zeilen, leer = keine
  uint8_t dlgFill = 0;                             // Ring: Lage im erlaubten Bereich 0..100
  uint8_t dlgSteps = 0;                            // Anzahl Schritte über den ganzen Bereich, bis 255 (Winkel je Schritt der Kreisgeste); uint8_t, weil die View das Modell mit memcmp vergleicht und Füllbytes jeden Vergleich scheitern ließen
  UiColor dlgColor = UiColor::SCHWARZ;
  char message[40] = "";                           // kurze Meldung (z. B. "Tür nicht geschlossen"), verschwindet von selbst
  MsgArt messageArt = MsgArt::INFO;
  StatusBar status;
  int8_t infoFokus = -1;                           // INFO: Zeile, die zum angetippten Leistensymbol gehört (hervorheben, sichtbar scrollen); -1 keine
  uint8_t backlight = 100;                         // Prozent, 0 = Display aus
  bool sleeping = false;
  bool uhr = false;                                // im Ruhezustand Analoguhr statt Display aus
  uint8_t uhrStd = 0, uhrMin = 0, uhrSek = 0;
  bool kindersicherung = false;                    // Code gesetzt: Schloss in der Leiste
  uint8_t pinLen = 0;                              // PIN: eingegebene Stellen (Überschrift in title, Unterzeile in dlgLabel)
  bool pinFehler = false;                          // PIN: Unterzeile meldet einen Fehler
  uint16_t pinSperreSek = 0;                       // PIN: Restzeit der Sperre nach Fehlversuchen, 0 = Eingabe möglich
};

// Ausgang der UI: Befehle und Konfiguration (Controller-Seite entscheidet und prüft).
class ICmdSink {
 public:
  virtual ~ICmdSink() = default;
  virtual void submit(const Cmd& c) = 0;
  virtual void applyConfig(const Config& c) = 0;
  virtual void restartDevice() {}                  // ESP32 neu starten (Systemmenü, nach zweimaligem Tippen)
};

}  // namespace sauna

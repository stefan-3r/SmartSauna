#pragma once
#include <stddef.h>
#include "types.h"

namespace sauna {

enum class Symbol : uint8_t { KEINS, FLAMME, TROPFEN, LUEFTER };

// Anzeigewerte (Presenter-Muster, docs/de/architektur.md Abschnitt 4): LVGL und Web-UI rendern nur noch.
struct ViewModel {
  State screen = State::AUS;
  Symbol modus = Symbol::KEINS;
  char istTemp[8] = "--";      // "26"
  char istFeuchte[8] = "--";   // "44"
  char sollTemp[8] = "";
  char sollFeuchte[8] = "";
  char restzeit[8] = "";       // "0:38" (Stunden:Minuten, aufgerundet; AUFHEIZEN/BETRIEBSBEREIT/LÜFTEN/WARTET)
  char gesamt[8] = "";         // Bezugswert dazu ("3:00"), für "von 3:00 h"
  char fertigIn[8] = "";      // AUFHEIZEN: geschätzte Zeit bis bereit ("0:23"), leer ohne Schätzung
  bool etaAnzeige = false;     // AUFHEIZEN mit aktivem, gültigem Heizmodell: die Restzeitkarte zeigt die Prognose bis bereit (restzeit = fertigIn), "bereit ca. hh:mm", Balken läuft von links leer
  uint16_t etaMin = 0;         // dazu: Minuten bis bereit
  char bereitUm[8] = "";       // dazu: Uhrzeit "18:13" (SNTP der Plattform), leer unbekannt (die Web-UI nimmt dann die Uhr des Browsers)
  bool fertigGrob = false;     // Schätzung beruht auf weniger als 3 gelernten Läufen
  uint32_t restSek = 0;
  bool zeigeFeuchte = false;   // false bei Heiß: Feuchte nur klein mit Wort statt Symbol
  bool ziele = false;          // Betrieb: Zielwerte vorhanden
  uint8_t balkenTemp = 0, balkenFeuchte = 0, balkenZeit = 0;   // 0..100 (Zeit: Restanteil, läuft rückwärts)
  bool veraltet = false;       // Bus weg: Werte als veraltet kennzeichnen
  bool ungeluefet = false;     // Hinweis "Sauna ungelüftet"
  bool busStoerung = false;    // rote Statusleiste
  bool wasserLeer = false;     // Warnung gelb, Feuchtsauna nicht wählbar
  char zeitstart[8] = "";     // Zeitstart scharf: Zielzeit "18:00", sonst leer
  uint8_t zeitProg = 1;        // dazu: 1 Heiß, 2 Feucht
  uint8_t sync = 0;            // 0 Leistungseinheit im Soll, 1 setzt den Befehl noch um (Licht blinkt), 2 setzt ihn nicht um (Dauerlicht)
  bool heiztOfen = false, heiztVerdampfer = false;   // Symbol neben dem Ist-Wert gefüllt
};

// Stunden:Minuten, auf volle Minuten aufgerundet (0:00 erst bei Ablauf). Rückgabe: geschriebene Zeichen.
size_t formatHM(char* buf, size_t n, uint32_t sekunden);
ViewModel buildViewModel(const SaunaSnapshot& s);

}  // namespace sauna

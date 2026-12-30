#pragma once
#include "eta.h"
#include "types.h"

namespace sauna {

// Betriebsautomat (AUS ... LÜFTEN_NACHHEIZEN) samt Startprüfung. UI-Navigation (Einstellungen, Dialoge, Schlafmodus) liegt nicht hier.
// Regeln: Bus weg = nur anzeigen; Tür nur beim Programmstart; Wasser leer sperrt Feuchte.
class SaunaController {
 public:
  SaunaController(IPlant& plant, ISensors& sensors, IStorage& storage, const Config& cfg = Config())
      : plant_(plant), sensors_(sensors), storage_(storage), cfg_(cfg) {}

  void begin(uint32_t nowMs);                         // lädt den Merker; Start immer in AUS
  CmdResult submit(const Cmd& c, uint32_t nowMs);     // jede Quelle, dieselbe Prüfung
  void tick(uint32_t nowMs);                          // 10-Hz-Takt
  void reset(uint32_t nowMs);                         // zurück nach AUS (z. B. beim Wechsel der Anlage im DevMode); Merker bleibt, Sollwerte werden neu gesendet
  void setTagSek(uint32_t sek) { tagSek_ = sek; }       // lokale Uhrzeit in Sekunden seit Mitternacht (SNTP), NO_TIME unbekannt; vor tick setzen
  static constexpr uint32_t NO_TIME = 0xFFFFFFFFu;
  const SaunaSnapshot& snapshot() const { return snap_; }
  Config& config() { return cfg_; }
  // Wartung des gespeicherten Gedächtnisses (DevTools `ctl gang`, `ctl eta`): Gang-Hervorhebung auf dem Startbildschirm und gelernte Aufheizzeiten
  void setLetzterGang(uint8_t g);                     // 1 Heiß, 2 Feucht (zuletzt bis BETRIEBSBEREIT gekommen; hervorgehoben wird das andere Programm)
  const EtaModel& etaModel() const { return eta_; }
  void etaZuruecksetzen(int i);                       // 0 Temperatur Heiß, 1 Temperatur Feucht, 2 Feuchte, -1 alle
  void ladeGespeichertes();                           // Merker, Gang und gelernte Zeiten neu aus dem Speicher (nach einem Simulationslauf)

 private:
  CmdResult startProgram(const Cmd& c, uint32_t now);
  void enter(State s, uint32_t now);
  bool ofenLaeuft(const PlantStatus& ps) const;      // LE meldet Ofen ein
  bool ventWait_ = false;                             // Lüften angefordert, wartet auf "Ofen aus" der LE
  void switchOff(uint32_t now);                       // -> WARTET_AUF_LÜFTUNG, Merker setzen
  void startVent(uint32_t now);
  void setMerker(bool v);
  void lichtSetzen(bool an, uint32_t now);          // Licht-Auftrag an die LE (einmalig, PlantCommand.lichtNr)
  bool humidWanted() const { return hSoll_ > 0; }
  bool reached(const PlantStatus& ps) const;
  void syncPlant(const PlantStatus& ps, uint32_t now);
  void publish(const PlantStatus& ps, uint32_t now);
  static bool due(uint32_t now, uint32_t end) { return (int32_t)(now - end) >= 0; }
  static uint32_t remainingSec(uint32_t now, uint32_t end) { return due(now, end) ? 0 : (end - now + 999) / 1000; }
  bool valuesOk(float t, float h) const;
  static constexpr uint32_t ADOPT_WAIT_MS = 15000;     // so lange wartet die Übernahme auf die Soll-Abfragen der LE
  static constexpr uint32_t WASSER_IGNORE_MS = 60000;  // nach "Wasser gefüllt" höchstens so lange auf das Ende des alten Alarms warten
  static constexpr uint32_t LEERLAUF_AB_MS = 10 * 60000u;       // Türfenster beginnt 10 min nach dem Start ...
  static constexpr uint32_t LEERLAUF_NACH_BEREIT_MS = 30 * 60000u;   // ... und endet 30 min nach "bereit"
  static constexpr uint32_t LE_AUS_MS = 20000;         // so lange meldet die LE "Ofen aus", bevor der Controller das Programm beendet
  void trackEta(const PlantStatus& ps, uint32_t now);   // Zeitpunkte "Ziel erstmals erreicht" merken
  void learnEta(uint32_t now);                          // abgeschlossenes Aufheizen in das Modell übernehmen
  void estimateEta(const PlantStatus& ps, uint32_t now, SaunaSnapshot& s);
  void modellInit(const PlantStatus& ps, uint32_t now, bool dampfLaeuft);   // Heizmodell beim Programmstart auf die Ist-Werte setzen
  void modellStep(const PlantStatus& ps, uint32_t now);                     // 1-s-Takt: Schaltbits einspeisen, Messung nachführen
  bool modellPrognose(uint32_t now, float& sek);                            // Sekunden bis bereit aus dem Modell (alle 2 s neu gerechnet)
  void adopt(const PlantStatus& ps, uint32_t now);      // Neustart bei laufender LE: Programm übernehmen statt abschalten
  bool leerlaufAbschaltung(uint32_t now);               // niemand hat die Tür geöffnet: abschalten
  void zeitstart(const PlantStatus& ps, uint32_t now);  // Zeitstart: Startzeit = Zielzeit - Heizprognose, dann Programm starten (nur AUS/WARTET)
  void zeitSpeichern();
  void saveMemo();                                      // laufendes Programm in den Speicher (nur bei Änderung)

  IPlant& plant_;
  ISensors& sensors_;
  IStorage& storage_;
  Config cfg_;

  State state_ = State::AUS;
  Program program_ = Program::KEINS;
  float tSoll_ = 0, hSoll_ = 0, tStart_ = NAN, hStart_ = NAN;
  uint32_t endMs_ = 0, totalMs_ = 0;      // Ende/Dauer des laufenden Timers (Programm, Wartetimer oder Lüften)
  uint32_t reachedSinceMs_ = 0;
  uint32_t readyMs_ = 0;                  // Zeitpunkt, an dem BETRIEBSBEREIT erreicht wurde
  bool doorSeen_ = false;                 // im Türfenster wurde die Tür geöffnet: keine Leerlauf-Abschaltung in diesem Lauf
  bool leerlaufAus_ = false;
  EtaModel eta_;                          // gelernte Aufheizzeiten (NVS)
  HeizModell modell_;                     // Parameter des Heizmodells (eta.h)
  static constexpr uint32_t WASSER_HEISS_MS = 10UL * 60UL * 1000UL;   // so lange nach dem letzten Dampf gilt das Wasser als siedend (Annahme)
  bool dampfGesehen_ = false;
  uint32_t dampfMs_ = 0;                  // letzter Zeitpunkt mit siedendem Verdampfer
  HeizSim hsim_, frei_;                   // Modellzustand des laufenden Aufheizens (nachgeführt) und freilaufend ohne Messung (liefert den Tempofaktor)
  bool modellAktiv_ = false;              // Schalter (NVS): erst damit gelten Prognose, Zeitstrahl und MQTT-Zeit
  uint32_t simMs_ = 0, prognoseMs_ = 0, etaMaxSek_ = 0;   // etaMaxSek_: größte Prognose dieses Laufs
  float prognoseSek_ = NAN;               // letzte Modellprognose (Restsekunden zum Zeitpunkt prognoseMs_)
  uint32_t startMs_ = 0, tDoneMs_ = 0, hDoneMs_ = 0;
  bool tDone_ = false, hDone_ = false;
  bool humidAtStart_ = false;
  bool learnOk_ = false;                  // Lauf ungestört (Bus lebte, Ziele unverändert), nur dann wird gelernt
  bool reachedPending_ = false;
  bool ungeluefet_ = false;
  uint8_t letzterGang_ = 2;               // zuletzt bis BETRIEBSBEREIT gekommener Gang: 1 Heiß, 2 Feucht (Vorgabe); NVS
  void naechstesVorlegen();               // Zeitstart aus: Programm auf das "Nächster"-Programm stellen
  void merkeGang();                       // beim Erreichen von BETRIEBSBEREIT: Gang merken, bei Änderung speichern
  bool wasserLeer_ = false;               // Wasserwarnung aktiv (Merker, bleibt bis zur Bestätigung durch den Nutzer)
  bool wasserWarn_ = false;               // Merker: die LE hat "Wasser leer" gemeldet; nur WASSER_GEFUELLT hebt ihn auf
  bool wasserIgnore_ = false;             // nach der Bestätigung: das noch anstehende Alarmbit der LE ignorieren, bis es einmal weg ist (unser 50 00) oder die Frist abläuft
  uint32_t wasserIgnoreUntilMs_ = 0;
  uint8_t wasserQuit_ = 0;                // Bestätigungen "Wasser aufgefüllt" (PlantCommand.wasserQuit)
  static constexpr uint32_t LICHT_WARTE_MS = 15000;  // so lange zeigt der Snapshot den gewünschten statt den gemeldeten Lichtzustand
  static constexpr uint32_t LICHT_STATUS_MS = 8000;  // vorher kann der gemeldete Zustand noch von vor dem Befehl stammen (Statusabfrage alle 6 s)
  bool lichtSoll_ = false;
  uint8_t lichtNr_ = 0;
  bool lichtOffen_ = false;               // Auftrag noch nicht von der LE bestätigt
  uint32_t lichtBisMs_ = 0;
  bool lichtTimer_ = false;               // Automatik: Licht nach Programmende ausschalten
  uint32_t lichtAusMs_ = 0;
  bool adoptSeen_ = false;
  uint32_t adoptSeenMs_ = 0;
  bool leRan_ = false;                    // die LE hat in diesem Programm "Ofen ein" gemeldet
  uint32_t leOffSinceMs_ = 0;
  bool haveSent_ = false, lastValid_ = false;
  bool adoptDone_ = false;                // Übernahme entschieden (erster gültiger Busstand nach dem Start oder Programm gestartet)
  bool hasMemo_ = false;
  ProgramMemo memo_, saved_;              // beim Start geladen / zuletzt gespeichert
  ZeitStart zs_, zsSaved_;                // Zeitstart-Einstellung (NVS)
  uint32_t tagSek_ = NO_TIME;
  bool zsAuto_ = false;
  uint8_t zsErg_ = ZE_KEIN;
  float zsProgSek_ = 3600.0f;             // letzte Prognose Start -> bereit (Sekunden); vor der ersten Rechnung eine Stunde
  uint32_t zsProgMs_ = 0;
  uint16_t zsStartMin_ = 0xFFFF;
  PlantCommand lastCmd_;
  uint32_t lastCmdMs_ = 0;
  PlantStatus lastPs_;
  SaunaSnapshot snap_;
};

}  // namespace sauna

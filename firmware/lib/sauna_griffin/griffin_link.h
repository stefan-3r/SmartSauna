#pragma once
#include <stddef.h>
#include <stdint.h>
#include "telegram.h"

// Sitzung mit der Leistungseinheit am eigenen Sender (docs/de/protokoll.md): Anmeldung 5C 01 / 9B 03, 3 s Pause, 12-Slot-Raster
// (64, 65, 25, dann 9 freie Slots für Befehle, B7 alle 62 Slots), Antwortüberwachung, Wiederanmeldung.
// Rein, ohne Arduino: Zeit (µs) und Telegramme kommen als Parameter. Die Klasse sendet nicht selbst; poll sagt, was jetzt gesendet werden soll,
// der Aufrufer sendet über TxGate. Ohne begin ist sie stumm.
namespace sauna {

struct LinkTx {
  uint8_t p[8] = {0};   // Code + Daten (wahre Bytes), Kopf und CRC ergänzt tf::build
  uint8_t m = 0;
  char name[20] = "";
};

enum class LinkState : uint8_t { AUS, ANMELDUNG, ANMELDUNG2, RASTER, WARTE_NEU, BEENDET };
enum class LinkStop : uint8_t { KEINE, BEFEHL, FREMDER_SENDER, SENDEFEHLER, VERLOREN, ZEITLIMIT };

struct LinkConfig {
  int64_t slotUs = 497600, answerUs = 150000, loginPauseUs = 2985000, reloginWaitUs = 10000000;
  int slots = 12, slotsB7 = 62;
  int sollEveryCycles = 10;          // Soll-Abfragen 23/51/29/53 (wie das Bedienteil im Leerlauf, protocol.md 37): nach der Anmeldung und alle so viele Zyklen (ca. 60 s); 0 = aus
  int maxMisses = 3;                 // Zyklen (je 5,97 s) ohne jede Antwort bis "Sitzung verloren"
  int maxRelogins = 3;               // Wiederanmeldungen hintereinander ohne Antwort, danach BEENDET (Neustart nur von außen)
  int cmdBudget = 0;                 // 0 = kein Befehlsbudget; sonst höchstens so viele Befehlstelegramme je Zeitfenster, Abschaltbefehle zählen nicht
  int64_t cmdWindowUs = 600000000;   // 10 min
  int64_t maxSessionUs = 0;          // 0 = unbegrenzt
};

class GriffinLink {
 public:
  static constexpr int QUEUE = 16;

  explicit GriffinLink(const LinkConfig& c = LinkConfig()) : cfg_(c) {}

  void begin(int64_t nowUs);                    // Sitzung mit Anmeldung starten (nur nach Freigabe durch den Aufrufer)
  void end(LinkStop why);                       // Sitzung beenden, Warteschlange verwerfen
  // Befehle vormerken (alles oder nichts). aus = Abschaltbefehl: zählt nicht gegen das Budget. false: keine Sitzung, voll oder Budget erschöpft.
  bool enqueue(const LinkTx* c, int n, bool aus, int64_t nowUs);
  void dropQueued() { qN_ = 0; }                // vorgemerkte, noch nicht gesendete Befehle verwerfen (neues Soll AUS: eine begonnene Startfolge nicht mehr zu Ende senden)
  bool poll(int64_t nowUs, LinkTx& out);        // true: out jetzt senden (der Aufrufer meldet Fehler mit sendFailed)
  void sendFailed() { end(LinkStop::SENDEFEHLER); }
  void onTelegram(const Telegram& t, int64_t nowUs);

  LinkState state() const { return st_; }
  LinkStop stop() const { return stop_; }
  bool active() const { return st_ != LinkState::AUS && st_ != LinkState::BEENDET; }
  bool sessionOk() const { return ok_; }        // Sitzung steht: im Raster/Anmeldung und zuletzt beantwortet
  int queued() const { return qN_; }
  bool inRaster() const { return st_ == LinkState::RASTER; }
  uint32_t sent() const { return sent_; }
  uint32_t answered() const { return answered_; }
  uint32_t rejected() const { return rejected_; }
  int relogins() const { return relogins_; }
  const LinkConfig& config() const { return cfg_; }

 private:
  void send(LinkTx& out, uint8_t code, uint8_t d, uint8_t n, const char* name, int64_t now);
  void lost(int64_t now);

  LinkConfig cfg_;
  LinkState st_ = LinkState::AUS;
  LinkStop stop_ = LinkStop::KEINE;
  bool ok_ = false;
  bool waiting_ = false;
  uint8_t waitCode_ = 0;
  int64_t nextUs_ = 0, sentUs_ = 0, lastAnswerUs_ = 0, cycleStartUs_ = 0, startUs_ = 0, winStartUs_ = 0;
  bool sollDue_ = false;
  int cycles_ = 0;
  int slot_ = 0, slotsB7_ = 0, misses_ = 0, relogins_ = 0, winCount_ = 0;
  LinkTx q_[QUEUE];
  int qHead_ = 0, qN_ = 0;
  uint32_t sent_ = 0, answered_ = 0, rejected_ = 0;
};

}  // namespace sauna

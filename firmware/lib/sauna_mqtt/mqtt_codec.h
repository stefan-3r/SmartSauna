#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include "types.h"
#include "door_input.h"

// MQTT-Vertrag (docs/de/mqtt.md). Rein: baut und zerlegt nur Topics und Payloads, kein Netzwerk.
// Topics: <prefix>/cmd/<name> (Befehle, nie retained), <prefix>/<gruppe>/<feld> (Zustand, retained, englisch), <prefix>/result, <prefix>/online.
namespace sauna {

constexpr size_t MQTT_TOPIC_MAX = 64;
constexpr size_t MQTT_PAYLOAD_MAX = 128;

struct MqttMsg {
  char topic[MQTT_TOPIC_MAX];
  char payload[MQTT_PAYLOAD_MAX];
  bool retain;
};

enum class ParseResult : uint8_t { OK, IGNORIERT, UNBEKANNT, UNGUELTIG };

// topic = voller Topic. Quelle der Befehle ist immer Source::MQTT. IGNORIERT: gültiger Auslöser mit Wert "aus" (z. B. false).
ParseResult parseCommand(const char* prefix, const char* topic, const char* payload, size_t len, Cmd& out);

// Eingang <prefix>/in/door: closed | open | unknown (ohne Beachtung der Groß-/Kleinschreibung). UNBEKANNT: anderes Topic, UNGUELTIG: anderer Payload.
ParseResult parseDoorInput(const char* prefix, const char* topic, const char* payload, size_t len, DoorValue& out);

// Antwort auf einen Befehl: <prefix>/result = "<BEFEHL>:<ERGEBNIS>" (nicht retained).
void buildResult(const char* prefix, CmdType type, CmdResult r, MqttMsg& out);
void buildParseError(const char* prefix, const char* topic, ParseResult r, MqttMsg& out);
void buildOnline(const char* prefix, bool online, MqttMsg& out);   // <prefix>/online, retained

// Systemangaben der Plattform (retained: bleiben als "zuletzt bekannt" stehen, auch wenn die Sauna offline geht).
struct MqttSysInfo { const char* ip; const char* firmware; uint32_t tagSek = 0xFFFFFFFFu;   // tagSek: Sekunden seit lokaler Mitternacht, unbekannt = 0xFFFFFFFF
                      float chipTemp = NAN; bool chipOverheat = false;   // Chiptemperatur kalibriert in °C (NaN: keine Messung, dann nichts senden)
                      const char* resetReason = nullptr;                  // Grund des letzten Neustarts (z. B. POWERON, TASK_WDT); nullptr: unbekannt, nichts senden
                      uint32_t heapMin = 0, heapBlockMin = 0, stackMin = 0; };   // Bytes: kleinster freier Heap, kleinster größter Block, kleinste Stack-Reserve aller Tasks; 0 = unbekannt, nichts senden

// Zustand veröffentlichen: nur Änderungen, Ist-Werte und Restzeit gedrosselt. update liefert die neuen Nachrichten.
class StatePublisher {
 public:
  static constexpr size_t FIELDS = 36;
  explicit StatePublisher(const char* prefix) : prefix_(prefix) {}
  void reset();   // nach (Wieder-)Verbindung: beim nächsten update alles neu senden
  size_t update(const SaunaSnapshot& s, const char* plant, const MqttSysInfo& sys, uint32_t nowMs, MqttMsg* out, size_t cap);

 private:
  struct Field { char last[24]; uint32_t lastMs; bool sent; };
  bool emit(size_t idx, const char* name, const char* val, uint32_t minIntervalMs, uint32_t now, MqttMsg* out, size_t cap, size_t& n);
  const char* prefix_;
  Field f_[FIELDS] = {};
};

}  // namespace sauna

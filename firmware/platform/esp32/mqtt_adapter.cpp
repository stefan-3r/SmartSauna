#include "mqtt_adapter.h"
#ifdef MQTT_HOST
#include <Arduino.h>
#include <mqtt_client.h>
#include <Preferences.h>
#include <stdlib.h>
#include "log.h"
#include "mqtt_codec.h"
#include "chip_temp.h"
#include "build_info.h"
#include "net.h"
#include "griffin_tx.h"
#include "nvs_keys.h"
#include "diag.h"
#include <esp_system.h>

#ifndef MQTT_PORT
#define MQTT_PORT 1883
#endif
#ifndef CHIP_TEMP_OFFSET_DEFAULT
#define CHIP_TEMP_OFFSET_DEFAULT -25.5f   // Rückfall, wenn kein Offset in NVS steht (frisch geflasht, NVS gelöscht): Kalibrierung, Rohwert 44,1 bei 18,6 °C (docs/de/mqtt.md)
#endif
#ifndef MQTT_PREFIX
#define MQTT_PREFIX "sauna"
#endif

using namespace sauna;

static const char* resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "POWERON";
    case ESP_RST_EXT: return "EXT";
    case ESP_RST_SW: return "SW";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT_WDT";
    case ESP_RST_TASK_WDT: return "TASK_WDT";
    case ESP_RST_WDT: return "WDT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    case ESP_RST_SDIO: return "SDIO";
    default: return "UNKNOWN";
  }
}

static esp_mqtt_client_handle_t client = nullptr;
static ControlRunner* control = nullptr;
static volatile bool connected = false;
static volatile bool needFull = false;
static volatile bool stopRequested = false;
static char uri[96], willTopic[MQTT_TOPIC_MAX], subTopic[MQTT_TOPIC_MAX], inTopic[MQTT_TOPIC_MAX];
static StatePublisher publisher(MQTT_PREFIX);   // nur im net-Task benutzt
static ChipTemp chip;                            // nur im net-Task benutzt (Messung, Kalibrierung, Veröffentlichung)
static char calTopic[MQTT_TOPIC_MAX];
static volatile bool calPending = false;         // Kalibrierwunsch aus dem MQTT-Task, ausgeführt im net-Task
static volatile float calRef = 0.0f;

static void publish(const MqttMsg& m) {
  if (client && connected) esp_mqtt_client_publish(client, m.topic, m.payload, 0, 0, m.retain ? 1 : 0);   // QoS 0
}

static void onData(esp_mqtt_event_handle_t e) {
  // Nur vollständige Einzelnachrichten. Retained Befehle werden NIE ausgeführt (sonst würde ein alter Befehl bei jeder Verbindung erneut laufen).
  if (e->retain) { Con.printf("# mqtt: retained Nachricht ignoriert\n"); return; }
  if (e->current_data_offset != 0 || e->data_len != e->total_data_len) { Con.printf("# mqtt: fragmentierte Nachricht ignoriert\n"); return; }
  char topic[MQTT_TOPIC_MAX];
  if (e->topic_len <= 0 || (size_t)e->topic_len >= sizeof topic) return;
  memcpy(topic, e->topic, e->topic_len); topic[e->topic_len] = 0;
  DoorValue dv;
  ParseResult dr = parseDoorInput(MQTT_PREFIX, topic, e->data, e->data_len, dv);   // Türsensor aus ioBroker
  if (dr == ParseResult::OK) { ControlMsg m; m.kind = ControlMsg::DOOR_INPUT; m.a = (int)dv; control->post(m); return; }
  if (dr == ParseResult::UNGUELTIG) { Con.printf("# mqtt: in/door ungueltig\n"); return; }   // zählt nicht als Lebenszeichen
  if (strcmp(topic, calTopic) == 0) {   // Kalibrierung des Chip-Temperatursensors: Payload = tatsächliche Chiptemperatur in °C
    char buf[16]; size_t n = e->data_len < sizeof buf - 1 ? e->data_len : sizeof buf - 1;
    memcpy(buf, e->data, n); buf[n] = 0;
    char* end; float v = strtof(buf, &end);
    while (*end == ' ') end++;
    if (end == buf || *end || isnan(v)) { MqttMsg r; snprintf(r.topic, sizeof r.topic, "%s/result", MQTT_PREFIX); strcpy(r.payload, "CALIBRATE_CHIP_TEMP:INVALID"); r.retain = false; publish(r); return; }
    calRef = v; calPending = true;
    return;
  }
  Cmd c;
  ParseResult pr = parseCommand(MQTT_PREFIX, topic, e->data, e->data_len, c);
  MqttMsg res;
  if (pr == ParseResult::OK) {
    ControlMsg m; m.kind = ControlMsg::CMD; m.cmd = c;
    if (!control->post(m)) { buildResult(MQTT_PREFIX, c.type, CmdResult::FALSCHER_ZUSTAND, res); strcpy(res.payload, "QUEUE_FULL"); publish(res); }
    return;   // Ergebnis kommt aus dem control-Task über popResult
  }
  if (pr == ParseResult::IGNORIERT) return;
  buildParseError(MQTT_PREFIX, topic, pr, res);
  Con.printf("# mqtt: Befehl abgelehnt (%s)\n", res.payload);
  publish(res);
}

static void onEvent(void*, esp_event_base_t, int32_t id, void* data) {
  esp_mqtt_event_handle_t e = (esp_mqtt_event_handle_t)data;
  switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED: {
      connected = true; needFull = true;
      esp_mqtt_client_subscribe(client, subTopic, 0);
      esp_mqtt_client_subscribe(client, inTopic, 0);
      MqttMsg on; buildOnline(MQTT_PREFIX, true, on); publish(on);   // erst nach dem Abonnieren: ioBroker sendet den Türzustand sofort auf `online` und die Antwort darf nicht verpuffen
      Con.printf("# mqtt verbunden, Befehle auf %s\n", subTopic);
      break;
    }
    case MQTT_EVENT_DISCONNECTED: connected = false; Con.printf("# mqtt getrennt\n"); break;
    case MQTT_EVENT_DATA: onData(e); break;
    case MQTT_EVENT_ERROR:
      if (e->error_handle && e->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
        int rc = (int)e->error_handle->connect_return_code;
        Con.printf("# mqtt: Broker lehnt ab (Code %d)%s\n", rc, (rc == 4 || rc == 5) ? ", Benutzer/Passwort pruefen, Wiederverbindung gestoppt (bis Neustart)" : "");
        if (rc == 4 || rc == 5) stopRequested = true;   // falsche Zugangsdaten nicht im 5-s-Takt wiederholen (Sperrgefahr)
      } else {
        Con.printf("# mqtt Fehler\n");
      }
      break;
    default: break;
  }
}

void mqttBegin(ControlRunner& ctl) {
  control = &ctl;
  snprintf(uri, sizeof uri, "mqtt://%s:%d", MQTT_HOST, (int)MQTT_PORT);
  MqttMsg off; buildOnline(MQTT_PREFIX, false, off);
  strcpy(willTopic, off.topic);
  snprintf(subTopic, sizeof subTopic, "%s/cmd/#", MQTT_PREFIX);
  snprintf(inTopic, sizeof inTopic, "%s/in/door", MQTT_PREFIX);
  snprintf(calTopic, sizeof calTopic, "%s/cmd/calibrate_chip_temp", MQTT_PREFIX);
  chip.setOffset(CHIP_TEMP_OFFSET_DEFAULT);   // read-only begin scheitert, wenn der Namensraum noch nicht existiert
  { Preferences p; if (p.begin(nvs::NS, true)) { chip.setOffset(p.getFloat(nvs::CHIP_OFFSET, CHIP_TEMP_OFFSET_DEFAULT)); p.end(); } }   // Offset überlebt Neustart
  esp_mqtt_client_config_t cfg = {};
  cfg.broker.address.uri = uri;
  cfg.credentials.client_id = OTA_HOSTNAME;
#ifdef MQTT_USER
  cfg.credentials.username = MQTT_USER;
#endif
#ifdef MQTT_PASSWORD
  cfg.credentials.authentication.password = MQTT_PASSWORD;
#endif
  cfg.session.last_will.topic = willTopic;       // Absturz/Netzausfall: ioBroker sieht "offline"
  cfg.session.last_will.msg = "offline";
  cfg.session.last_will.msg_len = 7;
  cfg.session.last_will.qos = 0;
  cfg.session.last_will.retain = 1;
  cfg.session.keepalive = 30;                    // saubere Sitzung (Standard): keine angestauten Befehle nach Wiederverbindung
  cfg.network.reconnect_timeout_ms = 5000;
  client = esp_mqtt_client_init(&cfg);
  esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, onEvent, nullptr);
  esp_mqtt_client_start(client);
  Con.printf("# mqtt: Broker %s, Prefix '%s'\n", uri, MQTT_PREFIX);
}

const char* mqttStatus() { return connected ? "ja" : "nein"; }

void mqttStop() {   // nur aus dem net-Task (wie mqttLoop), nie aus dem MQTT-Task
  if (!client) return;
  esp_mqtt_client_stop(client);
  esp_mqtt_client_destroy(client);
  client = nullptr; connected = false;
}

void mqttLoop() {
  static uint32_t last = 0;
  if (stopRequested && client) { stopRequested = false; esp_mqtt_client_stop(client); }   // nicht aus dem MQTT-Task heraus stoppen
  static uint32_t lastChip = 0;
  if (millis() - lastChip >= 1000) { lastChip = millis(); chip.sample(temperatureRead()); }   // auch ohne Broker messen
  if (!client || !connected || millis() - last < 200) return;
  last = millis();
  if (calPending) {
    calPending = false;
    MqttMsg r; snprintf(r.topic, sizeof r.topic, "%s/result", MQTT_PREFIX); r.retain = false;
    if (chip.calibrate(calRef)) {
      Preferences p; if (p.begin(nvs::NS, false)) { p.putFloat(nvs::CHIP_OFFSET, chip.offset()); p.end(); }
      snprintf(r.payload, sizeof r.payload, "CALIBRATE_CHIP_TEMP:OK");
      Con.printf("# chiptemp kalibriert: roh %.1f, Referenz %.1f, Offset %.1f\n", (double)chip.raw(), (double)calRef, (double)chip.offset());
    } else strcpy(r.payload, "CALIBRATE_CHIP_TEMP:INVALID");
    publish(r);
  }
  if (needFull) {
    needFull = false; publisher.reset();
    MqttMsg on; buildOnline(MQTT_PREFIX, true, on); publish(on);   // nochmals: die Nachricht direkt nach dem Verbindungsaufbau ging am ioBroker-Broker verloren
  }
  SaunaSnapshot sn; ControlInfo ci;
  control->get(sn, ci);
  // Simulation (DevTools `plant sim`) bleibt für ioBroker unsichtbar: Zustand, Programm und Meldungen kämen sonst als echt an (ein Sim-Lauf bis "bereit"
  // löste sonst Benachrichtigungen und Automationen aus; Subscriber prüfen nicht auf `status/plant`). Das zuletzt veröffentlichte echte (retained) bleibt stehen; Ergebnisse von
  // MQTT-Befehlen gehen weiter hinaus. Zurück am Bus wird alles neu gesendet.
  static bool warSim = false;
  if (ci.sim) {
    warSim = true;
    ControlResultMsg rs;
    while (control->popResult(rs)) { MqttMsg m; buildResult(MQTT_PREFIX, rs.type, rs.result, m); publish(m); }
    return;
  }
  if (warSim) { warSim = false; publisher.reset(); }
  MqttMsg msgs[12];   // klein gehalten (Stack der net-Task); was nicht hineinpasst, geht beim nächsten Durchlauf hinaus
  char ip[16];
  netIp(ip, sizeof ip);
  MqttSysInfo sys{ip, BUILD_REV, netTagSek(), chip.value(), chip.overheat(), resetReasonText(),
                  (uint32_t)esp_get_minimum_free_heap_size(), diag::uiBlockMinBytes(), diag::stackFreeMin()};
  size_t n = publisher.update(sn, plantModeText(ci.sim, true), sys, millis(), msgs, sizeof msgs / sizeof msgs[0]);
  for (size_t i = 0; i < n; i++) publish(msgs[i]);
  ControlResultMsg r;
  while (control->popResult(r)) { MqttMsg m; buildResult(MQTT_PREFIX, r.type, r.result, m); publish(m); }
}
#endif

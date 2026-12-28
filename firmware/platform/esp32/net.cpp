#include "net.h"
#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <WebServer.h>
#include "log.h"
#include "values_json.h"
#include "state_json.h"
#include "config.h"
#if FEATURE_UI
#include "ui_json.h"
#include "webui_sauna.h"
#include "webicon.h"
#endif
#include <ElegantOTA.h>
#include "lvgl_ui.h"
#include "web_origin.h"
#include "secrets.h"
#ifndef NTP_SERVER
#define NTP_SERVER "pool.ntp.org"   // optional in secrets.h: z. B. der lokale Router
#endif
#include "mqtt_adapter.h"
#include "griffin_tx.h"
#include "diag.h"
#include "tx_replay.h"
#include "adc_probe.h"
#if FEATURE_DEVTOOLS
#include "devtools.h"
#endif

static WebServer httpServer(80);
static SharedValues* sharedValues = nullptr;
static ControlRunner* control = nullptr;
#if FEATURE_UI
static UiRunner* uiRunner = nullptr;
#endif

// Zugriff: Seite, Zustand und Bedienung sind ohne Anmeldung offen. Basic Auth schützte nur diesen einen Weg (ioBroker/MQTT
// bedient ohnehin jeder im Heimnetz) und ließ die Startseite im iOS-Webapp-Modus weiß bleiben. Die Außenhülle (Router, Gastnetz getrennt) ist die
// Verteidigung. Geschützt bleiben OTA (/update, ElegantOTA, Benutzer "sauna", OTA_PASSWORD), /pin/reset und die DevTools-Routen (Log, /cmd, /analyse).
// Gegen fremde Webseiten im Browser: POST nur ohne Origin (curl, Skripte) oder mit Origin = Host (eigene Seite); sonst 403.
static bool originOk() {
  if (httpServer.method() == HTTP_GET) return true;
  return originAllowed(httpServer.header("Origin").c_str(), httpServer.hostHeader().c_str());
}
static bool authOk() {
  if (originOk()) return true;
  httpServer.send(403, "text/plain", "forbidden (origin)\n");
  return false;
}
static bool authAdmin() {
  if (httpServer.authenticate("sauna", OTA_PASSWORD)) return true;
  httpServer.requestAuthentication();
  return false;
}
#if FEATURE_DEVTOOLS
static bool isAdminNow() { return true; }
#endif

// JSON-Antwort ohne String: build(JsonWriter&) schreibt, der Writer gibt stückweise an den Client (chunked). Spart die Heap-Anforderung am Stück und die Kopie beim Senden.
// Erst in einen festen Puffer sammeln: passt die Antwort (typisch 300-1000 B), geht sie mit Content-Length in einem Zug raus, ohne
// Heap. Nur bei Übergröße chunked in Stücken (Chunked-Framing mit kleinen Schreibvorgängen kostet 100-200 ms je Abruf).
// Der Puffer gehört dem net-Task (der WebServer arbeitet einfädig).
static char jsonBuf[1536];
template <class F> static void sendJson(F&& build) {
  JsonWriter w(nullptr, nullptr, jsonBuf, sizeof jsonBuf, true);
  build(w);
  if (!w.overflowed()) {
    httpServer.setContentLength(w.size());
    httpServer.send(200, "application/json", "");
    httpServer.sendContent(jsonBuf, w.size());
    return;
  }
  httpServer.setContentLength(CONTENT_LENGTH_UNKNOWN);
  httpServer.send(200, "application/json", "");
  JsonWriter c([](void*, const char* d, size_t n) { httpServer.sendContent(d, n); }, nullptr, jsonBuf, sizeof jsonBuf);
  build(c);
  httpServer.sendContent("");   // Ende der chunked-Antwort
}

// GET /werte (Busdaten) und /state (Steuerung), JSON. Analyzer-Routen (/, /log, /cmd) kommen aus devtools/ und nur mit FEATURE_DEVTOOLS.
static void setupRoutes() {
  httpServer.on("/werte", HTTP_GET, []() {
    if (!authOk()) return;
    sauna::SaunaSnapshot sn; ControlInfo ci;
    control->get(sn, ci);
    sendJson([&](JsonWriter& w) {
      w.begin(); valuesFields(w, sharedValues->get(), millis());
      w.str("tuer", tuerText(sn));   // Tür der Steuerung anhängen (Analyse-Seite)
      w.end();
    });
  });
#if FEATURE_UI
  // Sauna-Seite (Web-Frontend, gleiche Logik und Gestaltung wie das Display). offen (siehe Zugriff oben).
  httpServer.on("/", HTTP_GET, []() {
    if (!authOk()) return;
    httpServer.sendHeader("Cache-Control", "no-cache");   // nach einem Update nie die alte Seite zeigen
    httpServer.send_P(200, "text/html; charset=utf-8", SAUNA_HTML);
  });
  // Icons (Favicon, Apple-Touch-Icon): ohne Anmeldung, weil Safari sie beim Ablegen auf dem Home-Bildschirm ohne Zugangsdaten holt
  httpServer.on("/favicon.svg", HTTP_GET, []() { httpServer.sendHeader("Cache-Control", "max-age=86400"); httpServer.send_P(200, "image/svg+xml", ICON_SVG); });
  httpServer.on("/apple-touch-icon.png", HTTP_GET, []() { httpServer.sendHeader("Cache-Control", "max-age=86400"); httpServer.send_P(200, "image/png", (PGM_P)ICON_PNG, sizeof(ICON_PNG)); });
  httpServer.on("/ui", HTTP_GET, []() {
    if (!authOk()) return;
    sauna::UiModel m; uiRunner->getWebModel(m);
    sauna::SaunaSnapshot sn; ControlInfo ci; control->get(sn, ci);
    sendJson([&](JsonWriter& w) { w.begin(); uiFields(w, m, plantModeText(ci.sim), true, FEATURE_DEVTOOLS != 0); w.end(); });
  });
  httpServer.on("/ui/event", HTTP_POST, []() {
    if (!authOk()) return;
    String b = httpServer.arg("plain"); b.trim();
    char key[16] = ""; int n = 1;
    if (b.length() > 24 || sscanf(b.c_str(), "%15s %d", key, &n) < 1 || !uiRunner->postKey(key, n, UiTarget::WEB, false)) { httpServer.send(400, "text/plain", "bad request\n"); return; }
    httpServer.send(200, "text/plain", "ok\n");
  });
  // Kindersicherung: Code vergessen (mit Anmeldung wie OTA; scripts/fw.py pinreset)
  httpServer.on("/pin/reset", HTTP_POST, []() {
    if (!authOk() || !authAdmin()) return;
    uiRunner->pinReset();
    httpServer.send(200, "text/plain", "ok\n");
  });
#endif
  // Heizmodell für die Vorhersage an/aus (Body an|aus, persistent in NVS)
  httpServer.on("/modell", HTTP_POST, []() {
    if (!authOk()) return;
    String b = httpServer.arg("plain"); b.trim();
    if (b != "an" && b != "aus") { httpServer.send(400, "text/plain", "bad request (an|aus)\n"); return; }
    ControlMsg m; m.kind = ControlMsg::CMD; m.cmd = sauna::Cmd::modell(b == "an", sauna::Source::WEB);
    if (!control->post(m)) { httpServer.send(503, "text/plain", "busy\n"); return; }
    Con.printf("# modell: %s per HTTP\n", b.c_str());
    httpServer.send(200, "text/plain", "ok\n");
  });
  httpServer.on("/state", HTTP_GET, []() {
    if (!authOk()) return;
    sauna::SaunaSnapshot sn; ControlInfo ci;
    control->get(sn, ci);
    sendJson([&](JsonWriter& w) {
      w.begin(); stateFields(w, sn, plantModeText(ci.sim), ci.speed, ci.suppressed);
      w.unum("heap_frei", ESP.getFreeHeap()); w.unum("heap_max", ESP.getMaxAllocHeap()); w.unum("heap_min", ESP.getMinFreeHeap());   // Speicher-Telemetrie (OTA-Diagnose)
      diag::appendJson(w);
      w.end();
    });
  });
#if FEATURE_LIVE
  // Schreibmodus: GET /live Status, POST /live mit Body an|aus. Nie persistent: nach jedem Neustart wieder aus.
  httpServer.on("/live", HTTP_GET, []() {
    if (!authOk()) return;
    char st[160]; griffinTx().statusText(st, sizeof st);
    httpServer.send(200, "text/plain", String(st) + "\n");
  });
  httpServer.on("/live", HTTP_POST, []() {
    if (!authOk()) return;
    String b = httpServer.arg("plain"); b.trim();
    if (b != "an" && b != "aus") { httpServer.send(400, "text/plain", "bad request (an|aus)\n"); return; }
    if (b == "an" && txReplayBusy()) { httpServer.send(409, "text/plain", "tx-Ablauf aktiv\n"); return; }
    liveRequest(b == "an");
    Con.printf("# live: %s per HTTP\n", b.c_str());
    httpServer.send(200, "text/plain", "ok\n");
  });
#endif
#if FEATURE_DEVTOOLS
  devtoolsRegisterRoutes(httpServer, authAdmin, isAdminNow);
#endif
}

static String cleanSsid(const String& in) {
  String o;
  for (size_t i = 0; i < in.length(); i++) o += (in[i] >= 0x20 && in[i] <= 0x7E && in[i] != '\\' && in[i] != '"') ? in[i] : '?';
  return o;
}
static bool scanPending = false;
static uint32_t lastStatusMs = 0;

// Zeitzone und SNTP; die Uhrzeit dient Log-Stempeln, "bereit ca. hh:mm" und dem Zeitstart.
static void startSntp() { configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", NTP_SERVER, "europe.pool.ntp.org"); }

static void wifiEvent(arduino_event_id_t ev, arduino_event_info_t info) {
  switch (ev) {
    case ARDUINO_EVENT_WIFI_STA_CONNECTED:
      Con.printf("# WLAN verbunden mit '%s', Kanal %u\n",
                    (const char*)info.wifi_sta_connected.ssid, info.wifi_sta_connected.channel);
      break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      Con.printf("# WLAN IP: %s\n", WiFi.localIP().toString().c_str());
      startSntp();
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      Con.printf("# WLAN getrennt, Grund %u\n", info.wifi_sta_disconnected.reason);
      break;
    default: break;
  }
}

void netOtaPrepare(const char* grund) {
  uint32_t vor = ESP.getFreeHeap(), vorMax = ESP.getMaxAllocHeap();
  lvglUiOta(true);
  if (FEATURE_DISPLAY) delay(200);   // ui-Task zeichnet, bevor der Upload das Flash beschreibt
  mqttStop();
  adcProbeRelease();
  Con.printf("# OTA-Vorbereitung (%s): Heap frei %u -> %u B (vorher größter Block %u B), Log-Puffer wird freigegeben\n", grund, (unsigned)vor,
             (unsigned)ESP.getFreeHeap(), (unsigned)vorMax);
#if FEATURE_DEVTOOLS
  Con.release();   // zuletzt: gibt ca. 40 KB frei, das Log ist danach leer
#endif
}

void netBegin(SharedValues& values, ControlRunner& ctl, UiRunner* ui) {
  sharedValues = &values;
  control = &ctl;
#if FEATURE_UI
  uiRunner = ui;
#else
  (void)ui;
#endif
  WiFi.onEvent(wifiEvent);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(OTA_HOSTNAME);
  WiFi.setAutoReconnect(true);
  startSntp();   // blockiert nicht, holt die Zeit nach der Verbindung
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);   // nicht blockierend: der Busempfang läuft sofort
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() { netOtaPrepare("ArduinoOTA"); });
  ArduinoOTA.onEnd([]() { Con.printf("# OTA fertig, Neustart\n"); });
  ArduinoOTA.onError([](ota_error_t e) { lvglUiOta(false); Con.printf("# OTA-Fehler %u\n", e); });
  ArduinoOTA.begin();
  // HTTP-OTA (ElegantOTA): Benutzer "sauna", Passwort = OTA_PASSWORD (Basic Auth)
  ElegantOTA.begin(&httpServer, "sauna", OTA_PASSWORD);
  ElegantOTA.onStart([]() { netOtaPrepare("HTTP-OTA"); });
  ElegantOTA.onEnd([](bool ok) { if (!ok) lvglUiOta(false); Con.printf("# HTTP-OTA %s\n", ok ? "fertig" : "FEHLER"); });
  setupRoutes();
  static const char* hdrs[] = {"Origin"};
  httpServer.collectHeaders(hdrs, 1);
  httpServer.begin();
  Con.printf("# WLAN-Start: SSID '%s', Hostname '%s'\n", WIFI_SSID, OTA_HOSTNAME);
  WiFi.scanNetworks(true);   // asynchron, blockiert den Busempfang nicht
  scanPending = true;
}

static void tagSekUpdate();
static void wifiInfoUpdate();
void netLoop() {
  tagSekUpdate();
  wifiInfoUpdate();
  ArduinoOTA.handle();
  httpServer.handleClient();
  ElegantOTA.loop();
  if (scanPending) {
    int n = WiFi.scanComplete();
    if (n >= 0) {
      Con.printf("# WLAN-Scan: %d Netze\n", n);
      for (int i = 0; i < n; i++)
        Con.printf("#   '%s' Kanal %d RSSI %d\n", cleanSsid(WiFi.SSID(i)).c_str(), (int)WiFi.channel(i), (int)WiFi.RSSI(i));
      WiFi.scanDelete();
      scanPending = false;
    }
  }
  if (millis() - lastStatusMs >= 5000 && !netConnected()) {
    lastStatusMs = millis();
    Con.printf("# WLAN-Status %d (nicht verbunden)\n", (int)WiFi.status());
  }
}
bool netConnected() { return WiFi.status() == WL_CONNECTED; }
// RSSI und IP liest nur der net-Task (alle 5 s) aus dem WLAN-Treiber; andere Tasks (ui 20 Hz, MQTT) bekommen die Kopie.
// Vorher fragte der ui-Task 20-mal je Sekunde den Treiber und legte jedes Mal einen String an.
static portMUX_TYPE wifiMux = portMUX_INITIALIZER_UNLOCKED;
static volatile int rssiCache = 0;
static char ipCache[16] = "";
static void wifiInfoUpdate() {
  static uint32_t last = 0;
  static bool first = true;
  if (!first && millis() - last < 5000) return;
  first = false; last = millis();
  bool c = netConnected();
  int r = c ? WiFi.RSSI() : 0;
  char ip[16] = "";
  if (c) { IPAddress a = WiFi.localIP(); snprintf(ip, sizeof ip, "%u.%u.%u.%u", a[0], a[1], a[2], a[3]); }
  portENTER_CRITICAL(&wifiMux); rssiCache = r; memcpy(ipCache, ip, sizeof ip); portEXIT_CRITICAL(&wifiMux);
}
int netRssi() { return rssiCache; }
// Die Uhrzeit wird nur im net-Task (8 KB Stack) berechnet: localtime_r braucht mehr Stack, als der control-Task (4 KB) übrig hat.
static volatile uint32_t tagSekCache = 0xFFFFFFFFu;
uint32_t netTagSek() { return tagSekCache; }
static void tagSekUpdate() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  time_t t = time(nullptr);
  if (t < 1700000000) { tagSekCache = 0xFFFFFFFFu; return; }   // SNTP noch nicht synchron
  struct tm lt; localtime_r(&t, &lt);
  tagSekCache = (uint32_t)lt.tm_hour * 3600u + (uint32_t)lt.tm_min * 60u + (uint32_t)lt.tm_sec;
}

void netIp(char* buf, size_t n) {
  if (n == 0) return;
  char ip[16];
  portENTER_CRITICAL(&wifiMux); memcpy(ip, ipCache, sizeof ip); portEXIT_CRITICAL(&wifiMux);
  snprintf(buf, n, "%s", ip);
}

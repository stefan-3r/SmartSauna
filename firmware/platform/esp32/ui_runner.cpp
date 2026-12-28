#include "config.h"
#if FEATURE_UI
#include "ui_runner.h"
#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include <stddef.h>
#include "log.h"
#include "net.h"
#include "mqtt_adapter.h"
#include "ui_text.h"
#include "build_info.h"
#include "nvs_keys.h"
#include "diag.h"

using namespace sauna;

void UiRunner::begin(ControlRunner& control) {
  control_ = &control;
  q_ = xQueueCreate(32, sizeof(Item));
  Config c = control.getConfig();
  disp_.setConfig(c, 0);
  web_.setConfig(c, 0);
  web_.setNeverSleep(true);   // die Web-Seite schläft nie; ihre Einstellungen sind die des Displays
  UiSettings s;
  Preferences p;
  p.begin(nvs::NS, true);
  pin_.load(p.getUShort(nvs::PIN, PinLock::AUS), p.getUChar(nvs::PIN_FEHLER, 0), millis());
  pin_.setStore(this);
  disp_.setPinLock(&pin_); web_.setPinLock(&pin_);
  const size_t len = p.getBytesLength(nvs::UI_SETTINGS);
  if (len == sizeof s || len == offsetof(UiSettings, uhr)) p.getBytes(nvs::UI_SETTINGS, &s, len);   // kürzer: gespeichert ohne die Uhr
  p.end();
  disp_.settings() = web_.settings() = saved_ = s;
}

void UiRunner::savePin(uint16_t code, uint8_t fehler) {
  Preferences p;
  p.begin(nvs::NS, false);
  p.putUShort(nvs::PIN, code);
  p.putUChar(nvs::PIN_FEHLER, fehler);
  p.end();
}

static bool same(const UiSettings& a, const UiSettings& b) { return !memcmp(&a, &b, sizeof a); }

void UiRunner::syncSettings() {
  UiSettings& d = disp_.settings();
  UiSettings& w = web_.settings();
  if (same(d, saved_) && same(w, saved_)) return;
  if (same(d, saved_)) d = w; else w = d;   // wer sich geändert hat, gewinnt
  saved_ = d;
  Preferences p;
  p.begin(nvs::NS, false);
  p.putBytes(nvs::UI_SETTINGS, &saved_, sizeof saved_);
  p.end();
}

bool UiRunner::post(const UiEvent& e, UiTarget t) { Item it{e, t}; return q_ && xQueueSend(q_, &it, 0) == pdTRUE; }

bool UiRunner::postKey(const char* key, int n, UiTarget t, bool allowShow) {
  int found = -1;
  for (int i = 0; i < UI_EVENT_TYPES; i++) if (!strcmp(key, uiEventName((UiEventType)i))) found = i;
  if (found < 0) return false;
  UiEventType type = (UiEventType)found;
  if ((type == UiEventType::SHOW && !allowShow) || n < 0 || n > 200) return false;
  UiEvent e; e.type = type;
  if (type == UiEventType::ITEM || type == UiEventType::STATUS || type == UiEventType::SOLL || type == UiEventType::ZEIT || type == UiEventType::PIN) { e.index = n; n = 1; }
  else if (type != UiEventType::PLUS && type != UiEventType::MINUS) n = 1;
  for (int i = 0; i < n; i++) if (!post(e, t)) return false;
  return true;
}

void UiRunner::getPanelModel(UiModel& m) { portENTER_CRITICAL(&mux_); m = panelModel_; portEXIT_CRITICAL(&mux_); }

void UiRunner::getWebModel(UiModel& m) { portENTER_CRITICAL(&mux_); m = webModel_; portEXIT_CRITICAL(&mux_); }

void UiRunner::submit(const Cmd& c) {
  ControlMsg m; m.kind = ControlMsg::CMD; m.cmd = c;
  if (!control_->post(m)) Con.printf("# ui: Befehl verworfen (Warteschlange voll)\n");
}

void UiRunner::applyConfig(const Config& c) {
  ControlMsg m; m.kind = ControlMsg::SET_CONFIG; m.cfg = c;
  if (!control_->post(m)) Con.printf("# ui: Konfiguration verworfen (Warteschlange voll)\n");
}

void UiRunner::tick() {
  uint32_t now = millis();
  if (restartAt_ && (int32_t)(now - restartAt_) >= 0) { Con.printf("# ui: Neustart auf Wunsch (Systemmenü)\n"); delay(100); ESP.restart(); }
  diag::uiStage = 1;
  SaunaSnapshot sn; ControlInfo ci;
  control_->get(sn, ci);
  Config cfg = control_->getConfig();
  diag::uiStage = 2;
  bool wlan = netConnected();
  bool mqttOn = strcmp(mqttStatus(), "aus") != 0, mqttOk = strcmp(mqttStatus(), "ja") == 0;
  SystemInfo si;
  netIp(si.ip, sizeof si.ip);
  snprintf(si.firmware, sizeof si.firmware, "%s", FW_VERSION);
  si.sim = ci.sim;
  si.rssi = wlan ? (int16_t)netRssi() : 0;
  diag::uiStage = 3;
  for (UiController* u : {&disp_, &web_}) {
    u->setConnectivity(wlan, mqttOn, mqttOk);
    u->setSystemInfo(si);
    u->setUhr(netTagSek());
    u->setConfig(cfg, now);
    u->setSnapshot(sn, now);
  }
  if (pinReset_) { pinReset_ = false; pin_.loeschen(); Con.printf("# pin: Kindersicherung zurückgesetzt\n"); }
  diag::uiStage = 4;
  bool show = false;
  Item it;
  while (q_ && xQueueReceive(q_, &it, 0) == pdTRUE) {
    if (it.e.type == UiEventType::SHOW) show = true;
    UiController& u = it.t == UiTarget::WEB ? web_ : disp_;
    UiScreen vor = u.model().screen;
    u.onEvent(it.e, now);
    if (it.e.type != UiEventType::TOUCH && it.e.type != UiEventType::SHOW) {   // Diagnose: kam der Tipp an, was hat er bewirkt?
      Con.printf("# ui %s: %s %d auf %s -> %s (fehler=%u)\n", it.t == UiTarget::WEB ? "web" : "panel", uiEventName(it.e.type), it.e.type == UiEventType::PIN ? -1 : it.e.index, uiScreenName(vor),
                 uiScreenName(u.model().screen), sn.fehler);
    }
  }
  diag::uiStage = 5;
  ControlResultMsg r;
  while (control_->popUiResult(r)) (r.source == Source::WEB ? web_ : disp_).onCmdResult(r.type, r.result, now);
  diag::uiStage = 6;
  syncSettings();
  diag::uiStage = 7;
  disp_.tick(now); web_.tick(now);
  diag::uiStage = 8;
  const UiModel& m = disp_.model();
  if (m.backlight != lastBl_) { lastBl_ = m.backlight; Con.printf("# ui licht=%u%%%s\n", m.backlight, m.uhr ? " (Uhr)" : m.sleeping ? " (Display aus)" : ""); }
  if (show) {
    static char buf[900];
    renderText(m, buf, sizeof buf);
    Con.printf("%s", buf);
  }
  diag::uiStage = 9;
  portENTER_CRITICAL(&mux_); webModel_ = web_.model(); panelModel_ = disp_.model(); portEXIT_CRITICAL(&mux_);
  panelGesperrt_ = disp_.tastenGesperrt();
}
#endif   // FEATURE_UI

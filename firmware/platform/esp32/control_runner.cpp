#include "control_runner.h"
#include <Arduino.h>
#include "log.h"
#include <string.h>
#include "names.h"
#include "state_json.h"
#include "griffin_tx.h"
uint32_t netTagSek();   // net.cpp (net.h bindet diesen Header ein)

using namespace sauna;

ControlRunner::ControlRunner() : ctl_(plant_, sensors_, guard_) { plant_.target = &griffin_; }

void ControlRunner::begin(SharedValues& values) {
  values_ = &values;
#if FEATURE_LIVE
  griffin_.setSink(&griffinTx());   // Soll an den Schreibweg; gesendet wird erst nach `live an`
#endif
  q_ = xQueueCreate(8, sizeof(ControlMsg));
  rq_ = xQueueCreate(8, sizeof(ControlResultMsg));
  uiq_ = xQueueCreate(8, sizeof(ControlResultMsg));
  storage_.begin();
#if DOOR_SENSOR_PIN >= 0
  pinMode(DOOR_SENSOR_PIN, DOOR_SENSOR_PULLUP ? INPUT_PULLUP : INPUT);
#endif
  lastReal_ = millis();
  vnow_ = lastReal_;
  griffin_.update(values_->get(), lastReal_);
  { Config c; if (storage_.loadConfig(c)) { c.begrenze(); ctl_.config() = c; Con.printf("# ctl: Programmwerte aus NVS geladen\n"); } pubCfg_ = ctl_.config(); }
  ctl_.begin(vnow_);
  logState(true);
}

bool ControlRunner::popResult(ControlResultMsg& r) { return rq_ && xQueueReceive(rq_, &r, 0) == pdTRUE; }
bool ControlRunner::popUiResult(ControlResultMsg& r) { return uiq_ && xQueueReceive(uiq_, &r, 0) == pdTRUE; }
Config ControlRunner::getConfig() { portENTER_CRITICAL(&mux_); Config c = pubCfg_; portEXIT_CRITICAL(&mux_); return c; }

bool ControlRunner::post(const ControlMsg& m) { return q_ && xQueueSend(q_, &m, 0) == pdTRUE; }

void ControlRunner::get(SaunaSnapshot& s, ControlInfo& i) {
  portENTER_CRITICAL(&mux_); s = pub_; i = info_; portEXIT_CRITICAL(&mux_);
}

void ControlRunner::logState(bool force) {
  const SaunaSnapshot& s = ctl_.snapshot();
  const char* tuer = tuerText(s);
  if (!force && s.state == lastState_ && s.fehler == lastErr_ && tuer == lastTuer_) return;
  lastState_ = s.state; lastErr_ = s.fehler; lastTuer_ = tuer;
  Con.printf("# ctl state=%s prog=%s tist=%.1f hist=%.0f rest=%lus ungel=%d fehler=%u tuer=%s plant=%s\n", name(s.state), name(s.program),
             (double)s.tIst, (double)s.hIst, (unsigned long)s.restSek, s.ungeluefet ? 1 : 0, s.fehler, tuer, plantModeText(simActive_));
}

void ControlRunner::handle(const ControlMsg& m) {
  if (m.kind == ControlMsg::SET_CONFIG) {
    if (memcmp(&ctl_.config(), &m.cfg, sizeof m.cfg) != 0) {   // nur bei Änderung speichern (Flash-Verschleiß)
      ctl_.config() = m.cfg;
      storage_.saveConfig(m.cfg);
      portENTER_CRITICAL(&mux_); pubCfg_ = m.cfg; portEXIT_CRITICAL(&mux_);
      Con.printf("# ctl: Konfiguration gespeichert\n");
    }
    return;
  }
  if (m.kind == ControlMsg::CMD) {
    CmdResult r = ctl_.submit(m.cmd, vnow_);
    Con.printf("# ctl cmd %s -> %s%s\n", name(m.cmd.type), name(r), m.cmd.source == Source::MQTT ? " (mqtt)" : "");
    ControlResultMsg rm{m.cmd.type, r, m.cmd.source};
    if (m.cmd.source == Source::MQTT && rq_) xQueueSend(rq_, &rm, 0);
    if ((m.cmd.source == Source::TOUCH || m.cmd.source == Source::WEB) && uiq_) xQueueSend(uiq_, &rm, 0);
    return;
  }
  if (m.kind == ControlMsg::DOOR_INPUT) {
    if (DOOR_SENSOR_PIN >= 0) return;   // Reed am GPIO hat Vorrang vor MQTT
    sensors_.input.set((sauna::DoorValue)m.a, millis());
    return;
  }
#if FEATURE_DEVTOOLS
  bool simOnly = m.kind == ControlMsg::SIM_WATER || m.kind == ControlMsg::SIM_BUS || m.kind == ControlMsg::SIM_SPEED || m.kind == ControlMsg::SIM_RESET;
  if (simOnly && !simActive_) { Con.printf("# sim: nur nach 'plant sim'\n"); return; }
  switch (m.kind) {
    case ControlMsg::PLANT_BUS:
    case ControlMsg::PLANT_SIM: {
      bool toSim = m.kind == ControlMsg::PLANT_SIM;
      if (toSim) liveRequest(false);   // Sim und echter Schreibweg schließen sich aus
      simActive_ = toSim;
      plant_.target = toSim ? static_cast<IPlant*>(&sim_) : static_cast<IPlant*>(&griffin_);
      if (!toSim) { speed_ = 1; sensors_.simDoor = false; sensors_.present = DOOR_SENSOR_MQTT != 0 || DOOR_SENSOR_PIN >= 0; }
      guard_.setBlocked(toSim);   // Simulation speichert nichts vom Controller-Zustand
      ctl_.reset(vnow_);
      ctl_.ladeGespeichertes();        // in beide Richtungen: Merker, Gang und gelernte Zeiten wieder wie gespeichert
      Con.printf("# ctl plant=%s%s\n", plantModeText(toSim), toSim ? " (speichert nichts)" : "");
      break;
    }
    case ControlMsg::SET_GANG: ctl_.setLetzterGang((uint8_t)m.a); Con.printf("# ctl gang=%d (1 Heiß, 2 Feucht; hervorgehoben wird das andere)\n", m.a); break;
    case ControlMsg::ETA_INFO: {
      const EtaModel& e = ctl_.etaModel();
      Con.printf("# ctl eta: Heiß-Temperatur n=%u %.1f s/K | Feucht-Temperatur n=%u %.1f s/K | Feuchte n=%u %.1f s/%%\n", e.n[0], (double)e.sek[0], e.n[1], (double)e.sek[1], e.n[2], (double)e.sek[2]);
      break;
    }
    case ControlMsg::ETA_RESET: ctl_.etaZuruecksetzen(m.a); Con.printf("# ctl eta zurückgesetzt (%s)\n", m.a < 0 ? "alle" : m.a == 0 ? "Heiß-Temperatur" : m.a == 1 ? "Feucht-Temperatur" : "Feuchte"); break;
    case ControlMsg::SIM_DOOR: sensors_.simDoor = true; sensors_.present = m.a != 0; sensors_.open = m.a == 2; sensors_.known = m.a != 3; Con.printf("# sim tuer=%s\n", m.a == 0 ? "kein sensor" : m.a == 3 ? "unbekannt" : m.a == 2 ? "offen" : "zu"); break;
    case ControlMsg::SIM_WATER: sim_.waterEmpty = m.a != 0; Con.printf("# sim wasser_leer=%d\n", m.a != 0); break;
    case ControlMsg::SIM_BUS: sim_.busUp = m.a != 0; Con.printf("# sim bus=%d\n", m.a != 0); break;
    case ControlMsg::SIM_SPEED: speed_ = (uint8_t)constrain(m.a, 1, 60); Con.printf("# sim zeitraffer=%u\n", speed_); break;
    case ControlMsg::SIM_RESET: sim_.t = sim_.tAmb; sim_.h = sim_.hAmb; Con.printf("# sim zurueckgesetzt\n"); break;
    default: break;
  }
#else
  (void)m;
#endif
}

void ControlRunner::tick() {
  uint32_t real = millis();
  uint32_t dtReal = real - lastReal_;
  lastReal_ = real;
  uint32_t dt = simActive_ ? dtReal * speed_ : dtReal;   // Zeitraffer nur in Sim; echte Anlage immer Echtzeit
  vnow_ += dt;

  ControlMsg m;
  while (q_ && xQueueReceive(q_, &m, 0) == pdTRUE) handle(m);
#if DOOR_SENSOR_PIN >= 0
  { sauna::DoorValue dv = sensors_.reed.feed(digitalRead(DOOR_SENSOR_PIN) == DOOR_SENSOR_CLOSED_LEVEL, real); sensors_.input.set(dv, real); }   // set je Takt: Lebenszeichen für known
#endif

#if FEATURE_DEVTOOLS
  if (simActive_) sim_.advance(dt);
#endif
  if (!simActive_) griffin_.update(values_->get(), real);   // Zeitstempel der Werte sind millis, nicht der virtuellen Zeit
  ctl_.setTagSek(simActive_ ? sauna::SaunaController::NO_TIME : netTagSek());   // Zeitstart nur mit der echten Uhr (SNTP), nie in der Simulation
  ctl_.tick(vnow_);
  logState(false);

  portENTER_CRITICAL(&mux_);
  pub_ = ctl_.snapshot();
  { uint32_t t = netTagSek(); pub_.uhrMin = t == 0xFFFFFFFFu ? 0xFFFF : (uint16_t)(t / 60); }   // Uhrzeit nur für die Anzeige "bereit ca." (SNTP)
  info_.sim = simActive_; info_.speed = speed_; info_.suppressed = griffin_.suppressedCommands();
  portEXIT_CRITICAL(&mux_);
}

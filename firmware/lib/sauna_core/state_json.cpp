#include "state_json.h"
#include "api_names.h"
#include "viewmodel.h"
using namespace sauna;

const char* tuerText(const SaunaSnapshot& s) {
  return !s.tuerSensor ? "kein_sensor" : !s.tuerBekannt ? "unbekannt" : s.tuerOffen ? "offen" : "zu";
}

static void uhr(JsonWriter& w, const char* k, uint32_t min, bool gueltig) {
  char b[8] = "--";
  if (gueltig) snprintf(b, sizeof b, "%02u:%02u", (unsigned)(min / 60 % 24), (unsigned)(min % 60));
  w.str(k, b);
}

void stateFields(JsonWriter& w, const SaunaSnapshot& n, const char* plant, uint32_t tagSek, uint8_t speed, uint32_t suppressed) {
  const bool eta = n.etaModell && n.state == State::AUFHEIZEN && n.etaSek != 0xFFFFFFFFu;
  w.unum("seq", n.seq);
  w.objectField("status");
  w.str("state", apiName(n.state)); w.str("program", apiName(n.program)); w.flag("ventilation_pending", n.ungeluefet);
  w.str("plant", plant); w.str("sync", apiName(n.sync)); w.flag("eta_model", n.modellAktiv);
  uhr(w, "ready_at", eta && tagSek != 0xFFFFFFFFu ? (tagSek + n.etaSek + 30) / 60 : 0, eta && tagSek != 0xFFFFFFFFu);
  w.endObject();
  w.objectField("climate");
  w.flt("temperature_actual", n.tIst, 1); w.flt("humidity_actual", n.hIst, 0);
  w.flt("temperature_target", n.tSoll, 0); w.flt("humidity_target", n.hSoll, 0);
  w.endObject();
  w.objectField("timer");
  w.str("kind", apiTimerKind(n.state)); w.unum("remaining_seconds", n.restSek);
  { char t[8]; formatHM(t, sizeof t, n.restSek); w.str("remaining_time", n.state == State::AUS ? "--" : t); }
  w.unum("eta_minutes", eta ? (n.etaSek + 59) / 60 : 0);
  w.endObject();
  w.objectField("output");
  w.flag("heater", n.ofen); w.flag("steamer", n.verdampfer);
  if (HAS_FAN) w.flag("fan", n.luefter);
  if (HAS_LIGHT) w.flag("light", n.licht);
  w.endObject();
  w.objectField("safety");
  if (n.tuerSensor && n.tuerBekannt) w.flag("door_open", n.tuerOffen); else w.null("door_open");
  w.flag("water_empty", (n.fehler & ERR_WASSER) != 0); w.flag("bus_ok", (n.fehler & ERR_BUS) == 0); w.flag("idle_shutdown", n.leerlaufAus);
  w.endObject();
  w.objectField("schedule");
  w.flag("enabled", n.zeitAn); uhr(w, "time", n.zeitMin, true); w.str("program", apiZeitProg(n.zeitProg));
  uhr(w, "start_at", n.zeitStartMin, n.zeitAn && n.zeitStartMin != 0xFFFF); w.flag("auto_started", n.zeitAuto); w.str("result", apiZeitErg(n.zeitErg));
  w.endObject();
  w.objectField("debug");   // nicht Teil des MQTT-Vertrags
  w.unum("speed", speed); w.unum("suppressed", suppressed); w.unum("eta_laeufe", n.etaLaeufe); w.flag("eta_modell", n.etaModell);
  if (n.etaSek == 0xFFFFFFFFu) w.null("eta_s"); else w.unum("eta_s", n.etaSek);
  w.endObject();
}

#include "mqtt_codec.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "names.h"
#include "viewmodel.h"

namespace sauna {

// Englische Namen für alles, was über MQTT geht (Zustand, Programm, Ergebnis). Intern/Log/Web-UI bleiben bei names.h (deutsch).
static const char* mState(State v) {
  switch (v) {
    case State::AUS: return "OFF";
    case State::WARTET_AUF_LUEFTUNG: return "WAITING_FOR_VENTILATION";
    case State::AUFHEIZEN: return "HEATING_UP";
    case State::BETRIEBSBEREIT: return "READY";
    case State::LUEFTEN_NACHHEIZEN: return "VENTILATING_REHEATING";
  }
  return "?";
}
static const char* mProgram(Program v) {
  switch (v) { case Program::HEISS: return "HOT"; case Program::FEUCHT: return "HUMID"; case Program::FREI: return "CUSTOM"; default: return "NONE"; }
}
static const char* mTimerKind(State v) {
  switch (v) {
    case State::AUFHEIZEN: case State::BETRIEBSBEREIT: return "RUNTIME";
    case State::WARTET_AUF_LUEFTUNG: return "WAIT_TIMER";
    case State::LUEFTEN_NACHHEIZEN: return "VENTILATION";
    default: return "NONE";
  }
}
static const char* mCmd(CmdType v) {
  switch (v) {
    case CmdType::START: return "START"; case CmdType::AUS: return "STOP"; case CmdType::JETZT_LUEFTEN: return "VENTILATE_NOW";
    case CmdType::UEBERSPRINGEN: return "SKIP_VENTILATION"; case CmdType::LUEFTEN_ABBRECHEN: return "CANCEL_VENTILATION";
    case CmdType::SET_RESTZEIT: return "SET_REMAINING_MINUTES"; case CmdType::SET_ZIELE: return "SET_TARGETS";
    case CmdType::SET_TEMPERATUR: return "SET_TEMPERATURE"; case CmdType::SET_FEUCHTE: return "SET_HUMIDITY"; case CmdType::WASSER_GEFUELLT: return "WATER_REFILLED"; case CmdType::SET_MODELL: return "SET_ETA_MODEL";
    case CmdType::ZEIT_AN: return "SET_SCHEDULE_ENABLED"; case CmdType::ZEIT_UHR: return "SET_SCHEDULE_TIME"; case CmdType::ZEIT_PROG: return "SET_SCHEDULE_PROGRAM";
  }
  return "?";
}
static const char* mResult(CmdResult v) {
  switch (v) {
    case CmdResult::OK: return "OK"; case CmdResult::FALSCHER_ZUSTAND: return "WRONG_STATE"; case CmdResult::TUER_OFFEN: return "DOOR_OPEN"; case CmdResult::TUER_UNBEKANNT: return "DOOR_UNKNOWN";
    case CmdResult::WASSER_LEER: return "WATER_EMPTY"; case CmdResult::BUS_AUSGEFALLEN: return "BUS_FAILED"; case CmdResult::WERT_UNZULAESSIG: return "VALUE_INVALID";
  }
  return "?";
}

static bool ieq(const char* a, const char* b) {
  for (; *a && *b; a++, b++) if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
  return *a == *b;
}

// Auslöser: true/1/on/start/ja = auslösen, false/0/off/nein = ignorieren (ioBroker-Tasten setzen oft zurück), sonst ungültig.
static ParseResult trigger(const char* v, Cmd& out, const Cmd& cmd) {
  if (ieq(v, "1") || ieq(v, "true") || ieq(v, "on") || ieq(v, "ja")) { out = cmd; return ParseResult::OK; }
  if (ieq(v, "0") || ieq(v, "false") || ieq(v, "off") || ieq(v, "nein")) return ParseResult::IGNORIERT;
  return ParseResult::UNGUELTIG;
}

static void trim(char* s) {
  size_t n = strlen(s);
  while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
  size_t i = 0;
  while (isspace((unsigned char)s[i])) i++;
  if (i) memmove(s, s + i, strlen(s + i) + 1);
}

static bool toNum(const char*& p, float& v) {   // Zahl, danach Trenner (Leerzeichen/Komma/Semikolon)
  char* end;
  v = strtof(p, &end);
  if (end == p || isnan(v) || isinf(v)) return false;
  p = end;
  while (*p == ' ' || *p == ',' || *p == ';') p++;
  return true;
}

// Flaches JSON-Objekt mit genau den Schlüsseln temperature, humidity, minutes (Zahlen). Kein Doppelt, nichts Unbekanntes, nichts dahinter.
static void skipWs(const char*& p) { while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++; }
static bool parseCustomJson(const char* p, float& t, float& h, float& m) {
  float val[3] = {};
  bool seen[3] = {};
  skipWs(p);
  if (*p++ != '{') return false;
  for (;;) {
    skipWs(p);
    if (*p++ != '"') return false;
    const char* k = p;
    while (*p && *p != '"') p++;
    if (*p != '"') return false;
    size_t kl = (size_t)(p - k);
    p++;
    int idx = (kl == 11 && !strncmp(k, "temperature", 11)) ? 0 : (kl == 8 && !strncmp(k, "humidity", 8)) ? 1 : (kl == 7 && !strncmp(k, "minutes", 7)) ? 2 : -1;
    if (idx < 0 || seen[idx]) return false;
    skipWs(p);
    if (*p++ != ':') return false;
    skipWs(p);
    char* end;
    float x = strtof(p, &end);
    if (end == p || isnan(x) || isinf(x)) return false;
    val[idx] = x; seen[idx] = true;
    p = end;
    skipWs(p);
    if (*p == ',') { p++; continue; }
    if (*p == '}') { p++; break; }
    return false;
  }
  skipWs(p);
  if (*p || !seen[0] || !seen[1] || !seen[2]) return false;
  t = val[0]; h = val[1]; m = val[2];
  return true;
}

ParseResult parseDoorInput(const char* prefix, const char* topic, const char* payload, size_t len, DoorValue& out) {
  size_t pl = strlen(prefix);
  if (strncmp(topic, prefix, pl) != 0 || strcmp(topic + pl, "/in/door") != 0) return ParseResult::UNBEKANNT;
  char v[MQTT_PAYLOAD_MAX];
  if (len >= sizeof v) return ParseResult::UNGUELTIG;
  memcpy(v, payload, len); v[len] = 0;
  trim(v);
  if (ieq(v, "closed")) out = DoorValue::ZU;
  else if (ieq(v, "open")) out = DoorValue::OFFEN;
  else if (ieq(v, "unknown")) out = DoorValue::UNBEKANNT;
  else return ParseResult::UNGUELTIG;
  return ParseResult::OK;
}

ParseResult parseCommand(const char* prefix, const char* topic, const char* payload, size_t len, Cmd& out) {
  size_t pl = strlen(prefix);
  if (strncmp(topic, prefix, pl) != 0 || strncmp(topic + pl, "/cmd/", 5) != 0) return ParseResult::UNBEKANNT;
  const char* name = topic + pl + 5;
  char v[MQTT_PAYLOAD_MAX];
  if (len >= sizeof v) return ParseResult::UNGUELTIG;
  memcpy(v, payload, len); v[len] = 0;
  trim(v);
  if (!v[0]) return ParseResult::UNGUELTIG;
  const Source M = Source::MQTT;

  if (!strcmp(name, "start_hot")) return trigger(v, out, Cmd::start(Program::HEISS, M));
  if (!strcmp(name, "start_humid")) return trigger(v, out, Cmd::start(Program::FEUCHT, M));
  if (!strcmp(name, "start_custom")) {   // {"temperature":60,"humidity":40,"minutes":30}, alle drei Pflicht (humidity 0 = nur Ofen)
    float t, h, m;
    if (!parseCustomJson(v, t, h, m)) return ParseResult::UNGUELTIG;
    if (m < 0 || m > 100000 || m != (float)(uint32_t)m) return ParseResult::UNGUELTIG;
    out = Cmd::startFrei(t, h, (uint32_t)m, M);
    return ParseResult::OK;
  }
  if (!strcmp(name, "stop")) return trigger(v, out, Cmd::simple(CmdType::AUS, M));
  if (!strcmp(name, "ventilate_now")) return trigger(v, out, Cmd::simple(CmdType::JETZT_LUEFTEN, M));
  if (!strcmp(name, "skip_ventilation")) return trigger(v, out, Cmd::simple(CmdType::UEBERSPRINGEN, M));
  if (!strcmp(name, "cancel_ventilation")) return trigger(v, out, Cmd::simple(CmdType::LUEFTEN_ABBRECHEN, M));
  if (!strcmp(name, "water_refilled")) return trigger(v, out, Cmd::simple(CmdType::WASSER_GEFUELLT, M));
  if (!strcmp(name, "eta_model")) {   // Heizmodell für die Vorhersage: true/false
    if (ieq(v, "true")) { out = Cmd::modell(true, M); return ParseResult::OK; }
    if (ieq(v, "false")) { out = Cmd::modell(false, M); return ParseResult::OK; }
    return ParseResult::UNGUELTIG;
  }
  if (!strcmp(name, "schedule_enabled")) {   // Zeitstart scharf: true/false
    if (ieq(v, "true")) { out = Cmd::zeitAn(true, M); return ParseResult::OK; }
    if (ieq(v, "false")) { out = Cmd::zeitAn(false, M); return ParseResult::OK; }
    return ParseResult::UNGUELTIG;
  }
  if (!strcmp(name, "schedule_time")) {   // Zielzeit "HH:MM" (24 h)
    if (strlen(v) != 5 || v[2] != ':' || !isdigit((unsigned char)v[0]) || !isdigit((unsigned char)v[1]) || !isdigit((unsigned char)v[3]) || !isdigit((unsigned char)v[4])) return ParseResult::UNGUELTIG;
    int h = (v[0] - '0') * 10 + (v[1] - '0'), mi = (v[3] - '0') * 10 + (v[4] - '0');
    if (h > 23 || mi > 59) return ParseResult::UNGUELTIG;
    out = Cmd::zeitUhr((uint32_t)(h * 60 + mi), M);
    return ParseResult::OK;
  }
  if (!strcmp(name, "schedule_program")) {   // HOT oder HUMID
    if (ieq(v, "HOT")) { out = Cmd::zeitProg(Program::HEISS, M); return ParseResult::OK; }
    if (ieq(v, "HUMID")) { out = Cmd::zeitProg(Program::FEUCHT, M); return ParseResult::OK; }
    return ParseResult::UNGUELTIG;
  }
  if (!strcmp(name, "set_remaining_minutes")) {
    const char* p = v;
    float m;
    if (!toNum(p, m) || *p || m < 0 || m > 100000 || m != (float)(uint32_t)m) return ParseResult::UNGUELTIG;
    out = Cmd::restzeit((uint32_t)m, M);
    return ParseResult::OK;
  }
  if (!strcmp(name, "set_temperature") || !strcmp(name, "set_humidity")) {
    const char* p = v;
    float x;
    if (!toNum(p, x) || *p) return ParseResult::UNGUELTIG;
    out = name[4] == 't' ? Cmd::temperatur(x, M) : Cmd::feuchte(x, M);
    return ParseResult::OK;
  }
  return ParseResult::UNBEKANNT;
}

void buildResult(const char* prefix, CmdType type, CmdResult r, MqttMsg& out) {
  snprintf(out.topic, sizeof out.topic, "%s/result", prefix);
  snprintf(out.payload, sizeof out.payload, "%s:%s", mCmd(type), mResult(r));
  out.retain = false;
}

void buildParseError(const char* prefix, const char* topic, ParseResult r, MqttMsg& out) {
  snprintf(out.topic, sizeof out.topic, "%s/result", prefix);
  size_t pl = strlen(prefix);
  const char* sub = strncmp(topic, prefix, pl) == 0 ? topic + pl : topic;
  char t[40];
  size_t i = 0;   // Topic gekürzt und von Steuerzeichen, Anführungszeichen und Backslash bereinigt (kommt von außen)
  for (; sub[i] && i < sizeof t - 1; i++) t[i] = (sub[i] >= 0x20 && sub[i] < 0x7F && sub[i] != '"' && sub[i] != '\\') ? sub[i] : '?';
  t[i] = 0;
  snprintf(out.payload, sizeof out.payload, "%s:%s", t, r == ParseResult::UNBEKANNT ? "UNKNOWN" : "INVALID");
  out.retain = false;
}

void buildOnline(const char* prefix, bool online, MqttMsg& out) {
  snprintf(out.topic, sizeof out.topic, "%s/online", prefix);
  snprintf(out.payload, sizeof out.payload, "%s", online ? "online" : "offline");
  out.retain = true;
}

void StatePublisher::reset() { memset(f_, 0, sizeof f_); }

bool StatePublisher::emit(size_t idx, const char* nm, const char* val, uint32_t minInterval, uint32_t now, MqttMsg* out, size_t cap, size_t& n) {
  Field& f = f_[idx];
  if (f.sent && strcmp(f.last, val) == 0) return false;
  if (f.sent && minInterval && (uint32_t)(now - f.lastMs) < minInterval) return false;
  if (n >= cap) return false;
  snprintf(out[n].topic, sizeof out[n].topic, "%s/%s", prefix_, nm);
  snprintf(out[n].payload, sizeof out[n].payload, "%s", val);
  out[n].retain = true;
  n++;
  snprintf(f.last, sizeof f.last, "%s", val);
  f.lastMs = now; f.sent = true;
  return true;
}

// Ungültige Zahl (NaN): nichts senden. "null" machte den Datenpunkt in ioBroker abwechselnd zu number und string.
static bool fnum(char* b, size_t n, float v, const char* fmt) {
  if (isnan(v)) return false;
  snprintf(b, n, fmt, (double)v);
  return true;
}

size_t StatePublisher::update(const SaunaSnapshot& s, const char* plant, const MqttSysInfo& sys, uint32_t now, MqttMsg* out, size_t cap) {
  size_t n = 0;
  char b[24];
  const uint32_t SLOW = 10000;   // Ist-Werte und Restzeit höchstens alle 10 s
  auto tf = [](bool v) { return v ? "true" : "false"; };
  emit(0, "status/state", mState(s.state), 0, now, out, cap, n);
  emit(1, "status/program", mProgram(s.program), 0, now, out, cap, n);
  emit(2, "status/ventilation_pending", tf(s.ungeluefet), 0, now, out, cap, n);
  emit(3, "status/plant", plant, 0, now, out, cap, n);
  if (fnum(b, sizeof b, s.tIst, "%.1f")) emit(4, "climate/temperature_actual", b, SLOW, now, out, cap, n);
  if (fnum(b, sizeof b, s.hIst, "%.0f")) emit(5, "climate/humidity_actual", b, SLOW, now, out, cap, n);
  snprintf(b, sizeof b, "%.0f", (double)s.tSoll); emit(6, "climate/temperature_target", b, 0, now, out, cap, n);
  snprintf(b, sizeof b, "%.0f", (double)s.hSoll); emit(7, "climate/humidity_target", b, 0, now, out, cap, n);
  emit(8, "timer/kind", mTimerKind(s.state), 0, now, out, cap, n);
  snprintf(b, sizeof b, "%lu", (unsigned long)s.restSek); emit(9, "timer/remaining_seconds", b, SLOW, now, out, cap, n);
  { char t[8]; formatHM(t, sizeof t, s.restSek); emit(10, "timer/remaining_time", s.state == State::AUS ? "--" : t, SLOW, now, out, cap, n); }
  emit(11, "output/heater", tf(s.ofen), 0, now, out, cap, n);
  emit(12, "output/steamer", tf(s.verdampfer), 0, now, out, cap, n);
  emit(13, "output/fan", tf(s.luefter), 0, now, out, cap, n);
  emit(14, "safety/door_open", s.tuerBekannt ? tf(s.tuerOffen) : "null", 0, now, out, cap, n);   // null: kein Türsensor oder unbekannt
  emit(15, "safety/water_empty", tf((s.fehler & ERR_WASSER) != 0), 0, now, out, cap, n);
  emit(16, "safety/bus_ok", tf((s.fehler & ERR_BUS) == 0), 0, now, out, cap, n);
  if (sys.ip && sys.ip[0]) emit(17, "system/ip_address", sys.ip, 0, now, out, cap, n);   // ohne WLAN nichts senden: die letzte IP bleibt retained stehen
  emit(18, "system/firmware_version", sys.firmware, 0, now, out, cap, n);
  emit(19, "status/eta_model", tf(s.modellAktiv), 0, now, out, cap, n);
  bool eta = s.etaModell && s.state == State::AUFHEIZEN && s.etaSek != 0xFFFFFFFFu;
  { uint32_t min = eta ? (s.etaSek + 59) / 60 : 0; snprintf(b, sizeof b, "%lu", (unsigned long)min); emit(20, "timer/eta_minutes", b, 30000, now, out, cap, n); }
  { char hm[8] = "--";   // Uhrzeit "bereit ca." nur mit bekannter Uhrzeit (sys.tagSek = Sekunden seit Mitternacht lokal, 0xFFFFFFFF unbekannt)
    if (eta && sys.tagSek != 0xFFFFFFFFu) { uint32_t t = (sys.tagSek + s.etaSek + 30) / 60 % 1440; snprintf(hm, sizeof hm, "%02lu:%02lu", (unsigned long)(t / 60), (unsigned long)(t % 60)); }
    emit(21, "status/ready_at", hm, 30000, now, out, cap, n); }
  if (fnum(b, sizeof b, sys.chipTemp, "%.1f")) {   // ohne Messung nichts senden (Flag wäre sonst unbegründet)
    emit(22, "system/chip_temperature", b, 30000, now, out, cap, n);
    emit(23, "system/chip_overheat", tf(sys.chipOverheat), 0, now, out, cap, n);
  }
  emit(24, "schedule/enabled", tf(s.zeitAn), 0, now, out, cap, n);
  { char hm[8]; snprintf(hm, sizeof hm, "%02u:%02u", (unsigned)(s.zeitMin / 60), (unsigned)(s.zeitMin % 60)); emit(25, "schedule/time", hm, 0, now, out, cap, n); }
  emit(26, "schedule/program", s.zeitProg == 2 ? "HUMID" : "HOT", 0, now, out, cap, n);
  { char hm[8] = "--"; if (s.zeitAn && s.zeitStartMin != 0xFFFF) snprintf(hm, sizeof hm, "%02u:%02u", (unsigned)(s.zeitStartMin / 60), (unsigned)(s.zeitStartMin % 60)); emit(27, "schedule/start_at", hm, 60000, now, out, cap, n); }
  emit(28, "schedule/auto_started", tf(s.zeitAuto), 0, now, out, cap, n);   // true: das laufende Programm hat der Zeitstart gestartet (fällt mit dem Programmende)
  { static const char* const E[] = {"NONE", "STARTED", "EXPIRED_STATE", "EXPIRED_DOOR", "EXPIRED_WATER", "EXPIRED_BUS", "EXPIRED_VALUE"};
    emit(29, "schedule/result", E[s.zeitErg < 7 ? s.zeitErg : 6], 0, now, out, cap, n); }
  { static const char* const Y[] = {"OK", "PENDING", "FAULT"}; emit(35, "status/sync", Y[(int)s.sync < 3 ? (int)s.sync : 2], 0, now, out, cap, n); }   // OK: LE im Soll, PENDING: setzt den Befehl noch um, FAULT: setzt ihn nicht um
  emit(30, "safety/idle_shutdown", tf(s.leerlaufAus), 0, now, out, cap, n);   // true: Sauna hat sich ausgeschaltet, weil niemand die Tür geöffnet hat (bis zum nächsten Start)
  // Betriebssichtbarkeit: Neustarts und Speicherengpässe ohne PC erkennen (Tiefstwerte, deshalb nur alle 60 s; fallen sie, geht die Meldung hinaus)
  if (sys.resetReason && sys.resetReason[0]) emit(31, "system/reset_reason", sys.resetReason, 0, now, out, cap, n);
  if (sys.heapMin) { snprintf(b, sizeof b, "%lu", (unsigned long)sys.heapMin); emit(32, "system/heap_min", b, 60000, now, out, cap, n); }
  if (sys.heapBlockMin) { snprintf(b, sizeof b, "%lu", (unsigned long)sys.heapBlockMin); emit(33, "system/heap_block_min", b, 60000, now, out, cap, n); }
  if (sys.stackMin) { snprintf(b, sizeof b, "%lu", (unsigned long)sys.stackMin); emit(34, "system/stack_min", b, 60000, now, out, cap, n); }
  return n;
}

}  // namespace sauna

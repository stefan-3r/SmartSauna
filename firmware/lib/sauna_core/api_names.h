// Sprachunabhängige Namen der Schnittstellen (MQTT und GET /state), siehe docs/de/mqtt.md. Log und Web-UI nutzen names.h (deutsch).
#pragma once
#include "types.h"

namespace sauna {
inline const char* apiName(State v) {
  switch (v) {
    case State::AUS: return "OFF";
    case State::WARTET_AUF_LUEFTUNG: return "WAITING_FOR_VENTILATION";
    case State::AUFHEIZEN: return "HEATING_UP";
    case State::BETRIEBSBEREIT: return "READY";
    case State::LUEFTEN_NACHHEIZEN: return "VENTILATING_REHEATING";
  }
  return "?";
}
inline const char* apiName(Program v) {
  switch (v) { case Program::HEISS: return "HOT"; case Program::FEUCHT: return "HUMID"; case Program::FREI: return "CUSTOM"; default: return "NONE"; }
}
inline const char* apiTimerKind(State v) {
  switch (v) {
    case State::AUFHEIZEN: case State::BETRIEBSBEREIT: return "RUNTIME";
    case State::WARTET_AUF_LUEFTUNG: return "WAIT_TIMER";
    case State::LUEFTEN_NACHHEIZEN: return "VENTILATION";
    default: return "NONE";
  }
}
inline const char* apiName(SyncState v) {
  static const char* const Y[] = {"OK", "PENDING", "FAULT"};
  return Y[(int)v < 3 ? (int)v : 2];
}
inline const char* apiZeitProg(uint8_t p) { return p == 2 ? "HUMID" : "HOT"; }
inline const char* apiZeitErg(uint8_t e) {
  static const char* const E[] = {"NONE", "STARTED", "EXPIRED_STATE", "EXPIRED_DOOR", "EXPIRED_WATER", "EXPIRED_BUS", "EXPIRED_VALUE"};
  return E[e < 7 ? e : 6];
}
}  // namespace sauna

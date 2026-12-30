#pragma once
#include "types.h"

namespace sauna {
inline const char* name(State s) {
  switch (s) {
    case State::AUS: return "AUS";
    case State::WARTET_AUF_LUEFTUNG: return "WARTET_AUF_LUEFTUNG";
    case State::AUFHEIZEN: return "AUFHEIZEN";
    case State::BETRIEBSBEREIT: return "BETRIEBSBEREIT";
    case State::LUEFTEN_NACHHEIZEN: return "LUEFTEN_NACHHEIZEN";
  }
  return "?";
}
inline const char* name(Program p) {
  switch (p) { case Program::HEISS: return "HEISS"; case Program::FEUCHT: return "FEUCHT"; case Program::FREI: return "FREI"; default: return "KEINS"; }
}
inline const char* name(CmdResult r) {
  switch (r) {
    case CmdResult::OK: return "OK";
    case CmdResult::FALSCHER_ZUSTAND: return "FALSCHER_ZUSTAND";
    case CmdResult::TUER_OFFEN: return "TUER_OFFEN";
    case CmdResult::TUER_UNBEKANNT: return "TUER_UNBEKANNT";
    case CmdResult::WASSER_LEER: return "WASSER_LEER";
    case CmdResult::BUS_AUSGEFALLEN: return "BUS_AUSGEFALLEN";
    case CmdResult::WERT_UNZULAESSIG: return "WERT_UNZULAESSIG";
  }
  return "?";
}
inline const char* name(CmdType t) {
  switch (t) {
    case CmdType::START: return "START"; case CmdType::AUS: return "AUS"; case CmdType::JETZT_LUEFTEN: return "JETZT_LUEFTEN";
    case CmdType::UEBERSPRINGEN: return "UEBERSPRINGEN"; case CmdType::LUEFTEN_ABBRECHEN: return "LUEFTEN_ABBRECHEN";
    case CmdType::SET_RESTZEIT: return "SET_RESTZEIT"; case CmdType::SET_ZIELE: return "SET_ZIELE";
    case CmdType::SET_TEMPERATUR: return "SET_TEMPERATUR"; case CmdType::SET_FEUCHTE: return "SET_FEUCHTE"; case CmdType::WASSER_GEFUELLT: return "WASSER_GEFUELLT"; case CmdType::SET_MODELL: return "SET_MODELL";
    case CmdType::ZEIT_AN: return "ZEIT_AN"; case CmdType::ZEIT_UHR: return "ZEIT_UHR"; case CmdType::ZEIT_PROG: return "ZEIT_PROG";
    case CmdType::LICHT: return "LICHT";
  }
  return "?";
}
}  // namespace sauna

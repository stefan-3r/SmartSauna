#pragma once
#include "../sauna_proto/json_writer.h"
#include "types.h"
// Snapshot der Steuerung als JSON-Felder (GET /state): Zustand, Werte, Restzeit, Fehler, Anlage. plant = Text der Betriebsart (plantModeText der Plattform).
// Schreibt nur Felder; begin/end und Zusatzfelder (Heap, Diagnose) setzt der Aufrufer.
const char* tuerText(const sauna::SaunaSnapshot& s);   // offen | zu | unbekannt | kein_sensor
void stateFields(JsonWriter& w, const sauna::SaunaSnapshot& s, const char* plant, uint32_t tagSek, uint8_t speed, uint32_t suppressed);

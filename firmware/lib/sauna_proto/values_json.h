#pragma once
#include "json_writer.h"
#include "values.h"
// Busdaten als JSON-Felder (GET /werte): je Wert "name" und "age_name" (Sekunden), dazu die Schaltzustände. Schreibt nur Felder; begin/end setzt der Aufrufer.
void valuesFields(JsonWriter& w, const PlantValues& v, uint32_t nowMs);

#pragma once
#include "../sauna_proto/json_writer.h"
#include "ui_types.h"
// UiModel als JSON-Felder für die Web-UI (GET /ui). plant: Text der Betriebsart (plantModeText); rw: Schreibzugriff (Admin); dev: DevTools vorhanden.
// Schreibt nur Felder; begin/end setzt der Aufrufer.
void uiFields(JsonWriter& w, const sauna::UiModel& m, const char* plant, bool rw, bool dev);

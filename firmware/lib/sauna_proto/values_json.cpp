#include "values_json.h"
#include <stdio.h>

static void field(JsonWriter& w, const char* name, const Val& v, int dec, uint32_t nowMs) {
  w.flt(name, v.v, dec);   // ungültig (NaN): null
  char k[24]; snprintf(k, sizeof k, "age_%s", name);
  if (!v.valid()) w.null(k); else w.unum(k, (nowMs - v.ms) / 1000);
}

static void sw(JsonWriter& w, const char* name, const Val& st, bool on, uint32_t nowMs) {
  if (!st.valid() || nowMs - st.ms > 30000) w.null(name); else w.flag(name, on);
}

void valuesFields(JsonWriter& w, const PlantValues& v, uint32_t nowMs) {
  field(w, "tist", v.tIst, 1, nowMs); field(w, "hist", v.hIst, 0, nowMs); field(w, "tsoll", v.tSoll, 0, nowMs); field(w, "hsoll", v.hSoll, 0, nowMs);
  field(w, "dauer", v.dauerSoll, 0, nowMs); field(w, "rest", v.restMin, 2, nowMs); field(w, "nachlauf", v.nachlaufMin, 2, nowMs);
  uint8_t x = v.statusByte.valid() ? (uint8_t)v.statusByte.v : 0xFF;
  sw(w, "ofen", v.statusByte, statusOfen(x), nowMs);
  sw(w, "verd", v.statusByte, statusVerdampfer(x), nowMs);
  sw(w, "fan", v.statusByte, statusLuefter(x), nowMs);
  uint8_t x1 = v.heizByte.valid() ? (uint8_t)v.heizByte.v : 0xFF;
  sw(w, "heizt_ofen", v.heizByte, statusOfen(x) && heiztOfen(x1), nowMs);
  sw(w, "heizt_verd", v.heizByte, statusVerdampfer(x) && heiztVerdampfer(x1), nowMs);
  sw(w, "wasser_leer", v.wasserByte, v.wasserByte.valid() && wasserLeerB3((uint8_t)v.wasserByte.v), nowMs);   // NaN nie in eine Ganzzahl wandeln (undefiniert)
}

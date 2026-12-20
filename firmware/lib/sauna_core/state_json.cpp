#include "state_json.h"
#include "names.h"
#include "viewmodel.h"
using namespace sauna;

const char* tuerText(const SaunaSnapshot& s) {
  return !s.tuerSensor ? "kein_sensor" : !s.tuerBekannt ? "unbekannt" : s.tuerOffen ? "offen" : "zu";
}

void stateFields(JsonWriter& w, const SaunaSnapshot& n, const char* plant, uint8_t speed, uint32_t suppressed) {
  ViewModel v = buildViewModel(n);
  w.unum("seq", n.seq); w.str("state", name(n.state)); w.str("program", name(n.program)); w.str("plant", plant);
  w.unum("speed", speed); w.unum("suppressed", suppressed);
  w.flt("tist", n.tIst, 1); w.flt("hist", n.hIst, 0); w.flt("tsoll", n.tSoll, 0); w.flt("hsoll", n.hSoll, 0);
  w.unum("rest_s", n.restSek);
  if (n.etaSek == 0xFFFFFFFFu) w.null("eta_s"); else w.unum("eta_s", n.etaSek);
  w.unum("eta_laeufe", n.etaLaeufe);
  w.flag("eta_modell", n.etaModell); w.flag("modell_aktiv", n.modellAktiv);
  w.str("restzeit", v.restzeit); w.flag("ungeluefet", n.ungeluefet); w.unum("fehler", n.fehler);
  w.flag("ofen", n.ofen); w.flag("verd", n.verdampfer); w.flag("fan", n.luefter); w.unum("sync", (unsigned)n.sync);
  w.str("tuer", tuerText(n));
  w.flag("zeit_an", n.zeitAn); w.unum("zeit_prog", n.zeitProg); w.unum("zeit_min", n.zeitMin);
  if (n.zeitStartMin == 0xFFFF) w.null("zeit_start_min"); else w.unum("zeit_start_min", n.zeitStartMin);
  w.flag("zeit_auto", n.zeitAuto); w.unum("zeit_erg", n.zeitErg);
}

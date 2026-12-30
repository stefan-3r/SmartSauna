#include "ui_json.h"
#include "../sauna_core/names.h"
using namespace sauna;

void uiFields(JsonWriter& w, const UiModel& m, const char* plant, bool rw, bool dev) {
  static const char* const modus[] = {"KEINS", "FLAMME", "TROPFEN", "LUEFTER"};
  static const char* const colors[] = {"SCHWARZ", "ORANGE", "BLAU"};
  const ViewModel& h = m.home;
  w.str("screen", uiScreenName(m.screen));
  w.str("state", name(h.screen)); w.str("modus", modus[(int)h.modus]);
  w.str("istT", h.istTemp); w.str("istH", h.istFeuchte); w.str("sollT", h.sollTemp); w.str("sollH", h.sollFeuchte);
  w.str("zeit", h.zeitstart); w.num("zeitP", h.zeitProg); w.str("rest", h.restzeit); w.str("gesamt", h.gesamt); w.num("restSek", (long)h.restSek);
  w.str("fertigIn", h.fertigIn); w.flag("fertigGrob", h.fertigGrob); w.flag("etaAnzeige", h.etaAnzeige); w.num("etaMin", h.etaMin); w.str("bereitUm", h.bereitUm);
  w.flag("zeigeH", h.zeigeFeuchte); w.flag("hO", h.heiztOfen); w.flag("hV", h.heiztVerdampfer); w.flag("ziele", h.ziele);
  w.num("bT", h.balkenTemp); w.num("bH", h.balkenFeuchte); w.num("bZ", h.balkenZeit);
  w.flag("veraltet", h.veraltet); w.flag("ung", h.ungeluefet); w.flag("feuchtGesperrt", m.feuchtGesperrt);
  w.flag("bus", m.status.bus); w.flag("wasser", m.status.wasser); w.flag("wlan", m.status.wlan); w.flag("mqtt", m.status.mqtt);
  w.num("sync", m.status.sync); w.flag("mqttAn", m.status.mqttAktiv); w.flag("tuer", m.status.tuer); w.num("focus", m.infoFokus); w.num("empf", m.empfohlen);
  w.flag("steam", HAS_STEAMER != 0); w.flag("lampe", HAS_LIGHT != 0); w.flag("licht", m.status.licht); w.str("heissInfo", m.heissInfo); w.str("feuchtInfo", m.feuchtInfo);
  w.str("title", m.title); w.flag("start", m.showStart);
  w.arrayField("items");
  for (int i = 0; i < m.itemCount; i++) {
    w.elemObject();
    w.str("l", m.items[i].label); w.str("v", m.items[i].value); w.flag("e", m.items[i].enabled); w.num("k", m.items[i].level); w.num("t", m.items[i].kind); w.str("id", uiIdName(m.items[i].id)); w.num("s", m.items[i].sel);
    w.endObject();
  }
  w.endArray();
  w.objectField("dlg");
  w.str("l", m.dlgLabel); w.str("v", m.dlgValue); if (m.dlgInfo[0][0]) { w.str("i", m.dlgInfo[0]); w.str("i2", m.dlgInfo[1]); } w.num("f", m.dlgFill); w.str("c", colors[(int)m.dlgColor]);
  w.endObject();
  w.flag("kisi", m.kindersicherung); w.num("pinN", m.pinLen); w.flag("pinF", m.pinFehler); w.num("sperre", m.pinSperreSek);
  w.str("msg", m.message); w.num("msgArt", (int)m.messageArt); w.num("light", m.backlight);
  w.str("plant", plant); w.flag("rw", rw); w.flag("dev", dev);
}

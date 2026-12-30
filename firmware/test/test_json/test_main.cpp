// Native Tests für JsonWriter und die JSON-Erzeuger von /state, /ui und /werte (Bibliotheken, ohne Arduino): gültiges JSON, Maskierung, null statt NaN,
// Blockgrenzen des Puffers (chunked) und die Felder, auf die Web-UI und Werkzeuge zugreifen.
#include <math.h>
#include <string.h>
#include <string>
#include <unity.h>
#include "json_writer.h"
#include "values_json.h"
#include "state_json.h"
#include "ui_json.h"

using namespace sauna;

// --- Minimaler JSON-Syntaxprüfer (RFC 8259, ohne Unicode-Prüfung) ---
struct Json {
  const char* p;
  void ws() { while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') p++; }
  bool lit(const char* w) { size_t n = strlen(w); if (strncmp(p, w, n)) return false; p += n; return true; }
  bool str() {
    if (*p != '"') return false;
    p++;
    while (*p && *p != '"') { if ((unsigned char)*p < 0x20) return false; if (*p == '\\') { p++; if (!strchr("\"\\/bfnrtu", *p)) return false; } p++; }
    if (*p != '"') return false;
    p++; return true;
  }
  bool num() {
    const char* s = p;
    if (*p == '-') p++;
    if (*p < '0' || *p > '9') return false;
    while (*p >= '0' && *p <= '9') p++;
    if (*p == '.') { p++; if (*p < '0' || *p > '9') return false; while (*p >= '0' && *p <= '9') p++; }
    return p > s;
  }
  bool val() {
    ws();
    if (*p == '{') { p++; ws(); if (*p == '}') { p++; return true; }
      for (;;) { ws(); if (!str()) return false; ws(); if (*p++ != ':') return false; if (!val()) return false; ws(); if (*p == ',') { p++; continue; } if (*p == '}') { p++; return true; } return false; } }
    if (*p == '[') { p++; ws(); if (*p == ']') { p++; return true; }
      for (;;) { if (!val()) return false; ws(); if (*p == ',') { p++; continue; } if (*p == ']') { p++; return true; } return false; } }
    if (*p == '"') return str();
    if (lit("true") || lit("false") || lit("null")) return true;
    return num();
  }
  static bool gueltig(const std::string& s) { Json j{s.c_str()}; if (!j.val()) return false; j.ws(); return *j.p == 0; }
};

struct Out { std::string s; int chunks = 0; char buf[384]; };
static void sink(void* ctx, const char* d, size_t n) { Out* o = (Out*)ctx; o->s.append(d, n); o->chunks++; }
static bool hat(const Out& o, const char* teil) { return o.s.find(teil) != std::string::npos; }

void test_writer_grundformen_und_maskierung() {
  Out o; JsonWriter w(sink, &o, o.buf, sizeof o.buf);
  w.begin();
  w.str("a", "x\"y\\z\n\x01q"); w.num("n", -5); w.unum("u", 4000000000u); w.flt("f", 27.0f, 1); w.flt("g", 5.0f, 0); w.flt("nan", NAN, 1);
  w.flag("t", true); w.flag("f2", false); w.null("z");
  w.arrayField("arr"); w.elemObject(); w.str("k", "v"); w.endObject(); w.elemObject(); w.num("k", 2); w.endObject(); w.endArray();
  w.objectField("o"); w.str("l", "°C"); w.endObject();
  w.end();
  TEST_ASSERT_TRUE_MESSAGE(Json::gueltig(o.s), o.s.c_str());
  TEST_ASSERT_TRUE(hat(o, "\"a\":\"x\\\"y\\\\zq\""));        // " und \ maskiert, Zeilenumbruch und Steuerzeichen entfallen
  TEST_ASSERT_TRUE(hat(o, "\"u\":4000000000"));
  TEST_ASSERT_TRUE(hat(o, "\"f\":27.0,\"g\":5,\"nan\":null"));   // NaN wird null, keine Leerzeichen vor Zahlen
  TEST_ASSERT_TRUE(hat(o, "\"arr\":[{\"k\":\"v\"},{\"k\":2}],\"o\":{\"l\":\"°C\"}"));
}

void test_writer_blockgrenzen_ohne_verlust() {
  Out o; JsonWriter w(sink, &o, o.buf, sizeof o.buf);
  w.begin();
  std::string erwartet = "{";
  for (int i = 0; i < 200; i++) {   // weit über den 384-B-Puffer
    char k[16]; snprintf(k, sizeof k, "feld%03d", i);
    w.num(k, i);
    char t[32]; snprintf(t, sizeof t, "%s\"%s\":%d", i ? "," : "", k, i); erwartet += t;
  }
  w.end(); erwartet += "}";
  TEST_ASSERT_TRUE(o.chunks > 3);
  TEST_ASSERT_EQUAL_STRING(erwartet.c_str(), o.s.c_str());
  TEST_ASSERT_TRUE(Json::gueltig(o.s));
}

void test_writer_sammeln_passt_und_uebergroesse() {
  char buf[64];
  JsonWriter w(nullptr, nullptr, buf, sizeof buf, true);   // Sammeln: keine Senke
  w.begin(); w.str("a", "bc"); w.num("n", 7); w.end();
  TEST_ASSERT_FALSE(w.overflowed());
  TEST_ASSERT_EQUAL(std::string("{\"a\":\"bc\",\"n\":7}").size(), w.size());
  TEST_ASSERT_EQUAL_STRING_LEN("{\"a\":\"bc\",\"n\":7}", buf, w.size());
  char kl[16];
  JsonWriter v(nullptr, nullptr, kl, sizeof kl, true);
  v.begin(); v.str("langerschluessel", "langerwert"); v.end();
  TEST_ASSERT_TRUE(v.overflowed());                          // Übergröße erkannt, nichts über den Puffer hinaus geschrieben
  TEST_ASSERT_EQUAL(sizeof kl, v.size());
}

void test_werte_felder() {
  PlantValues v;
  v.tIst.v = 27.4f; v.tIst.ms = 5000;
  v.statusByte.v = 0x30; v.statusByte.ms = 9000;   // Ofen + Verdampfer
  Out o; JsonWriter w(sink, &o, o.buf, sizeof o.buf);
  w.begin(); valuesFields(w, v, 10000); w.str("tuer", "zu"); w.end();
  TEST_ASSERT_TRUE_MESSAGE(Json::gueltig(o.s), o.s.c_str());
  TEST_ASSERT_TRUE(hat(o, "\"tist\":27.4,\"age_tist\":5"));
  TEST_ASSERT_TRUE(hat(o, "\"hist\":null,\"age_hist\":null"));   // nie gesehen
  TEST_ASSERT_TRUE(hat(o, "\"ofen\":true,\"verd\":true,\"fan\":false"));
  TEST_ASSERT_TRUE(hat(o, "\"heizt_ofen\":null"));                // Heizbyte nie gesehen
  Out o2; JsonWriter w2(sink, &o2, o2.buf, sizeof o2.buf);
  w2.begin(); valuesFields(w2, v, 50000); w2.end();               // Schaltbyte älter als 30 s: unbekannt
  TEST_ASSERT_TRUE(hat(o2, "\"ofen\":null"));
}

void test_state_felder_inkl_zeitstart() {
  SaunaSnapshot s;
  s.seq = 7; s.state = State::AUFHEIZEN; s.program = Program::FEUCHT; s.tIst = 41.25f; s.tSoll = 55; s.hIst = NAN;
  s.etaSek = 0xFFFFFFFFu; s.ofen = true; s.tuerSensor = true; s.tuerBekannt = true; s.tuerOffen = false;
  s.zeitAn = true; s.zeitProg = 2; s.zeitMin = 1080; s.zeitStartMin = 0xFFFF; s.zeitAuto = false; s.zeitErg = 3;
  Out o; JsonWriter w(sink, &o, o.buf, sizeof o.buf);
  w.begin(); stateFields(w, s, "LIVE", 0xFFFFFFFFu, 1, 4); w.unum("heap_frei", 61000); w.end();
  TEST_ASSERT_TRUE_MESSAGE(Json::gueltig(o.s), o.s.c_str());
  TEST_ASSERT_TRUE(hat(o, "\"seq\":7,\"status\":{\"state\":\"HEATING_UP\",\"program\":\"HUMID\""));
  TEST_ASSERT_TRUE(hat(o, "\"plant\":\"LIVE\"")); TEST_ASSERT_TRUE(hat(o, "\"temperature_actual\":41.2")); TEST_ASSERT_TRUE(hat(o, "\"humidity_actual\":null"));
  TEST_ASSERT_TRUE(hat(o, "\"door_open\":false"));
  TEST_ASSERT_TRUE(hat(o, "\"schedule\":{\"enabled\":true,\"time\":\"18:00\",\"program\":\"HUMID\",\"start_at\":\"--\",\"auto_started\":false,\"result\":\"EXPIRED_DOOR\"}"));
  TEST_ASSERT_TRUE(hat(o, "\"eta_s\":null},\"heap_frei\":61000}"));
  s.zeitStartMin = 1020;
  Out o2; JsonWriter w2(sink, &o2, o2.buf, sizeof o2.buf);
  w2.begin(); stateFields(w2, s, "SIM", 0xFFFFFFFFu, 10, 0); w2.end();
  TEST_ASSERT_TRUE(hat(o2, "\"start_at\":\"17:00\""));
  TEST_ASSERT_TRUE(Json::gueltig(o2.s));
}

void test_ui_felder_liste_dialog_und_sonderzeichen() {
  UiModel m;
  m.screen = UiScreen::WERT_DIALOG; m.home.zeitProg = 2; snprintf(m.home.zeitstart, sizeof m.home.zeitstart, "18:00");
  snprintf(m.title, sizeof m.title, "Menü \"x\"");
  m.itemCount = 2;
  snprintf(m.items[0].label, sizeof m.items[0].label, "Temperatur"); snprintf(m.items[0].value, sizeof m.items[0].value, "55 °C"); m.items[0].kind = 1; m.items[0].id = UiId::TEMP; m.items[0].sel = 1;
  snprintf(m.items[1].label, sizeof m.items[1].label, "Neustart"); m.items[1].enabled = false; m.items[1].level = 1;
  snprintf(m.dlgLabel, sizeof m.dlgLabel, "Temperatur"); snprintf(m.dlgValue, sizeof m.dlgValue, "65"); m.dlgFill = 40; m.dlgColor = UiColor::ORANGE;
  m.empfohlen = 1; m.backlight = 100; m.status.sync = 2;
  Out o; JsonWriter w(sink, &o, o.buf, sizeof o.buf);
  w.begin(); uiFields(w, m, "LIVE", true, false); w.end();
  TEST_ASSERT_TRUE_MESSAGE(Json::gueltig(o.s), o.s.c_str());
  TEST_ASSERT_TRUE(hat(o, "\"screen\":\"WERT_DIALOG\""));
  TEST_ASSERT_TRUE(hat(o, "\"zeit\":\"18:00\",\"zeitP\":2"));
  TEST_ASSERT_TRUE(hat(o, "\"title\":\"Menü \\\"x\\\"\""));
  TEST_ASSERT_TRUE(hat(o, "\"items\":[{\"l\":\"Temperatur\",\"v\":\"55 °C\",\"e\":true,\"k\":0,\"t\":1,\"id\":\"TEMP\",\"s\":1},{\"l\":\"Neustart\",\"v\":\"\",\"e\":false,\"k\":1,\"t\":0,\"id\":\"NONE\",\"s\":0}]"));
  TEST_ASSERT_TRUE(hat(o, "\"dlg\":{\"l\":\"Temperatur\",\"v\":\"65\",\"f\":40,\"c\":\"ORANGE\"}"));
  TEST_ASSERT_TRUE(hat(o, "\"sync\":2"));
  TEST_ASSERT_TRUE(hat(o, "\"empf\":1")); TEST_ASSERT_TRUE(hat(o, "\"plant\":\"LIVE\",\"rw\":true,\"dev\":false"));
}

void test_ui_leer_ohne_listen() {
  UiModel m;
  Out o; JsonWriter w(sink, &o, o.buf, sizeof o.buf);
  w.begin(); uiFields(w, m, "sim", false, true); w.end();
  TEST_ASSERT_TRUE_MESSAGE(Json::gueltig(o.s), o.s.c_str());
  TEST_ASSERT_TRUE(hat(o, "\"items\":[]"));
}

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_writer_grundformen_und_maskierung);
  RUN_TEST(test_writer_blockgrenzen_ohne_verlust);
  RUN_TEST(test_writer_sammeln_passt_und_uebergroesse);
  RUN_TEST(test_werte_felder);
  RUN_TEST(test_state_felder_inkl_zeitstart);
  RUN_TEST(test_ui_felder_liste_dialog_und_sonderzeichen);
  RUN_TEST(test_ui_leer_ohne_listen);
  return UNITY_END();
}

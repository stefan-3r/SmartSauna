#include "ui_text.h"
#include <stdarg.h>
#include <stdio.h>
#include "names.h"

namespace sauna {

static void addf(char* b, size_t n, size_t& o, const char* fmt, ...) __attribute__((format(printf, 4, 5)));
static void addf(char* b, size_t n, size_t& o, const char* fmt, ...) {
  if (o >= n) return;
  va_list a; va_start(a, fmt);
  int w = vsnprintf(b + o, n - o, fmt, a);
  va_end(a);
  if (w > 0) o += (size_t)w;
}
#define ADD(...) addf(b, n, o, __VA_ARGS__)

size_t renderText(const UiModel& m, char* b, size_t n) {
  size_t o = 0;
  if (m.sleeping) { if (m.uhr) ADD("[Uhr %02u:%02u]\n", m.uhrStd, m.uhrMin); else ADD("[Display aus]\n"); return o < n ? o : n - 1; }
  ADD("[Leiste] bus=%s wasser=%s tuer=%s wlan=%s mqtt=%s | Licht %d%%\n", m.status.bus ? "STOERUNG" : "ok", m.status.wasser ? "WARNUNG" : "ok",
      m.status.tuer ? "OFFEN" : "-", m.status.wlan ? "ok" : "grau-durchgestrichen",
      !m.status.mqttAktiv ? "-" : m.status.mqtt ? "ok" : "grau-durchgestrichen", m.backlight);
  switch (m.screen) {
    case UiScreen::HOME: {
      const ViewModel& v = m.home;
      ADD("[HOME %s]%s%s\n", name(v.screen), v.ungeluefet ? " Hinweis: Sauna ungelüftet" : "", v.veraltet ? " (Werte veraltet)" : "");
      ADD("  Ist: %s °C  Feuchte %s %%\n", v.istTemp, v.istFeuchte);
      if (v.ziele) ADD("  Ziel: %s °C%s%s%s\n", v.sollTemp, v.sollFeuchte[0] ? " / " : "", v.sollFeuchte, v.sollFeuchte[0] ? " %" : "");
      if (v.restzeit[0]) ADD("  Zeit: %s h\n", v.restzeit);
      if (v.screen == State::AUS) ADD("  Tasten: Heiß (%s) | Feucht (%s)%s | Zahnrad\n", m.heissInfo, m.feuchtInfo, m.feuchtGesperrt ? " gesperrt" : "");
      else if (v.screen == State::WARTET_AUF_LUEFTUNG) ADD("  Tasten: Jetzt lüften | Überspringen | Heiß | Feucht | Zahnrad\n");
      else if (v.screen == State::LUEFTEN_NACHHEIZEN) ADD("  Tasten: Abbrechen | Zahnrad\n");
      else ADD("  Tasten: Aus | Zahnrad\n");
      break;
    }
    case UiScreen::WERT_DIALOG:
      ADD("[Wert: %s]  %s   Ring %d%%   Minus | Plus | Fertig | Zurück\n", m.dlgLabel, m.dlgValue, m.dlgFill);
      break;
    case UiScreen::PIN:
      if (m.pinSperreSek) ADD("[PIN] gesperrt %u s | Abbrechen\n", m.pinSperreSek);
      else ADD("[PIN] %s (%s) %u von 4 | Ziffern | Löschen | Abbrechen\n", m.title, m.dlgLabel, m.pinLen);
      break;
    case UiScreen::ZEIT_DIALOG:
      ADD("[Uhrzeit: %s]  %s   Stunde +/- | Minute +/- | Fertig | Zurück\n", m.dlgLabel, m.dlgValue);
      break;
    default:
      ADD("[%s]\n", m.title);
      for (int i = 0; i < m.itemCount; i++) {
        const UiItem& it = m.items[i];
        const char* lv = it.level == 2 ? " [STOERUNG]" : it.level == 1 ? " [WARNUNG]" : "";
        if (m.screen == UiScreen::INFO) ADD("  %s: %s%s\n", it.label, it.value, lv);
        else ADD("  %d) %s %s%s\n", i, it.label, it.value, it.enabled ? "" : " (gesperrt)");
      }
      if (m.showStart) ADD("  [Starten]\n");
      break;
  }
  if (m.message[0]) ADD("  >> %s\n", m.message);
  return o < n ? o : n - 1;
}

}  // namespace sauna

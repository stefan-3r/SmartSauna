#include "esp_core_dump.h"
#include "devtools_cmd.h"
#if FEATURE_DEVTOOLS
#include <WiFi.h>
#include "esp_timer.h"
#include "console.h"
#include "ibus_port.h"
#include "net.h"
#include "control_runner.h"
#include "mqtt_adapter.h"
#if FEATURE_UI
#include "ui_runner.h"
#endif
#include "tx_replay.h"
#include "griffin_tx.h"
#include "adc_probe.h"
#include "names.h"
#include "viewmodel.h"

// Nur druckbares ASCII ohne " und \ (JSON-/Log-Injection), begrenzte Länge. Gilt für alles, was in Log und JSON-Zeilen landet.
static String clean(const String& in, size_t maxLen = 80) {
  String o;
  for (size_t i = 0; i < in.length() && o.length() < maxLen; i++) {
    char c = in[i];
    if (c == '"') o += '\'';
    else if (c >= 0x20 && c <= 0x7E && c != '\\') o += c;
  }
  return o;
}

// Steuerung im DevMode: "ctl ...", "plant bus|sim", "sim ...". Läuft ohne Display. In "bus" sendet nur der Schreibmodus (`live`, griffin_tx.h), sonst wird nur beobachtet.
static void ctlCommand(const String& l) {
  using namespace sauna;
  ControlRunner& rc = devtoolsControl();
  const char* a = l.c_str();
  ControlMsg m;
  char w[16] = "";
  float t = 0, h = 0;
  unsigned long min = 0;
  if (l.startsWith("ctl status")) {
    SaunaSnapshot s; ControlInfo ci; rc.get(s, ci);
    ViewModel v = buildViewModel(s);
    Con.printf("# ctl state=%s prog=%s tist=%.1f hist=%.0f tsoll=%.0f hsoll=%.0f rest=%s ungel=%d fehler=%u plant=%s speed=%u nicht_gesendet=%lu\n",
               name(s.state), name(s.program), (double)s.tIst, (double)s.hIst, (double)s.tSoll, (double)s.hSoll, v.restzeit,
               s.ungeluefet ? 1 : 0, s.fehler, ci.sim ? "sim" : "bus-beobachtung", ci.speed, (unsigned long)ci.suppressed);
    return;
  }
  const Source src = Source::INTERN;   // DevTools-Befehle: kein Ergebnis an die UIs
  if (sscanf(a, "ctl start frei %f %f %lu", &t, &h, &min) == 3) m.cmd = Cmd::startFrei(t, h, (uint32_t)min, src);
  else if (sscanf(a, "ctl start %15s", w) == 1 && !strcmp(w, "heiss")) m.cmd = Cmd::start(Program::HEISS, src);
  else if (!strcmp(w, "feucht")) m.cmd = Cmd::start(Program::FEUCHT, src);
  else if (sscanf(a, "ctl gang %lu", &min) == 1 && (min == 1 || min == 2)) { m.kind = ControlMsg::SET_GANG; m.a = (int)min; }   // Gang-Hervorhebung: 1 = zuletzt Heiß, 2 = zuletzt Feucht
  else if (l == "ctl eta") m.kind = ControlMsg::ETA_INFO;
  else if (l == "ctl eta reset heiss") { m.kind = ControlMsg::ETA_RESET; m.a = 0; }
  else if (l == "ctl eta reset feucht") { m.kind = ControlMsg::ETA_RESET; m.a = 1; }
  else if (l == "ctl eta reset alle") { m.kind = ControlMsg::ETA_RESET; m.a = -1; }
  else if (l == "ctl aus") m.cmd = Cmd::simple(CmdType::AUS, src);
  else if (l == "ctl lueften") m.cmd = Cmd::simple(CmdType::JETZT_LUEFTEN, src);
  else if (l == "ctl skip") m.cmd = Cmd::simple(CmdType::UEBERSPRINGEN, src);
  else if (l == "ctl abbrechen") m.cmd = Cmd::simple(CmdType::LUEFTEN_ABBRECHEN, src);
  else if (l == "ctl wasser") m.cmd = Cmd::simple(CmdType::WASSER_GEFUELLT, src);   // Wasserbehälter gefüllt (Quittung)
  else if (l == "ctl modell an" || l == "ctl modell aus") m.cmd = Cmd::modell(l == "ctl modell an", src);   // Heizmodell für die Vorhersage (Zeitstrahl, "bereit ca.", MQTT)
  else if (sscanf(a, "ctl rest %lu", &min) == 1) m.cmd = Cmd::restzeit((uint32_t)min, src);
  else if (sscanf(a, "ctl ziele %f %f", &t, &h) == 2) m.cmd = Cmd::ziele(t, h, src);
  else { Con.printf("# ctl: start heiss|feucht | start frei <T> <F> <min> | aus | lueften | skip | abbrechen | rest <min> | ziele <T> <F> | modell an|aus | gang 1|2 | eta | eta reset heiss|feucht|alle | status\n"); return; }
  if (!rc.post(m)) Con.printf("# ctl: Warteschlange voll\n");   // m.kind ist standardmäßig CMD, gang/eta setzen ihren eigenen
}

// UI ohne Display: "ui <taste>" löst die Ereignisse aus, die das Display liefern würde, und gibt danach den Bildschirm als Text aus.
static void uiCommand(const String& l) {
#if FEATURE_UI
  using namespace sauna;
  UiRunner& ui = *devtoolsUi();
  char w[16] = "";
  int n = 1;
  sscanf(l.c_str(), "ui %15s %d", w, &n);
  if (!ui.postKey(w, n, UiTarget::PANEL, true)) {
    Con.printf("# ui: show | touch | heiss | feucht | aus | lueften | skip | abbrechen | gear | back | plus [n] | minus [n] | fertig | start | item <n>\n");
    return;
  }
  if (strcmp(w, "show") != 0) { UiEvent s; s.type = UiEventType::SHOW; ui.post(s); }
#else
  (void)l;
  Con.printf("# ui: in diesem Build nicht enthalten (Analyse-Build ohne Bedien-UI, FEATURE_UI=0)\n");
#endif
}

static void plantCommand(const String& l) {
  ControlRunner& rc = devtoolsControl();
  ControlMsg m;
  int v = 0;
  if (l == "plant bus") m.kind = ControlMsg::PLANT_BUS;
  else if (l == "plant sim") m.kind = ControlMsg::PLANT_SIM;
  else if (l.startsWith("sim door ")) { String x = l.substring(9); m.kind = ControlMsg::SIM_DOOR; m.a = x == "auf" ? 2 : x == "zu" ? 1 : x == "unbekannt" ? 3 : 0; }
  else if (sscanf(l.c_str(), "sim water %d", &v) == 1) { m.kind = ControlMsg::SIM_WATER; m.a = v; }
  else if (sscanf(l.c_str(), "sim bus %d", &v) == 1) { m.kind = ControlMsg::SIM_BUS; m.a = v; }
  else if (sscanf(l.c_str(), "sim speed %d", &v) == 1) { m.kind = ControlMsg::SIM_SPEED; m.a = v; }
  else if (l == "sim reset") m.kind = ControlMsg::SIM_RESET;
  else { Con.printf("# plant bus|sim (setzt die Steuerung auf AUS zurück) | sim door none|zu|auf|unbekannt | sim water 0|1 | sim bus 0|1 | sim speed 1..60 | sim reset (nur in plant sim)\n"); return; }
  if (!rc.post(m)) Con.printf("# Warteschlange voll\n");
}

// Mehrere Befehle in einer Zeile: Trenner , oder ;. Ein Befehl `note ...` reicht bis zum nächsten ; (Kommas gehören zum Text).
int devtoolsSplitCmds(const String& line, String* out, int max) {
  int n = 0, i = 0, len = line.length();
  while (i < len && n < max) {
    while (i < len && (line[i] == ' ' || line[i] == ',' || line[i] == ';')) i++;
    if (i >= len) break;
    bool note = line.startsWith("note", i) && (i + 4 >= len || line[i + 4] == ' ');
    int j = i;
    while (j < len && !(line[j] == ';' || (!note && line[j] == ','))) j++;
    String s = line.substring(i, j);
    s.trim();
    if (s.length()) out[n++] = s;
    i = j + 1;
  }
  return n;
}

static void handleOne(String l);

void devtoolsHandleCmd(String line) {
  String seg[8];
  int n = devtoolsSplitCmds(line, seg, 8);
  for (int i = 0; i < n; i++) handleOne(seg[i]);
}

static void handleOne(String l) {
  l.trim();
  if (l.length() && !l.startsWith("mark ") && !l.startsWith("note ")) Con.printf("# > %s\n", clean(l, 120).c_str());   // Eingabe 1:1 ins Log (mark/note stehen als JSON-Zeile)
  char* label = devtoolsLabel();
  IBusPort& bus = devtoolsBus();
  if (l.startsWith("mark ")) {
    String m = clean(l.substring(5), devtoolsLabelSize() - 1); m.trim();
    m.toCharArray(label, devtoolsLabelSize());
    Con.printf("{\"mark\":\"%s\",\"t_us\":%lld}\n", label, (long long)esp_timer_get_time());
  } else if (l.startsWith("note ")) {
    // Nachträgliche Notiz, z. B. "note -20 temp=62 feuchte=15" = Anzeige vor 20 s abgelesen.
    String m = clean(l.substring(5)); m.trim();
    long lag = 0;
    if (m.startsWith("-")) {
      int sp = m.indexOf(' ');
      lag = m.substring(1, sp < 0 ? m.length() : sp).toInt();
      m = sp < 0 ? "" : m.substring(sp + 1);
    }
    int64_t now = esp_timer_get_time();
    Con.printf("{\"note\":\"%s\",\"t_us\":%lld,\"logged_us\":%lld,\"lag_s\":%ld}\n", m.c_str(),
               (long long)(now - (int64_t)lag * 1000000), (long long)now, lag);
#if FEATURE_UI
  } else if (l == "pin reset") {   // Code der Kindersicherung vergessen (USB oder /cmd)
    if (devtoolsUi()) devtoolsUi()->pinReset();
#endif
  } else if (l == "reboot") {
    Con.printf("# Neustart\n");
    delay(200);
    ESP.restart();
  } else if (l == "ota prep") {
    netOtaPrepare("manuell");
  } else if (l == "coredump") {   // letzter Absturz aus der Core-Dump-Partition: Task, PC, Ursache, Backtrace (auflösen mit addr2line und dem ELF des abgestürzten Builds)
    esp_core_dump_summary_t* d = (esp_core_dump_summary_t*)malloc(sizeof(esp_core_dump_summary_t));
    if (!d) Con.printf("# coredump: kein Speicher\n");
    else if (esp_core_dump_image_check() != ESP_OK || esp_core_dump_get_summary(d) != ESP_OK) Con.printf("# coredump: keiner vorhanden\n");
    else {
      Con.printf("# coredump: task=%s pc=0x%08lx ursache=%lu vaddr=0x%08lx elf=%.16s tiefe=%lu%s\n", d->exc_task, (unsigned long)d->exc_pc, (unsigned long)d->ex_info.exc_cause,
                 (unsigned long)d->ex_info.exc_vaddr, (const char*)d->app_elf_sha256, (unsigned long)d->exc_bt_info.depth, d->exc_bt_info.corrupted ? " (beschaedigt)" : "");
      char b[200]; size_t k = 0; b[0] = 0;
      for (uint32_t i = 0; i < d->exc_bt_info.depth && i < 16 && k + 12 < sizeof b; i++) k += snprintf(b + k, sizeof b - k, " 0x%08lx", (unsigned long)d->exc_bt_info.bt[i]);
      Con.printf("# coredump bt:%s\n", b);
    }
    free(d);
  } else if (l == "status") {
    Con.printf("# heap_frei=%u heap_max=%u heap_min=%u\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(), (unsigned)ESP.getMinFreeHeap());
    Con.printf("# wlan=%s ip=%s baud=%lu telegramme=%lu rahmenfehler=%lu tx=siehe 'tx status' dt_verworfen=%lu mqtt=%s\n",
               netConnected() ? "ja" : "nein", WiFi.localIP().toString().c_str(), (unsigned long)bus.baud(),
               (unsigned long)devtoolsLogCount(), (unsigned long)bus.frameErrors(), (unsigned long)devtoolsDropped(), mqttStatus());
  }
  else if (l == "pin") {
    // Rohpegel am RX-Pin 1 s lang abtasten (Diagnose: Pegel fest oder Flanken?). Blockiert 1 s (net-Task).
    uint32_t edges = 0, high = 0, n = 0;
    int last = digitalRead(PIN_BUS_RX);
    int64_t end = esp_timer_get_time() + 1000000;
    while (esp_timer_get_time() < end) {
      int v = digitalRead(PIN_BUS_RX);
      if (v != last) { edges++; last = v; }
      high += v; n++;
      delayMicroseconds(20);
    }
    Con.printf("# pin GPIO%d: flanken=%lu high=%lu%% (n=%lu)\n", PIN_BUS_RX, (unsigned long)edges, (unsigned long)(n ? high * 100 / n : 0), (unsigned long)n);
  } else if (l.startsWith("ctl")) ctlCommand(l);
  else if (l.startsWith("ui")) uiCommand(l);
  else if (l == "live" || l.startsWith("live ")) {
#if FEATURE_LIVE
    char st[160];
    if (l == "live an") { if (txReplayBusy()) Con.printf("# live: erst laufenden tx-Ablauf beenden (tx session off)\n"); else liveRequest(true); }
    else if (l == "live aus") liveRequest(false);
    else { griffinTx().statusText(st, sizeof st); Con.printf("# %s | live an | live aus\n", st); }
#else
    Con.printf("# live: in diesem Build nicht enthalten (FEATURE_LIVE=0)\n");
#endif
  }
  else if (l.startsWith("plant") || l.startsWith("sim")) plantCommand(l);
  else if (l.startsWith("tx")) txCommand(l.c_str() + 2);
#if FEATURE_ADC
  else if (l.startsWith("adc")) adcProbeCommand(l.c_str() + 3);
#else
  else if (l.startsWith("adc")) Con.printf("# adc: in diesem Build nicht enthalten (Env d1mini32_adc)\n");
#endif
  else if (l.startsWith("baud ")) bus.setBaud(l.substring(5).toInt());
  else if (l.startsWith("inv ")) bus.setInvert(l.substring(4).toInt() != 0);
  else if (l.startsWith("log")) {
    int n = l.length() > 4 ? l.substring(4).toInt() : 10;
    uint32_t cnt = devtoolsLogCount();
    uint32_t from = cnt > (uint32_t)n ? cnt - n : 0;
    for (uint32_t i = from; i < cnt; i++) devtoolsPrintTelegram(devtoolsLogAt(i));
  } else if (l == "help" || l.length())
    Con.printf("# Befehle: mark <Name> | note [-<sek>] <Text> | status | reboot | log [n] | baud <Bd> | inv <0|1> | pin | tx ... | adc ... | ctl ... | ui ... | plant ... | sim ... | live [an|aus] | mehrere Befehle in einer Zeile mit , oder ; trennen (note nur mit ;)\n");
}
#endif

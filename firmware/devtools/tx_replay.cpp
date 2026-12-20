#include "tx_replay.h"
#if FEATURE_DEVTOOLS
#include <Arduino.h>
#include <initializer_list>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "console.h"
#include "ibus_port.h"
#include "tx_gate.h"
#include "adc_probe.h"
#include "true_frame.h"
#include "values.h"
#include "griffin_tx.h"

// Sendetests in wahrer Rahmung (docs/de/protokoll.md): UART nicht invertiert, wahre Bytes, CRC-16/XMODEM, kein Endbyte, kein RMT.
// Nichts sendet ohne `tx unlock` (TxGate). Jeder Ablauf hat eine Zähl- und eine Zeitgrenze; `tx lock` beendet alles.
//   tx raw <name> | tx hex <Code Daten…>       ein Telegramm
//   tx session [now|off]                        Anmeldung (ohne `now`), dann 12-Slot-Raster wie das Griffin: 64, 65, 25, 9 freie Slots (Befehle, B7 alle 62 Slots)
//   tx luefter|verdampfer|licht|ofen an|aus, tx temp <°C>, tx dauer <min>, tx feuchte <%>, tx ofen ein <°C> <min>   Befehle (Sitzung oder Fenster)
//   tx fenster [cmd|off] (Bedienteil angesteckt, `tx mitbedienteil 1`), tx uebernahme [go|off], tx map [puls]

struct Tel { const char* name; uint8_t p[8]; uint8_t m; };
static const Tel TEL[] = {
  {"anm", {code::ANMELDUNG, 0x01}, 2}, {"anm2", {code::ANMELDUNG2, 0x03}, 2},
  {"64", {code::Q_STATUS}, 1}, {"65", {code::Q_IST}, 1}, {"25", {code::Q_NACHLAUF}, 1}, {"b7", {code::Q_B7}, 1},
  {"8c", {code::NACHLAUF_AUS}, 1}, {"51", {code::Q_51}, 1},
  {"luefter_an", {code::LUEFTER, 0x01}, 2}, {"luefter_aus", {code::LUEFTER, 0x00}, 2},
};
enum { T_ANM, T_ANM2, T_64, T_65, T_25, T_B7, T_8C, T_51, T_LAN, T_LAUS };
static const char* const ALIAS[][2] = {{"37", "64"}, {"35", "65"}, {"b5", "25"}, {"91", "b7"}, {"c9", "anm2"}};

static constexpr int64_t SLOT_US = 497600, ANTWORT_US = 150000;
static constexpr int SLOTS = 12, SLOTS_B7 = 62;
static constexpr int64_t SESSION_TIMEOUT_US = 300000000, SESSION_MAX_US = 3600000000LL, LOGIN_PAUSE_US = 2985000;
static volatile int64_t sessionLimitUs = SESSION_TIMEOUT_US;   // `tx session [now] <min>`: bis 60 min (beaufsichtigt)
static constexpr int SESSION_MAX_CMD = 12, MAX_MISSES = 3;
static constexpr int64_t FEN_OFFSET_US = 250000, FEN_TIMEOUT_US = 180000000, FEN_CMD_TIMEOUT_US = 300000000, FEN_ABSTAND_US = 3000000, FEN_TOLERANZ_US = 6000, FEN_SPAET_US = 20000;
static constexpr int FEN_MAX = 5, FEN_MAX_CMD = 3;
static constexpr int64_t UEB_STILL_US = 6000000, UEB_LATE_US = 100000, UEB_TIMEOUT_US = 600000000;

static IBusPort* bus = nullptr;
static TxGate* gate = nullptr;
static int lead = 150, post = 150, fehl = 0;

// letzte Sendung und Antwort
static bool waiting = false;
static int waitCode = -1;
static int64_t sentUs = 0, lastAnswerUs = 0;
static char lastName[24] = "-";
static uint32_t sent = 0, answered = 0, refused = 0;
static const char* stopReason = "-";

// Befehlswarteschlange (gefüllt aus dem net-Task über reqBuf, abgearbeitet im Bus-Task)
struct Cmd { uint8_t p[8]; uint8_t m; char name[28]; };
static Cmd queue[8];
static int qHead = 0, qN = 0;
static Cmd reqBuf[6];
static volatile int reqN = 0;

enum Mode { M_AUS, M_SESSION, M_FENSTER, M_UEB, M_MAP };
static volatile int mode = M_AUS;
static volatile int startReq = 0;   // 1 session, 2 session now, 3 fenster, 4 fenster cmd, 5 uebernahme, 6 map, 7 map puls
static volatile int stopReq = 0;    // 1 = Ablauf beenden (off), 2 = lock
static volatile int rawReq = -1;    // Index in TEL, 100 = hexBuf
static Cmd hexBuf;
static volatile bool uebGo = false;

// Sitzung
static int slot = 0, loginStep = 0, misses = 0, cmdSent = 0, slots91 = 0;
static bool noCmd = false;
static int64_t nextUs = 0, deadline = 0, t0 = 0, cycleStartUs = 0;
// Fenster
static bool fenCmd = false, fenPending = false, fenNurB5 = false;
static int64_t fenOffsetUs = FEN_OFFSET_US, fenSendAt = 0, fenNextOk = 0, lastGriffinUs = 0;
static int fenSent = 0, fenAnswers = 0;
// Übernahme
static int64_t uebT64 = 0;
// map
struct MapW { uint8_t tel; int16_t puls; };   // puls < 0: aktuelle Einstellung
static const MapW MAPW_ALLE[] = {
  {T_LAN, -1}, {T_LAUS, -1}, {T_25, -1}, {T_64, -1}, {T_65, -1}, {T_B7, -1}, {T_ANM2, -1}, {T_ANM, -1}, {T_25, -1},
  {T_64, -1}, {T_65, -1}, {T_8C, -1}, {T_51, -1}, {T_LAN, -1}, {T_25, -1}, {T_LAUS, -1}, {T_64, -1}, {T_65, -1},
};
static const MapW MAPW_PULS[] = {   // Startbit-Puls 0-80 µs, je drei Mal gemischt (protocol.md 32)
  {T_25, 0}, {T_25, 40}, {T_25, 20}, {T_25, 50}, {T_25, 30}, {T_25, 60}, {T_25, 35}, {T_25, 80}, {T_25, 45},
  {T_25, 45}, {T_25, 0}, {T_25, 60}, {T_25, 20}, {T_25, 35}, {T_25, 40}, {T_25, 80}, {T_25, 30}, {T_25, 50},
  {T_25, 30}, {T_25, 80}, {T_25, 0}, {T_25, 45}, {T_25, 20}, {T_25, 35}, {T_25, 50}, {T_25, 60}, {T_25, 40},
};
static const MapW* mapW = MAPW_ALLE;
static int mapN = 0, mapStep = 0, mapJa = 0;
static bool mapAns = false;

bool txReplayBusy() { return mode != M_AUS; }

void txReplayBegin(IBusPort& b, TxGate& g) { bus = &b; gate = &g; }

static void hex(char* o, size_t cap, const uint8_t* d, size_t n) {
  size_t k = 0; o[0] = 0;
  for (size_t i = 0; i < n && k + 4 < cap; i++) k += snprintf(o + k, cap - k, "%s%02X", i ? " " : "", d[i]);
}

static void end(const char* why) {
  if (mode == M_AUS) return;
  mode = M_AUS; waiting = false; qN = 0; fenPending = false; stopReason = why;
  gate->lock();
  Con.printf("# tx: %s, Freigabe zurückgenommen\n", why);
}

// Ein Telegramm (Code + Daten) senden, Echo protokollieren; die Antwort erkennt txReplayOnTelegram
static bool sendPayload(const uint8_t* p, size_t m, const char* name) {
  uint8_t t[24]; size_t n = tf::build(p, m, t, sizeof t);
  if (!n) { Con.printf("# tx: Telegramm %s nicht baubar\n", name); return false; }
  adcProbeOnTx();
  bus->setTxTiming(lead, post, fehl);
  TxResult r = gate->send(*bus, t, n);
  sentUs = esp_timer_get_time();
  snprintf(lastName, sizeof lastName, "%s", name);
  if (r != TxResult::OK) {
    refused++;
    const char* why = r == TxResult::GESPERRT_BUILD ? "Build-Flag fehlt" : r == TxResult::GESPERRT_LAUFZEIT ? "nicht freigegeben"
                    : r == TxResult::BEDIENTEIL_AKTIV ? "Bedienteil nicht als abgezogen gemeldet" : "Sendefehler";
    if (mode != M_AUS) end(why); else Con.printf("# tx: abgelehnt (%s)\n", why);
    return false;
  }
  sent++; waiting = true; waitCode = p[0];
  uint8_t e[48]; size_t en = bus->lastTxEcho(e, sizeof e);
  char ht[80], he[150]; hex(ht, sizeof ht, t, n); hex(he, sizeof he, e, en);
  Con.printf("# tx %s: %s (Puls %d µs) Echo %s%s\n", name, ht, fehl, en ? he : "nichts", en == n && !memcmp(e, t, n) ? " = gesendet" : " ABWEICHEND");
  return true;
}
static bool sendTel(int i) { return sendPayload(TEL[i].p, TEL[i].m, TEL[i].name); }

static bool popCmd() {   // nächsten vorgemerkten Befehl senden
  if (!qN) return false;
  Cmd& c = queue[qHead]; qHead = (qHead + 1) % 8; qN--;
  return sendPayload(c.p, c.m, c.name);
}

static void startSession(bool login, bool ohneBefehle, int64_t now, int64_t firstSlotUs) {
  mode = M_SESSION; noCmd = ohneBefehle; misses = 0; cmdSent = 0; slots91 = 0; waiting = false;
  deadline = now + sessionLimitUs; t0 = now; lastAnswerUs = now; cycleStartUs = 0;
  if (login) { loginStep = 1; nextUs = now; } else { loginStep = 0; slot = 0; nextUs = firstSlotUs; }
}

void txReplayTick() {
  if (!gate) return;
  int64_t now = esp_timer_get_time();
  int sr = stopReq;
  if (sr) { stopReq = 0; if (mode != M_AUS) end(sr == 2 ? "abgebrochen durch tx lock" : "abgebrochen"); }
  int rn = reqN;   // vorgemerkte Befehle übernehmen
  if (rn) {
    for (int i = 0; i < rn; i++) {
      if (qN >= 8) { Con.printf("# tx: Warteschlange voll, %s verworfen\n", reqBuf[i].name); continue; }
      queue[(qHead + qN) % 8] = reqBuf[i]; qN++;
    }
    reqN = 0;
  }
  if (waiting && now - sentUs > ANTWORT_US) { waiting = false; Con.printf("# tx: keine Antwort auf %s\n", lastName); }
  if (liveActive() && (rawReq >= 0 || startReq)) { rawReq = -1; startReq = 0; Con.printf("# tx: Schreibmodus (live) aktiv, erst 'live aus'\n"); return; }
  int rr = rawReq;
  if (rr >= 0) { rawReq = -1; if (rr == 100) sendPayload(hexBuf.p, hexBuf.m, hexBuf.name); else sendTel(rr); return; }

  int st = startReq;
  if (st) {
    startReq = 0;
    if (mode != M_AUS) Con.printf("# tx: erst laufenden Ablauf beenden (tx session off / tx lock)\n");
    else if (st <= 2 || st >= 6) {
      if (!gate->unlocked() || !gate->abgezogen()) Con.printf("# tx: erst 'tx unlock' und 'tx abgezogen 1'\n");
      else if (st <= 2) {
        startSession(st == 1, false, now, now);
        Con.printf("# tx session%s: %sRaster 64/65/25 alle %d Slots (497,6 ms), Befehle mit tx luefter|verdampfer|licht|ofen|temp|dauer|feuchte, höchstens %d Befehle und %d s, Ende nach %d Zyklen ohne Antwort\n",
                   st == 2 ? " now" : "", st == 1 ? "Anmeldung, Anmeldung 2 nach 0,5 s, 3 s Pause, dann " : "", SLOTS, SESSION_MAX_CMD, (int)(sessionLimitUs / 1000000), MAX_MISSES);
      } else {
        mode = M_MAP; mapW = st == 7 ? MAPW_PULS : MAPW_ALLE; mapN = st == 7 ? (int)(sizeof MAPW_PULS / sizeof MAPW_PULS[0]) : (int)(sizeof MAPW_ALLE / sizeof MAPW_ALLE[0]);
        mapStep = 0; mapJa = 0; nextUs = now; deadline = now + 120000000;
        Con.printf("# tx map%s: %d Telegramme im Abstand 497,6 ms, je ANTWORT oder keine\n", st == 7 ? " puls" : "", mapN);
      }
    } else if (st <= 4) {
      if (!gate->unlocked() || !gate->mitBedienteil()) Con.printf("# tx fenster: erst 'tx unlock' und 'tx mitbedienteil 1'\n");
      else {
        mode = M_FENSTER; fenCmd = st == 4; fenSent = 0; fenAnswers = 0; fenPending = false; lastGriffinUs = 0; fenNextOk = 0; waiting = false;
        deadline = now + (fenCmd ? FEN_CMD_TIMEOUT_US : FEN_TIMEOUT_US);
        Con.printf(fenCmd ? "# tx fenster cmd: scharf (Bedienteil angesteckt), 300 s, höchstens %d Befehle, je %d ms nach einer regelmäßigen Griffin-Abfrage\n"
                          : "# tx fenster: scharf (Bedienteil angesteckt), höchstens %d Abfragen in 180 s, je %d ms nach einer regelmäßigen Griffin-Abfrage\n",
                   fenCmd ? FEN_MAX_CMD : FEN_MAX, (int)(fenOffsetUs / 1000));
      }
    } else {
      if (!gate->unlocked() || !gate->abgezogen()) Con.printf("# tx uebernahme: erst 'tx unlock' und 'tx abgezogen 1' (der ESP sendet erst, wenn das Bedienteil verstummt ist)\n");
      else { mode = M_UEB; uebT64 = 0; lastGriffinUs = 0; uebGo = false; waiting = false; deadline = now + UEB_TIMEOUT_US;
             Con.printf("# tx uebernahme: scharf, läuft passiv im Griffin-Raster mit; Bedienteil per Schalter trennen, dann setzt der ESP mit 64/65/25 fort (oder 'tx uebernahme go'), höchstens 10 min\n"); }
    }
    return;
  }

  if (mode == M_UEB) {
    if (now > deadline) { end("Übernahme: Zeitlimit (Bedienteil nicht verstummt)"); return; }
    int64_t cyc = SLOTS * SLOT_US;
    bool late = uebT64 && now > uebT64 + cyc + UEB_LATE_US;   // erwarteter Griffin-64 bleibt 100 ms aus
    bool still = late || (!uebT64 && lastGriffinUs && now - lastGriffinUs > UEB_STILL_US);
    if (!(uebGo || still)) return;
    int64_t nx = late || !uebT64 ? now : uebT64;
    while (nx < now) nx += cyc;
    startSession(false, true, now, nx);
    Con.printf("# tx uebernahme: Bedienteil %s, ESP setzt in %.2f s mit 64/65/25 im Raster fort (ohne Befehle, höchstens 300 s)\n", late ? "fehlt (erwarteter 64 +100 ms)" : uebGo ? "per 'go' ersetzt" : "verstummt", (nx - now) / 1e6);
    uebGo = false;
    return;
  }

  if (mode == M_FENSTER) {
    if (now > deadline) { end("Fenster: Zeitlimit"); return; }
    if (fenPending && now >= fenSendAt) {
      fenPending = false;
      if (now - fenSendAt > FEN_SPAET_US) { Con.printf("# tx fenster: Fenster verpasst (%lld ms zu spät)\n", (long long)((now - fenSendAt) / 1000)); return; }
      bool ok = fenCmd ? popCmd() : sendTel(T_64 + fenSent % 3);
      if (ok) { fenSent++; fenNextOk = now + FEN_ABSTAND_US; Con.printf("# tx fenster: %d/%d gesendet\n", fenSent, fenCmd ? FEN_MAX_CMD : FEN_MAX); }
      return;
    }
    if (fenSent >= (fenCmd ? FEN_MAX_CMD : FEN_MAX) && !waiting && !qN) {
      Con.printf("# tx fenster: %d gesendet, %d Antworten\n", fenSent, fenAnswers);
      end("Fenster fertig");
    }
    return;
  }

  if (mode == M_MAP) {
    if (now > deadline) { end("map: Zeitlimit"); return; }
    if (now < nextUs) return;
    if (mapStep > 0) {
      const MapW& pv = mapW[mapStep - 1];
      mapJa += mapAns;
      Con.printf("# tx map: %-12s Puls %2d µs  %s\n", TEL[pv.tel].name, pv.puls < 0 ? fehl : pv.puls, mapAns ? "ANTWORT" : "keine");
    }
    if (mapStep >= mapN) { Con.printf("# tx map: fertig, %d von %d beantwortet\n", mapJa, mapN); end("map beendet"); return; }
    const MapW& it = mapW[mapStep];
    int alt = fehl; if (it.puls >= 0) fehl = it.puls;
    mapAns = false;
    bool ok = sendTel(it.tel);
    fehl = alt;
    if (!ok) return;
    mapStep++; nextUs = now + SLOT_US;
    return;
  }

  if (mode != M_SESSION) return;
  if (now > deadline) { end("Sitzung: Zeitlimit"); return; }
  if (now < nextUs) return;
  if (loginStep == 1) { if (!sendTel(T_ANM)) return; loginStep = 2; nextUs = now + SLOT_US; return; }
  if (loginStep == 2) { if (!sendTel(T_ANM2)) return; loginStep = 0; slot = 0; nextUs = now + LOGIN_PAUSE_US; return; }
  nextUs += SLOT_US; if (nextUs < now) nextUs = now + SLOT_US;
  if (slot == 0) {   // Zyklusbeginn: wurde im letzten Zyklus etwas beantwortet?
    if (cycleStartUs && lastAnswerUs < cycleStartUs) {
      if (++misses >= MAX_MISSES) { end("Sitzung verloren (keine Antwort in 3 Zyklen)"); return; }
      Con.printf("# tx session: Zyklus ohne Antwort (%d/%d)\n", misses, MAX_MISSES);
    } else if (cycleStartUs) misses = 0;
    cycleStartUs = now;
  }
  slots91++;
  if (slot <= 2) { if (!sendTel(T_64 + slot)) return; }
  else if (slots91 >= SLOTS_B7 && !qN) { slots91 = 0; if (!sendTel(T_B7)) return; }   // wie das Griffin alle 62 Slots (30,85 s)
  else if (qN && !noCmd) {
    if (!popCmd()) return;
    if (++cmdSent == SESSION_MAX_CMD) Con.printf("# tx session: Befehlslimit erreicht (%d), weitere Befehle werden abgelehnt (Abschalten geht immer)\n", cmdSent);
  }
  slot = (slot + 1) % SLOTS;
}

void txReplayOnTelegram(const Telegram& t) {
  if (!gate) return;
  bool fremd = t.a.len > 0 && !t.own && t.crc_a == 1;   // Bedienteil-Telegramm, das nicht von uns stammt
  if (fremd) {
    lastGriffinUs = t.t_us;
    int c = t.a.code();
    if (mode == M_UEB) {   // Raster mitschreiben: Zeit der Abfrage 64 (65 = +1 Slot, 25 = +2 Slots)
      if (c == code::Q_STATUS) uebT64 = t.t_us; else if (c == code::Q_IST) uebT64 = t.t_us - SLOT_US; else if (c == code::Q_NACHLAUF) uebT64 = t.t_us - 2 * SLOT_US;
      return;
    }
    if (mode == M_FENSTER) {   // nur nach regelmäßigen Abfragen ein Fenster planen
      bool abfrage = c == code::Q_STATUS || c == code::Q_IST || c == code::Q_NACHLAUF;
      if (abfrage && (!fenNurB5 || c == code::Q_NACHLAUF) && !fenPending && !waiting && t.t_us >= fenNextOk && (fenCmd ? qN > 0 : true)) { fenSendAt = t.t_us + fenOffsetUs; fenPending = true; }
      return;
    }
    if (mode != M_AUS) { end("fremder Sender (Bedienteil aktiv?)"); return; }
  }
  if (!t.own || !waiting || t.crc_b != 1 || t.b.code() != waitCode) return;
  waiting = false; answered++; lastAnswerUs = esp_timer_get_time(); mapAns = true;
  if (mode == M_FENSTER) fenAnswers++;
  Con.printf("# tx: Antwort der LE auf %s\n", lastName);
}

// Befehl vormerken (net-Task). Rückgabe false, wenn noch nicht übernommen. aus = Abschaltbefehl: zählt nicht gegen das Befehlslimit,
// damit Ofen/Verdampfer/Lüfter immer abschaltbar bleiben.
static bool vormerken(const Cmd* c, int n, bool aus = false) {
  if (liveActive()) { Con.printf("# tx: Schreibmodus (live) aktiv, erst 'live aus'\n"); return false; }
  if (mode != M_SESSION && mode != M_FENSTER) { Con.printf("# tx: Befehle nur in einer Sitzung ('tx session') oder im Fenster ('tx fenster cmd')\n"); return false; }
  if (mode == M_SESSION && noCmd) { Con.printf("# tx: diese Sitzung (Übernahme) sendet keine Befehle\n"); return false; }
  if (mode == M_SESSION && !aus && cmdSent + qN + n > SESSION_MAX_CMD) { Con.printf("# tx: Befehlslimit (%d je Sitzung)\n", SESSION_MAX_CMD); return false; }
  if (mode == M_FENSTER && (!fenCmd || (!aus && fenSent + qN + n > FEN_MAX_CMD))) { Con.printf("# tx: im Fenster nur mit 'tx fenster cmd', höchstens %d Befehle\n", FEN_MAX_CMD); return false; }
  if (reqN) { Con.printf("# tx: vorige Befehle noch nicht übernommen, gleich noch einmal\n"); return false; }
  for (int i = 0; i < n; i++) reqBuf[i] = c[i];
  reqN = n;
  for (int i = 0; i < n; i++) Con.printf("# tx: %s vorgemerkt\n", c[i].name);
  return true;
}
static Cmd mk(const char* name, std::initializer_list<uint8_t> p) {
  Cmd c; c.m = 0; for (uint8_t b : p) if (c.m < sizeof c.p) c.p[c.m++] = b;
  snprintf(c.name, sizeof c.name, "%s", name);
  return c;
}

void txCommand(const char* a) {
  while (*a == ' ') a++;
  int n = 0, n2 = 0;
  char w[16] = "";
  if (!strcmp(a, "status") || !*a) {
    Con.printf("# tx fehlstart=%d µs vorlauf=%d µs nachlauf=%d µs\n", fehl, lead, post);
    Con.printf("# tx build=%s freigabe=%s abgezogen=%s mitbedienteil=%s ablauf=%s warteschlange=%d gesendet=%lu antworten=%lu abgelehnt=%lu letzter_stopp=%s\n",
               TxGate::buildAllowed ? "ERLAUBT" : "gesperrt", gate->unlocked() ? "ja" : "nein", gate->abgezogen() ? "ja" : "nein", gate->mitBedienteil() ? "ja" : "nein",
               mode == M_AUS ? "aus" : mode == M_SESSION ? "sitzung" : mode == M_FENSTER ? "fenster" : mode == M_UEB ? "uebernahme" : "map", qN, (unsigned long)sent, (unsigned long)answered, (unsigned long)refused, stopReason);
  }
  else if (!strcmp(a, "unlock")) Con.printf(gate->unlock() ? "# tx: Laufzeitfreigabe gesetzt\n" : "# tx: gesperrt, Build-Flag SAUNA_TX_BUILD_ALLOWED fehlt\n");
  else if (!strcmp(a, "lock")) { stopReq = 2; gate->lock(); Con.printf("# tx: gesperrt\n"); }
  else if (sscanf(a, "abgezogen %d", &n) == 1) { gate->setBedienteilAbgezogen(n != 0); Con.printf("# tx: Bedienteil abgezogen=%d\n", n != 0); }
  else if (sscanf(a, "mitbedienteil %d", &n) == 1) { gate->setMitBedienteil(n != 0); Con.printf("# tx: Ausnahme 'Bedienteil angesteckt' = %d (nur für 'tx fenster', lock setzt zurück)\n", n != 0); }
  else if (sscanf(a, "fehlstart %d", &n) == 1) { if (n < 0 || n > 200) Con.printf("# tx fehlstart: 0-200 µs\n"); else { fehl = n; Con.printf("# tx: Startbit-Puls %d µs vor jedem Telegramm (nur Test; 0 = wie das Griffin)\n", n); } }
  else if (sscanf(a, "timing %d %d", &n, &n2) == 2) { lead = n < 0 ? 0 : n > 2000 ? 2000 : n; post = n2 < 0 ? 0 : n2 > 1000 ? 1000 : n2; Con.printf("# tx: Ruhepegel vor dem Startbit %d µs, nach dem Stoppbit %d µs\n", lead, post); }
  else if (!strncmp(a, "raw ", 4)) {
    const char* nm = a + 4;
    for (auto& al : ALIAS) if (!strcmp(nm, al[0])) nm = al[1];
    int f = -1; for (int i = 0; i < (int)(sizeof TEL / sizeof TEL[0]); i++) if (!strcmp(nm, TEL[i].name)) f = i;
    if (f < 0) { Con.printf("# tx raw:"); for (auto& t : TEL) Con.printf(" %s", t.name); Con.printf(" (Aliase 37 35 b5 91 c9)\n"); }
    else if (mode != M_AUS) Con.printf("# tx raw: erst laufenden Ablauf beenden\n");
    else rawReq = f;
  }
  else if (!strncmp(a, "hex ", 4)) {   // Code + Daten als Hex, Kopf und CRC ergänzt die Firmware
    Cmd c; c.m = 0; const char* p = a + 4; unsigned v; int k;
    while (c.m < sizeof c.p && sscanf(p, " %2x%n", &v, &k) == 1) { c.p[c.m++] = (uint8_t)v; p += k; }
    if (!c.m) Con.printf("# tx hex: Code und Daten als Hex, z. B. 'tx hex 32 01'\n");
    else {
      snprintf(c.name, sizeof c.name, "hex %02X%s", c.p[0], c.m > 1 ? " …" : "");
      if (mode == M_AUS) { hexBuf = c; rawReq = 100; }
      else vormerken(&c, 1);   // in Sitzung/Fenster als Befehl im nächsten freien Slot
    }
  }
  else if (!strcmp(a, "session") || sscanf(a, "session %d", &n) == 1) { int m = !strcmp(a, "session") ? 5 : n; if (m < 1 || m > 60) Con.printf("# tx session [now] [1-60 min]\n"); else { sessionLimitUs = (int64_t)m * 60000000; startReq = 1; } }
  else if (!strcmp(a, "session now") || sscanf(a, "session now %d", &n) == 1) { int m = !strcmp(a, "session now") ? 5 : n; if (m < 1 || m > 60) Con.printf("# tx session [now] [1-60 min]\n"); else { sessionLimitUs = (int64_t)m * 60000000; startReq = 2; } }
  else if (!strcmp(a, "session off") || !strcmp(a, "fenster off") || !strcmp(a, "uebernahme off") || !strcmp(a, "map off")) { if (mode != M_AUS) stopReq = 1; else Con.printf("# tx: kein Ablauf aktiv\n"); }
  else if (!strcmp(a, "fenster")) startReq = 3;
  else if (!strcmp(a, "fenster cmd")) startReq = 4;
  else if (!strcmp(a, "uebernahme")) startReq = 5;
  else if (!strcmp(a, "uebernahme go")) { if (mode == M_UEB) uebGo = true; else Con.printf("# tx uebernahme: nicht scharf\n"); }
  else if (!strcmp(a, "map")) startReq = 6;
  else if (!strcmp(a, "map puls")) startReq = 7;
  else if (sscanf(a, "foffset %d", &n) == 1) {
    if (n < 100 || n > (fenNurB5 ? 4000 : 400)) Con.printf("# tx foffset: 100-400 ms, mit 'tx fnur b5' bis 4000 ms\n");
    else { fenOffsetUs = (int64_t)n * 1000; Con.printf("# tx: Fenster-Versatz %d ms nach Beginn der Abfrage\n", n); }
  }
  else if (!strncmp(a, "fnur ", 5)) { fenNurB5 = !strcmp(a + 5, "b5"); if (!fenNurB5 && fenOffsetUs > 400000) fenOffsetUs = FEN_OFFSET_US; Con.printf("# tx: Fenster nur nach 25 (B5): %s\n", fenNurB5 ? "ja" : "nein"); }
  else if (sscanf(a, "ofen ein %d %d", &n, &n2) == 2) {   // wie das Griffin: Soll-Temperatur, Dauer, Ofen ein, 24 …, 96 … in aufeinanderfolgenden Slots (Mitschnitt 32a)
    if (n < 40 || n > 110 || n2 < 1 || n2 > 360) { Con.printf("# tx ofen ein <40-110 °C> <1-360 min>\n"); return; }   // (Verdampfer: tx verdampfer ein <%%> <min>)
    int tv = n * 10, ds = n2 * 60;
    Cmd c[5] = {mk("Soll-Temperatur", {code::TEMP, (uint8_t)(tv & 0xFF), (uint8_t)(tv >> 8)}), mk("Dauer", {code::DAUER, (uint8_t)(ds & 0xFF), (uint8_t)(ds >> 8)}),
                mk("Ofen ein", {code::OFEN, 0x01}), mk("Nachlaufzeit 45 min", {code::NACHLAUFZEIT, 0, 0, 0, 0, 0x8C, 0x0A}), mk("Zusatz 96", {code::ZUSATZ_96, 0, 0, 0x01})};
    vormerken(c, 5);
  }
  else if (sscanf(a, "verdampfer ein %d %d", &n, &n2) == 2) {   // wie das Griffin ohne Ofen ein: Soll-Feuchte, Soll-T 40 °C, Dauer, Verdampfer an, 24 …, 96 … (Hypothese, protocol.md 34)
    if (n < 20 || n > 100 || n2 < 1 || n2 > 360) { Con.printf("# tx verdampfer ein <20-100 %%> <1-360 min>\n"); return; }
    int ds = n2 * 60;
    Cmd c[6] = {mk("Soll-Feuchte", {code::FEUCHTE, (uint8_t)n}), mk("Soll-Temperatur", {code::TEMP, 0x90, 0x01}), mk("Dauer", {code::DAUER, (uint8_t)(ds & 0xFF), (uint8_t)(ds >> 8)}),
                mk("Verdampfer an", {code::VERDAMPFER, 0x01}), mk("Nachlaufzeit 45 min", {code::NACHLAUFZEIT, 0, 0, 0, 0, 0x8C, 0x0A}), mk("Zusatz 96", {code::ZUSATZ_96, 0, 0, 0x01})};
    vormerken(c, 6);
  }
  else if (sscanf(a, "%15s", w) == 1 && (!strcmp(w, "luefter") || !strcmp(w, "verdampfer") || !strcmp(w, "licht") || !strcmp(w, "ofen"))) {
    const char* arg = a + strlen(w); while (*arg == ' ') arg++;
    int v = !strcmp(arg, "an") || !strcmp(arg, "ein") ? 1 : !strcmp(arg, "aus") ? 0 : -1;
    if (v == 1 && !strcmp(w, "ofen")) v = -1;   // Ofen nur mit Sollwerten einschalten (tx ofen ein <°C> <min>)
    if (v < 0) { Con.printf("# tx %s an|aus%s\n", w, !strcmp(w, "ofen") ? " (oder: tx ofen ein <°C> <min>)" : ""); return; }
    uint8_t c = !strcmp(w, "luefter") ? code::LUEFTER : !strcmp(w, "verdampfer") ? code::VERDAMPFER : !strcmp(w, "licht") ? code::LICHT : code::OFEN;
    char nm[28]; snprintf(nm, sizeof nm, "%s %s", w, v ? "an" : "aus");
    if (c == code::OFEN && !v) { Cmd cs[2] = {mk("Ofen aus", {code::OFEN, 0x00}), mk("Dauer 0", {code::DAUER, 0, 0})}; vormerken(cs, 2, true); }   // wie das Griffin: 22 00, dann 1E 00 00
    else { Cmd cs[1] = {mk(nm, {c, (uint8_t)v})}; vormerken(cs, 1, !v); }
  }
  else if (!strcmp(a, "nachlauf aus")) { Cmd cs[1] = {mk("Nachlauf aus", {code::NACHLAUF_AUS})}; vormerken(cs, 1, true); }   // wie das Bedienteil (protocol.md 35)
  else if (sscanf(a, "temp %d", &n) == 1) {
    if (n < 40 || n > 110) Con.printf("# tx temp: 40-110 °C\n");
    else { int tv = n * 10; Cmd cs[1] = {mk("Soll-Temperatur", {code::TEMP, (uint8_t)(tv & 0xFF), (uint8_t)(tv >> 8)})}; vormerken(cs, 1); }
  }
  else if (sscanf(a, "dauer %d", &n) == 1) {
    if (n < 0 || n > 360) Con.printf("# tx dauer: 0-360 min (0 = aus)\n");
    else { int ds = n * 60; Cmd cs[1] = {mk("Dauer", {code::DAUER, (uint8_t)(ds & 0xFF), (uint8_t)(ds >> 8)})}; vormerken(cs, 1); }
  }
  else if (sscanf(a, "feuchte %d", &n) == 1) {
    if (n < 20 || n > 100) Con.printf("# tx feuchte: 20-100 %%\n");
    else { Cmd cs[1] = {mk("Soll-Feuchte", {code::FEUCHTE, (uint8_t)n})}; vormerken(cs, 1); }
  }
  else Con.printf("# tx: status | unlock | lock | abgezogen <0|1> | mitbedienteil <0|1> | raw <name> | hex <Code Daten…> | session [now] [min] | session off | luefter|verdampfer|licht|ofen an|aus | ofen ein <°C> <min> | verdampfer ein <%%> <min> | nachlauf aus | temp <°C> | dauer <min> | feuchte <%%> | fenster [cmd|off] | foffset <ms> | fnur b5|alle | uebernahme [go|off] | map [puls|off] | fehlstart <µs> | timing <vor_us> <nach_us>\n");
}
#endif

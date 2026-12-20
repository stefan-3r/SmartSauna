#include "adc_probe.h"
#if FEATURE_DEVTOOLS && FEATURE_ADC
#include <Arduino.h>
#include <algorithm>
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_continuous.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_timer.h"
#include "console.h"

static int pinA = PIN_ADC_A, pinB = PIN_ADC_B;
static float ratio = ADC_DIV_RATIO;
static adc_oneshot_unit_handle_t h = nullptr;
static adc_cali_handle_t cali = nullptr;
static adc_channel_t chA, chB;
static TaskHandle_t task = nullptr;

// Rohproben (12 Bit) im Heap, 4 Byte je Wertepaar. Größe passt sich dem freien Heap an (ein erster Versuch mit 19 KB scheiterte: "Speicher fehlt").
static uint16_t* rawA = nullptr;
static uint16_t* rawB = nullptr;
static int capMax = 0;       // angelegte Größe (Paare)
static int nBuf = 0;         // Proben der letzten Aufnahme
static uint32_t durUs = 0;   // Dauer der letzten Aufnahme
static uint32_t gapMax = 0, gapBig = 0;   // größter Abstand zweier Wertepaare in µs, Anzahl Abstände über 250 µs (Unterbrechung durch andere Tasks)

static volatile uint32_t reqMs = 0;
static const char* reqTag = "";
static volatile int armed = 0;        // 0 = nichts, 1 = nächste eigene Sendung, 2 = nächste Griffin-Antwortabfrage
static volatile int64_t griffinAt = 0;
static volatile int ownLeft = 0;      // wie viele eigene Sendungen noch aufgenommen werden (`adc own <n>`)

static void deinit() {
  if (cali) { adc_cali_delete_scheme_line_fitting(cali); cali = nullptr; }
  if (h) { adc_oneshot_del_unit(h); h = nullptr; }
}

static bool adcInit() {
  if (h) return true;
  adc_unit_t ua, ub;
  adc_channel_t ca, cb;
  if (adc_oneshot_io_to_channel(pinA, &ua, &ca) != ESP_OK || ua != ADC_UNIT_1) return false;   // ADC2 kollidiert mit dem WLAN
  if (adc_oneshot_io_to_channel(pinB, &ub, &cb) != ESP_OK || ub != ADC_UNIT_1 || cb == ca) return false;
  adc_oneshot_unit_init_cfg_t uc = {};
  uc.unit_id = ADC_UNIT_1;
  uc.ulp_mode = ADC_ULP_MODE_DISABLE;
  if (adc_oneshot_new_unit(&uc, &h) != ESP_OK) { h = nullptr; return false; }
  adc_oneshot_chan_cfg_t cc = {};
  cc.atten = ADC_ATTEN_DB_12;   // ca. 0 bis 3,1 V am Pin
  cc.bitwidth = ADC_BITWIDTH_DEFAULT;
  if (adc_oneshot_config_channel(h, ca, &cc) != ESP_OK || adc_oneshot_config_channel(h, cb, &cc) != ESP_OK) { deinit(); return false; }
  adc_cali_line_fitting_config_t lf = {};
  lf.unit_id = ADC_UNIT_1;
  lf.atten = ADC_ATTEN_DB_12;
  lf.bitwidth = ADC_BITWIDTH_DEFAULT;
  if (adc_cali_create_scheme_line_fitting(&lf, &cali) != ESP_OK) cali = nullptr;   // ohne Kalibrierung: lineare Näherung
  chA = ca; chB = cb;
  return true;
}

static int toBusMv(int raw) {
  int mv = 0;
  if (!cali || adc_cali_raw_to_voltage(cali, raw, &mv) != ESP_OK) mv = raw * 3100 / 4095;
  return (int)(mv * ratio);
}

// Perzentile aus Histogrammen (25-mV-Klassen), damit kein Sortierspeicher nötig ist.
static constexpr int BIN_MV = 25;
static constexpr int A_MIN = -1000, A_MAX = 7000;       // A und B: -1 bis 7 V am Bus
static constexpr int D_MIN = -7000, D_MAX = 7000;       // A-B
static uint16_t hA[(A_MAX - A_MIN) / BIN_MV], hB[(A_MAX - A_MIN) / BIN_MV], hD[(D_MAX - D_MIN) / BIN_MV];

static int bin(int mv, int lo, int hi) { if (mv < lo) mv = lo; if (mv >= hi) mv = hi - 1; return (mv - lo) / BIN_MV; }
static int pct(const uint16_t* h, int nb, int lo, int n, int per100) {   // Perzentil in Prozent (0-100)
  int target = (int)((long)n * per100 / 100), cum = 0;
  for (int i = 0; i < nb; i++) { cum += h[i]; if (cum > target) return lo + i * BIN_MV + BIN_MV / 2; }
  return lo + nb * BIN_MV;
}

static void report(const char* tag) {
  int n = nBuf;
  if (n < 20) { Con.printf("# adc[%s]: zu wenige Proben (%d)\n", tag, n); return; }
  memset(hA, 0, sizeof hA); memset(hB, 0, sizeof hB); memset(hD, 0, sizeof hD);
  int a0 = 0, b0 = 0, k = n < 10 ? n : 10, hi = 0, lo = 0;
  for (int i = 0; i < n; i++) {
    int a = toBusMv(rawA[i]), b = toBusMv(rawB[i]);
    if (i < k) { a0 += a; b0 += b; }
    hA[bin(a, A_MIN, A_MAX)]++; hB[bin(b, A_MIN, A_MAX)]++; hD[bin(a - b, D_MIN, D_MAX)]++;
    if (a - b > 1000) hi++;
    if (a - b < -1000) lo++;
  }
  a0 /= k; b0 /= k;
  const int nbA = (A_MAX - A_MIN) / BIN_MV, nbD = (D_MAX - D_MIN) / BIN_MV;
  int dt = (int)(durUs / (unsigned)n);
  { long sa = 0, sb = 0; int amin = 99999, amax = -99999, bmin = 99999, bmax = -99999;   // Mittelwert/Extrema je Kanal (zum Kalibrieren an statischen Spannungen)
    for (int i = 0; i < n; i++) { int a = toBusMv(rawA[i]), b = toBusMv(rawB[i]); sa += a; sb += b; if (a < amin) amin = a; if (a > amax) amax = a; if (b < bmin) bmin = b; if (b > bmax) bmax = b; }
    Con.printf("# adc[%s] roh: A mittel=%ld min=%d max=%d (Rohwert min/max %d/%d) | B mittel=%ld min=%d max=%d | Abstand max=%lu us, >250 us: %lu mal\n", tag, sa / n, amin, amax,
               (int)*std::min_element(rawA, rawA + n), (int)*std::max_element(rawA, rawA + n), sb / n, bmin, bmax, (unsigned long)gapMax, (unsigned long)gapBig); }
  Con.printf("# adc[%s]: n=%d dt=%d us | Ruhe(vorn) A=%d B=%d mV | A p2/p98=%d/%d B p2/p98=%d/%d | A-B p2/p50/p98=%d/%d/%d | >+1V:%d <-1V:%d Proben (mV am Bus gegen Gelb, Teiler x%d/100)\n",
             tag, n, dt, a0, b0, pct(hA, nbA, A_MIN, n, 2), pct(hA, nbA, A_MIN, n, 98), pct(hB, nbA, A_MIN, n, 2), pct(hB, nbA, A_MIN, n, 98),
             pct(hD, nbD, D_MIN, n, 2), pct(hD, nbD, D_MIN, n, 50), pct(hD, nbD, D_MIN, n, 98), hi, lo, (int)(ratio * 100.0f + 0.5f));
}

static bool allocBuf();
static constexpr uint32_t DMA_HZ = 80000;   // Gesamtrate, je Kanal die Hälfte (25 µs je Paar)

static void captureDma(uint32_t ms, const char* tag) {
  Con.printf("# adc: Aufnahme %lu ms DMA (%s) startet\n", (unsigned long)ms, tag);
  deinit();   // Einzelmess-Treiber und Kalibrierung weg, ADC1 gehört jetzt dem DMA-Treiber
  adc_unit_t ua, ub; adc_channel_t ca, cb;
  if (adc_oneshot_io_to_channel(pinA, &ua, &ca) != ESP_OK || ua != ADC_UNIT_1 || adc_oneshot_io_to_channel(pinB, &ub, &cb) != ESP_OK || ub != ADC_UNIT_1 || ca == cb) {
    Con.printf("# adc: Pins %d/%d nicht verwendbar\n", pinA, pinB); return;
  }
  if (!allocBuf()) { Con.printf("# adc: Speicher fehlt\n"); return; }
  if (ms > 50) ms = 50;
  adc_continuous_handle_t dh = nullptr;
  adc_continuous_handle_cfg_t hc = {};
  hc.max_store_buf_size = 8192; hc.conv_frame_size = 256;
  if (adc_continuous_new_handle(&hc, &dh) != ESP_OK) { Con.printf("# adc: DMA-Treiber nicht verfügbar\n"); return; }
  adc_digi_pattern_config_t pat[2] = {};
  pat[0].atten = ADC_ATTEN_DB_12; pat[0].channel = ca; pat[0].unit = ADC_UNIT_1; pat[0].bit_width = ADC_BITWIDTH_12;
  pat[1] = pat[0]; pat[1].channel = cb;
  adc_continuous_config_t cfg = {};
  cfg.pattern_num = 2; cfg.adc_pattern = pat; cfg.sample_freq_hz = DMA_HZ; cfg.conv_mode = ADC_CONV_SINGLE_UNIT_1; cfg.format = ADC_DIGI_OUTPUT_FORMAT_TYPE1;
  if (adc_continuous_config(dh, &cfg) != ESP_OK || adc_continuous_start(dh) != ESP_OK) { Con.printf("# adc: DMA-Start fehlgeschlagen\n"); adc_continuous_deinit(dh); return; }
  adc_cali_line_fitting_config_t lf = {}; lf.unit_id = ADC_UNIT_1; lf.atten = ADC_ATTEN_DB_12; lf.bitwidth = ADC_BITWIDTH_DEFAULT;
  if (adc_cali_create_scheme_line_fitting(&lf, &cali) != ESP_OK) cali = nullptr;
  chA = ca; chB = cb;
  int n = 0, skip = 20; bool hasA = false; int curA = 0;
  uint8_t buf[256];
  int64_t t0 = esp_timer_get_time();
  while (n < capMax && esp_timer_get_time() - t0 < (int64_t)(ms + 30) * 1000) {
    uint32_t got = 0;
    if (adc_continuous_read(dh, buf, sizeof buf, &got, 20) != ESP_OK) continue;
    for (uint32_t i = 0; i + 1 < got && n < capMax; i += SOC_ADC_DIGI_RESULT_BYTES) {
      adc_digi_output_data_t* d = (adc_digi_output_data_t*)&buf[i];
      if (skip > 0) { skip--; continue; }   // erste Werte nach dem Start sind unsicher
      if (d->type1.channel == (uint16_t)ca) { curA = d->type1.data; hasA = true; }
      else if (d->type1.channel == (uint16_t)cb && hasA) { rawA[n] = (uint16_t)curA; rawB[n] = (uint16_t)d->type1.data; n++; hasA = false; }
      if ((int64_t)n * 2 * 1000000 / DMA_HZ > (int64_t)ms * 1000) { i = got; break; }
    }
    if ((int64_t)n * 2 * 1000000 / DMA_HZ > (int64_t)ms * 1000) break;
  }
  adc_continuous_stop(dh); adc_continuous_deinit(dh);
  nBuf = n; durUs = (uint32_t)((int64_t)n * 2 * 1000000 / DMA_HZ); gapMax = 0; gapBig = 0;
  Con.printf("# adc: %d Paare per DMA, %u Hz gesamt (%u us je Paar), Auswertung\n", n, (unsigned)DMA_HZ, (unsigned)(2000000 / DMA_HZ));
  report(tag);
}

void adcProbeRelease() {
  free(rawA); free(rawB); rawA = rawB = nullptr;
}

static bool allocBuf() {
  if (rawA) return true;
  for (int c = 2000; c >= 500; c /= 2) {
    rawA = (uint16_t*)malloc(c * sizeof(uint16_t));
    rawB = (uint16_t*)malloc(c * sizeof(uint16_t));
    if (rawA && rawB) { capMax = c; return true; }
    free(rawA); free(rawB); rawA = rawB = nullptr;
  }
  return false;
}

static bool dmaMode = false;   // `adc dma on`: kontinuierliche Aufnahme per DMA (feste Abtastrate, A und B abwechselnd) statt Einzelmessungen in einer Schleife
static void captureDma(uint32_t ms, const char* tag);

static void capture(uint32_t ms, const char* tag) {
  if (dmaMode) { captureDma(ms, tag); return; }
  Con.printf("# adc: Aufnahme %lu ms (%s) startet\n", (unsigned long)ms, tag);
  if (!adcInit()) { Con.printf("# adc: Pins %d/%d nicht verwendbar (nur ADC1: 32-39, zwei verschiedene) oder Init fehlgeschlagen\n", pinA, pinB); return; }
  if (ms > 80) ms = 80;
  if (ms < 5) ms = 5;
  if (!allocBuf()) { Con.printf("# adc: Speicher fehlt (frei %u B, größter Block %u B)\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap()); return; }
  Con.printf("# adc: init ok (A=CH%d B=CH%d, %s), Puffer %d Paare\n", (int)chA, (int)chB, cali ? "kalibriert" : "unkalibriert", capMax);
  int n = 0;
  gapMax = 0; gapBig = 0;
  int64_t t0 = esp_timer_get_time(), now = t0, prev = t0;
  while (n < capMax && now - t0 < (int64_t)ms * 1000) {
    int ra = 0, rb = 0;
    adc_oneshot_read(h, chA, &ra);
    adc_oneshot_read(h, chB, &rb);
    now = esp_timer_get_time();
    { uint32_t g = (uint32_t)(now - prev); prev = now; if (g > gapMax) gapMax = g; if (g > 250) gapBig++; }
    rawA[n] = (uint16_t)ra; rawB[n] = (uint16_t)rb;
    n++;
  }
  nBuf = n; durUs = (uint32_t)(now - t0);
  Con.printf("# adc: %d Proben in %lu us, Auswertung\n", n, (unsigned long)durUs);
  report(tag);
}

static void adcTask(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(2));
    uint32_t ms = reqMs;
    if (ms) { reqMs = 0; capture(ms, reqTag); continue; }
    if (armed == 2 && griffinAt && esp_timer_get_time() >= griffinAt) { griffinAt = 0; armed = 0; capture(70, "Griffin"); }
  }
}

// Stack 8 KB: 4 KB reichten vermutlich nicht für printf mit vielen Argumenten (Absturz bei `adc cap`).
void adcProbeBegin() { xTaskCreatePinnedToCore(adcTask, "adc", 8192, nullptr, 4, &task, 0); }

static void request(uint32_t ms, const char* tag) {
  reqTag = tag; reqMs = ms;
  if (task) xTaskNotifyGive(task);
}

void adcProbeOnTx() {
  if (armed == 1 && ownLeft > 0) { if (--ownLeft == 0) armed = 0; request(70, "eigene Sendung"); }
}

void adcProbeOnTelegram(const Telegram& t) {
  // Nach einer Griffin-Abfrage 64 kommt 498 ms später die Abfrage 65: die Aufnahme beginnt 6 ms davor und deckt Telegramm und Antwort ab.
  if (armed != 2 || t.own || t.crc_a != 1 || t.a.code() != 0x64) return;
  griffinAt = t.t_us + 498000 - 6000;
}

void adcProbeCommand(const char* a) {
  while (*a == ' ') a++;
  int x = 0, y = 0;
  float f = 0;
  if (!*a || !strcmp(a, "status"))
    Con.printf("# adc: A=GPIO%d B=GPIO%d Teiler=x%d/100 scharf=%s letzte Aufnahme n=%d (ADC1: 32-39; Teiler = Spannung am Bus / Spannung am Pin) stack_frei=%u B heap_frei=%u B groesster_block=%u B\n", pinA, pinB, (int)(ratio * 100.0f + 0.5f),
               armed == 1 ? "eigene Sendung" : armed == 2 ? "Griffin" : "nein", nBuf, task ? (unsigned)uxTaskGetStackHighWaterMark(task) : 0u, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
  else if (sscanf(a, "pins %d %d", &x, &y) == 2) { deinit(); pinA = x; pinB = y; Con.printf("# adc: Pins A=GPIO%d B=GPIO%d\n", pinA, pinB); }
  else if (sscanf(a, "ratio %f", &f) == 1 && f > 0.5f && f < 20.0f) { ratio = f; Con.printf("# adc: Teiler x%d/100\n", (int)(ratio * 100.0f + 0.5f)); }
  else if (!strncmp(a, "cap", 3)) { x = atoi(a + 3); request(x > 0 ? (uint32_t)x : 20, "manuell"); }
  else if (!strncmp(a, "own", 3)) { x = atoi(a + 3); ownLeft = x > 0 && x <= 20 ? x : 1; armed = 1; Con.printf("# adc: scharf, nimmt die nächsten %d eigenen Sendungen auf (je 70 ms)\n", (int)ownLeft); }
  else if (!strncmp(a, "dma", 3)) { dmaMode = strstr(a, "on") != nullptr; Con.printf("# adc: DMA-Aufnahme %s (80 kHz gesamt, ca. 25 us je Wertepaar, max. 50 ms)\n", dmaMode ? "an" : "aus"); }
  else if (!strcmp(a, "testsig")) {
    // Selbsttest ohne Bus: GPIO27 (A-Ersatz) und GPIO25 (B-Ersatz, gegenphasig) geben 3,3 V im 127-µs-Takt aus; GPIO27 an den oberen Teilerwiderstand von A
    // (statt Rot), GPIO25 an den von B (statt Orange). Erwartet: A und B je ca. 3300 mV (Hoch) / 0 (Tief) bei Teilerverhältnis stimmt.
    rmt_data_t sa[60], sb[60];
    for (int i = 0; i < 60; i++) { sa[i].level0 = 1; sa[i].duration0 = 127; sa[i].level1 = 0; sa[i].duration1 = 127; sb[i].level0 = 0; sb[i].duration0 = 127; sb[i].level1 = 1; sb[i].duration1 = 127; }
    if (!rmtInit(27, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 1000000) || !rmtInit(25, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 1000000)) { Con.printf("# adc testsig: RMT-Init fehlgeschlagen\n"); }
    else {
      rmtWriteAsync(27, sa, 60); rmtWriteAsync(25, sb, 60);
      Con.printf("# adc testsig: GPIO27 (A-Ersatz) und GPIO25 (B-Ersatz) senden 15 ms Rechteck 127 us, Aufnahme folgt\n");
      request(20, "Testsignal");
      delay(120);
    }
    rmtDeinit(27); rmtDeinit(25);
  }
  else if (!strcmp(a, "griffin")) { armed = 2; griffinAt = 0; Con.printf("# adc: scharf, nimmt die nächste Griffin-Abfrage 35 auf (nach einer 37, 70 ms)\n"); }
  else if (!strcmp(a, "off")) { armed = 0; griffinAt = 0; Con.printf("# adc: aus\n"); }
  else if (!strncmp(a, "dump", 4)) {
    int n = atoi(a + 4); if (n <= 0 || n > nBuf) n = nBuf < 200 ? nBuf : 200;
    if (!rawA || nBuf == 0) { Con.printf("# adc: keine Aufnahme\n"); return; }
    int dt = (int)(durUs / (unsigned)nBuf);
    Con.printf("# adc dump (t_us:A_mV:B_mV, Zeit aus mittlerem dt=%d us), %d von %d Proben\n", dt, n, nBuf);
    for (int i = 0; i < n; i += 8) {
      Con.lock();
      Con.printf("# ");
      for (int j = i; j < i + 8 && j < n; j++) Con.printf("%d:%d:%d ", j * dt, toBusMv(rawA[j]), toBusMv(rawB[j]));
      Con.printf("\n");
      Con.unlock();
    }
  } else Con.printf("# adc: status | pins <A> <B> | ratio <x> | cap [ms] | dma on|off | testsig | own [n] | griffin | off | dump [n]\n");
}
#endif

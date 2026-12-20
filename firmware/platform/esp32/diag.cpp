#include "diag.h"
#include "esp_heap_caps.h"
#include "log.h"

namespace diag {

static TaskHandle_t tasks[N_TASKS] = {};
static const char* const NAMES[N_TASKS] = {"bus", "control", "ui", "net"};
static volatile uint32_t waitMax = 0, workMax = 0, waitMax60 = 0, workMax60 = 0, slow = 0;   // slow: Wartezeiten > 5 ms
static uint32_t curWait = 0, curWork = 0, windowStart = 0;
static volatile uint32_t frameErr = 0, brk = 0, ovf = 0;
volatile uint8_t uiStage = 0;
volatile uint32_t uiLoops = 0;
volatile uint32_t uiRebuilds = 0, uiInPlace = 0;

static volatile uint32_t uiFreeMin = 0xFFFFFFFFu, uiBlockMin = 0xFFFFFFFFu;

void uiHeapSample() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 100) return;
  last = now;
  uint32_t f = heap_caps_get_free_size(MALLOC_CAP_8BIT), b = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  if (now < 30000) return;   // Startphase (WLAN, MQTT, erstes Zeichnen) nicht mitzählen
  if (f < uiFreeMin) uiFreeMin = f;
  if (b < uiBlockMin) { uiBlockMin = b; Con.printf("# heap: neuer Tiefstwert größter Block %lu B (frei %lu B, ui_schritt %u)\n", (unsigned long)b, (unsigned long)f, (unsigned)uiStage); }
}

void setTask(TaskId id, TaskHandle_t h) { if (id < N_TASKS) tasks[id] = h; }

void busLoop(uint32_t waitUs, uint32_t workUs) {
  if (waitUs > waitMax) waitMax = waitUs;
  if (workUs > workMax) workMax = workUs;
  if (waitUs > 5000) slow = slow + 1;
  if (waitUs > curWait) curWait = waitUs;
  if (workUs > curWork) curWork = workUs;
  uint32_t now = millis();
  if (now - windowStart >= 60000) { waitMax60 = curWait; workMax60 = curWork; curWait = curWork = 0; windowStart = now; }
}

void busUart(uint32_t f, uint32_t b, uint32_t o) { frameErr = f; brk = b; ovf = o; }

uint32_t stackFreeMin() {
  uint32_t m = 0;
  for (int i = 0; i < N_TASKS; i++) if (tasks[i]) { uint32_t f = (uint32_t)uxTaskGetStackHighWaterMark(tasks[i]); if (!m || f < m) m = f ? f : 1; }
  return m;
}

uint32_t uiBlockMinBytes() { return uiBlockMin == 0xFFFFFFFFu ? 0 : uiBlockMin; }

void appendJson(JsonWriter& w) {
  w.objectField("diag");
  w.objectField("stack_frei");
  for (int i = 0; i < N_TASKS; i++) if (tasks[i]) w.unum(NAMES[i], (uint32_t)uxTaskGetStackHighWaterMark(tasks[i]));
  w.endObject();
  w.unum("bus_warten_max_us", waitMax); w.unum("bus_warten_max60_us", waitMax60);
  w.unum("bus_arbeit_max_us", workMax); w.unum("bus_arbeit_max60_us", workMax60); w.unum("bus_langsam", slow);
  w.unum("uart_rahmenfehler", frameErr); w.unum("uart_breaks", brk); w.unum("uart_ueberlauf", ovf);
  w.unum("ui_schritt", uiStage); w.unum("ui_runden", uiLoops);
  w.unum("ui_heap_min", uiFreeMin == 0xFFFFFFFFu ? 0 : uiFreeMin); w.unum("ui_block_min", uiBlockMin == 0xFFFFFFFFu ? 0 : uiBlockMin);
  w.unum("ui_neuaufbau", uiRebuilds); w.unum("ui_nachgefuehrt", uiInPlace);
  w.endObject();
}

}  // namespace diag

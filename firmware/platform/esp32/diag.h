#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "json_writer.h"

// Laufzeit-Diagnose für /state: Stack-Reserve je Task, Verzögerung und Arbeitszeit des Bus-Tasks, UART-Störungen.
// Nur Messwerte, ändert kein Verhalten. Schreiber: setup (Task-Handles) und der Bus-Task; Leser: net-Task.
namespace diag {
enum TaskId : uint8_t { BUS, CONTROL, UI, NET, N_TASKS };
void setTask(TaskId id, TaskHandle_t h);
// Bus-Task, je Durchlauf: waitUs = Dauer von vTaskDelay(1) (Soll ca. 1 ms), workUs = Arbeit davor (Empfang, Senden, Log)
void busLoop(uint32_t waitUs, uint32_t workUs);
void busUart(uint32_t frameErrors, uint32_t breaks, uint32_t overflows);
// ui-Task: zuletzt erreichter Schritt (bleibt bei einem Hänger stehen) und Schleifenzähler
extern volatile uint8_t uiStage;
extern volatile uint32_t uiLoops;
extern volatile uint32_t uiRebuilds, uiInPlace;   // Display: Neuaufbauten der Seite / Aktualisierungen an Ort und Stelle
// ui-Task: Heap beim Zeichnen beobachten (kleinster freier Heap, kleinster größter Block seit dem Start); höchstens alle 100 ms
void uiHeapSample();
// Für MQTT (system/…): kleinste Stack-Reserve aller Tasks in Bytes (0: keine Task bekannt), kleinster größter Heap-Block seit 30 s nach dem Start (0: noch nicht gemessen)
uint32_t stackFreeMin();
uint32_t uiBlockMinBytes();
void appendJson(JsonWriter& w);   // hängt ,"diag":{...} an (ohne schließende Klammer des äußeren Objekts)
}  // namespace diag

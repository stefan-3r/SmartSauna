#pragma once
#include "shared_values.h"
#include "control_runner.h"
#include "config.h"
#if FEATURE_UI
#include "ui_runner.h"
#else
class UiRunner;
#endif
void netBegin(SharedValues& values, ControlRunner& control, UiRunner* ui);    // WLAN + OTA + HTTP, blockiert nicht
void netLoop();                          // aus dem net-Task
bool netConnected();
int netRssi();                           // dBm der WLAN-Verbindung, 0 ohne WLAN
uint32_t netTagSek();   // Sekunden seit lokaler Mitternacht (SNTP), 0xFFFFFFFF solange die Uhrzeit unbekannt ist
void netOtaPrepare(const char* grund);   // Speicher für das Update freiräumen (MQTT trennen, Aufnahme- und Log-Puffer freigeben); nur aus dem net-Task
void netIp(char* buf, size_t n);          // aktuelle IP ("" ohne WLAN)

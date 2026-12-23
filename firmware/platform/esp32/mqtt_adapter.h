#pragma once
#include "control_runner.h"
#include "secrets.h"

// MQTT-Anbindung (ioBroker). Aktiv nur, wenn secrets.h MQTT_HOST definiert; sonst leere Aufrufe.
// Optional in secrets.h: MQTT_PORT (1883), MQTT_USER, MQTT_PASSWORD, MQTT_PREFIX ("sauna"). Vertrag: docs/de/mqtt.md.
#ifdef MQTT_HOST
void mqttBegin(ControlRunner& control);
void mqttLoop();                  // aus dem net-Task
const char* mqttStatus();         // "ja" | "nein"
void mqttStop();                  // trennt und gibt den Client frei (vor OTA); bis zum Neustart kein Wiederverbinden
#else
inline void mqttBegin(ControlRunner&) {}
inline void mqttLoop() {}
inline const char* mqttStatus() { return "aus"; }
inline void mqttStop() {}
#endif

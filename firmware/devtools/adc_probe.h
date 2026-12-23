#pragma once
#include "config.h"
#include "telegram.h"
#if FEATURE_DEVTOOLS && FEATURE_ADC
// Amplitudenmessung am Bus mit dem ESP-ADC (nur Diagnose, nur Eingänge): A (Rot) und B (Orange) je über einen Spannungsteiler (siehe docs/de/hardware.md)
// auf zwei ADC1-Pins, abgetastet im Wechsel (ca. 15-25 kS/s je Kanal). Aufnahme aus dem eigenen Task (Kern 0), nicht im Bus-Task.
void adcProbeBegin();
void adcProbeRelease();                       // gibt die Aufnahmepuffer frei (vor OTA)
void adcProbeCommand(const char* args);       // "adc ..." aus der Konsole
void adcProbeOnTx();                          // aus tx_replay vor jeder eigenen Sendung: startet die Aufnahme, wenn "adc own" scharf ist
void adcProbeOnTelegram(const Telegram& t);   // aus devtools: plant bei "adc griffin" die Aufnahme für die nächste Griffin-Abfrage
#else
inline void adcProbeBegin() {}
inline void adcProbeRelease() {}
inline void adcProbeOnTx() {}
inline void adcProbeOnTelegram(const Telegram&) {}
inline void adcProbeCommand(const char*) {}
#endif

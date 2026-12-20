#pragma once
#include "config.h"
#include "telegram.h"
#if FEATURE_DEVTOOLS
class IBusPort;
class TxGate;
// Sendetest mit aufgezeichneten Ruhe-Abfragen (7B). Nur im DevMode; ohne Build-Flag SAUNA_TX_BUILD_ALLOWED sperrt TxGate jedes Senden.
void txReplayBegin(IBusPort& bus, TxGate& gate);
void txReplayTick();                            // aus dem Bus-Task
void txReplayOnTelegram(const Telegram& t);     // aus dem Bus-Task: Antwort erkennen, fremden Sender erkennen
bool txReplayBusy();                            // ein tx-Ablauf (Sitzung, Fenster, map ...) läuft
void txCommand(const char* args);               // "tx ..." aus der Konsole (Ausgabe im Log)
#else
inline void txReplayBegin(IBusPort&, TxGate&) {}
inline void txReplayTick() {}
inline void txReplayOnTelegram(const Telegram&) {}
inline bool txReplayBusy() { return false; }
#endif

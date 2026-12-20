#pragma once
#include "config.h"
#include "telegram.h"

// DevTools: Passivbeobachter am Roh-Telegrammstrom (Log, Konsole, Analyzer-Seite). Die Steuerung kennt sie nicht.
// Ohne FEATURE_DEVTOOLS sind alle Aufrufe leer.
class IBusPort;
class TxGate;
class WebServer;
class ControlRunner;
class UiRunner;

#if FEATURE_DEVTOOLS
void devtoolsBegin(IBusPort& bus, TxGate& gate, ControlRunner& control, UiRunner* ui);   // ui nur mit FEATURE_UI, sonst nullptr
void devtoolsOnTelegram(const Telegram& t);   // aus dem Bus-Task; nie blockierend, bei voller Warteschlange wird verworfen
void devtoolsBusTick();                       // aus dem Bus-Task: Sendetest (nur im Env d1mini32_tx wirksam)
void devtoolsPoll();                          // aus dem net-Task: Telegramme ausgeben, Serial-Befehle lesen
// Analyzer-Routen (/, /log, /cmd). auth prüft Zugang, isAdmin die Stufe der laufenden Anfrage.
void devtoolsRegisterRoutes(WebServer& srv, bool (*auth)(), bool (*isAdmin)());
#else
inline void devtoolsBegin(IBusPort&, TxGate&, ControlRunner&, UiRunner*) {}
inline void devtoolsOnTelegram(const Telegram&) {}
inline void devtoolsPoll() {}
inline void devtoolsBusTick() {}
#endif

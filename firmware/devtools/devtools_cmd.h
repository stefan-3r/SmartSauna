#pragma once
#include <Arduino.h>
#include "config.h"
#include "telegram.h"
#if FEATURE_DEVTOOLS
class IBusPort;
class ControlRunner;
class UiRunner;
int devtoolsSplitCmds(const String& line, String* out, int max);   // zerlegt eine Zeile in Einzelbefehle (, oder ;)
void devtoolsHandleCmd(String line);   // Befehlszeile (Serial oder HTTP POST /cmd); Ausgabe im Log
// Zustand des Analyzers (devtools.cpp), nur für devtools_cmd.cpp
const Telegram& devtoolsLogAt(uint32_t i);
uint32_t devtoolsLogCount();
uint32_t devtoolsDropped();
void devtoolsPrintTelegram(const Telegram& t);
char* devtoolsLabel();
size_t devtoolsLabelSize();
IBusPort& devtoolsBus();
ControlRunner& devtoolsControl();
UiRunner* devtoolsUi();
#endif

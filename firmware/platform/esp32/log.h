#pragma once
#include <Arduino.h>
#include "config.h"
// Log-Ausgabe "Con": mit FEATURE_DEVTOOLS Serial + Ringpuffer (devtools/console.h), sonst nur Serial.
// Immer ganze Zeilen mit einem printf(...\n) ausgeben (mehrere Tasks schreiben).
#if FEATURE_DEVTOOLS
#include "console.h"
#else
#define Con Serial
#endif

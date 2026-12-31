#pragma once
#include "haptic.h"
#include "config.h"
#include "sauna_features.h"

#if HAS_HAPTIC && FEATURE_DISPLAY
// DRV2605L + ERM-Motor am I2C-Bus des Touch-Controllers. Aufruf nur aus dem ui-Task, nach gt911::begin() (richtet den Bus ein).
// Antwortet der Chip nicht, bleibt die Haptik still aus; nichts wartet auf das Ende eines Effekts.
namespace haptic {
void begin();                        // auch nach jedem Neustart des I2C-Busses
void play(sauna::HapticEvent e);
}
#endif

#pragma once
#include <stddef.h>
#include "ui_types.h"

namespace sauna {
// Textdarstellung des UiModel (DevMode ohne Display, Tests): mehrzeilig, Zeilen mit '\n'. Rückgabe: geschriebene Zeichen.
size_t renderText(const UiModel& m, char* buf, size_t n);
}

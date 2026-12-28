#pragma once
#include <string.h>

// Schutz der POST-Routen gegen fremde Webseiten im Browser: erlaubt ohne Origin (curl, Skripte) oder wenn Origin ohne Schema genau dem Host entspricht.
// Rein, ohne Arduino.
inline bool originAllowed(const char* origin, const char* host) {
  if (!*origin) return true;
  const char* p = strstr(origin, "://");
  return p && strcmp(p + 3, host) == 0;
}

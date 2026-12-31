#pragma once
// Bauvarianten (Build-Flags, in platformio.ini oder per -D):
// HAS_STEAMER: 1 = Combi-Ofen mit Verdampfer (Standard): Programme Heiß und Feucht, Feuchte-Anzeige und Wassermeldungen.
//              0 = Ofen ohne Verdampfer: nur ein Programm "Start" (Heiß), keine Feuchte in Anzeige, Menüs und Befehlen; Feuchtewerte > 0 werden vom Controller abgelehnt.
#ifndef HAS_STEAMER
#define HAS_STEAMER 1
#endif
// HAS_FAN:     1 = Lüfter an der Leistungseinheit (Standard): nach dem Programm Wartezeit und Lüften/Nachheizen, "Jetzt lüften".
//              0 = ohne Lüfter: nach dem Ausschalten sofort AUS, keine Lüften-Menüs; der Nachlauf der LE wird beendet (auch ohne Trocknungsheizung).
#ifndef HAS_FAN
#define HAS_FAN 1
#endif
// HAS_LIGHT:   1 = Saunalicht an der Leistungseinheit (Standard): Lichttaste, Licht-Automatik, MQTT. 0 = keine Lichtfunktion.
#ifndef HAS_LIGHT
#define HAS_LIGHT 1
#endif
// HAS_HAPTIC:  1 = DRV2605L + ERM-Motor am I2C-Bus des Touch-Controllers: Vibration bei Tasten und Drehrad (nur mit Display).
//              0 = ohne (Standard): kein Haptik-Code und kein I2C-Zugriff auf den Treiber.
#ifndef HAS_HAPTIC
#define HAS_HAPTIC 0
#endif
// NEXT_PROGRAM_HINT: 1 = In AUS trägt das Programm, das nicht zuletzt bis "bereit" gekommen ist, das Band "Nächster" (stetiger Programmwechsel Heiß/Feucht).
//                    0 = keine Anzeige. Standard: an bei Verdampfer (HAS_STEAMER=1), sonst aus; ohne Verdampfer gibt es nur ein Programm.
#ifndef NEXT_PROGRAM_HINT
#define NEXT_PROGRAM_HINT HAS_STEAMER
#endif

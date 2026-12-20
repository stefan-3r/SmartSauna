#pragma once
// Alle NVS-Schlüssel der Firmware an einer Stelle (Namensraum "sauna"). Namen nie ändern: sonst sind gespeicherte Werte nach dem Update weg.
namespace nvs {
constexpr const char* NS = "sauna";
constexpr const char* UNGELUEFTET = "ungel";    // bool: Merker "ungelüftet" (Controller)
constexpr const char* CONFIG = "cfg";           // Blob: Programmwerte (sauna::Config)
constexpr const char* ETA = "eta";              // Blob: gelernte Aufheizzeiten (sauna::EtaModel)
constexpr const char* MODELL_AKTIV = "etamod";  // bool: Heizmodell für die Vorhersage an
constexpr const char* PROGRAMM = "prog";        // Blob: laufendes Programm für adopt (sauna::ProgramMemo)
constexpr const char* LETZTER_GANG = "gang";    // uint8: zuletzt bis BETRIEBSBEREIT gekommener Gang
constexpr const char* ZEITSTART = "zeit";       // Blob: Zeitstart (sauna::ZeitStart)
constexpr const char* UI_SETTINGS = "uiset";    // Bytes: Anzeige-Einstellungen (sauna::UiSettings, ui_runner.cpp)
constexpr const char* CHIP_OFFSET = "tofs";     // float: Offset des Chip-Temperatursensors (mqtt_adapter.cpp)
}  // namespace nvs

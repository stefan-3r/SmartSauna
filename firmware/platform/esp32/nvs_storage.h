#pragma once
#include <Preferences.h>
#include <stddef.h>
#include <string.h>
#include "eta.h"
#include "types.h"
#include "nvs_keys.h"

// IStorage auf NVS: Merker "ungelüftet" überlebt Neustart. Geschrieben wird nur bei Änderung (vom Controller sichergestellt).
class NvsStorage : public sauna::IStorage {
 public:
  void begin() { prefs_.begin(nvs::NS, false); }
  bool loadUngeluefet() override { return prefs_.getBool(nvs::UNGELUEFTET, false); }
  void saveUngeluefet(bool v) override { prefs_.putBool(nvs::UNGELUEFTET, v); }
  // Blobs mit Kennung (Version und Größe); passt die Struktur nicht mehr, gelten die Standardwerte.
  bool loadConfig(sauna::Config& c) override {
    if (loadBlob(nvs::CONFIG, MAGIC, c)) return true;
    // Stand ohne die am Ende angehängten Felder (bis 0.8.0): gespeicherte Werte übernehmen, Neues bleibt Standard
    constexpr size_t ALT = offsetof(sauna::Config, lichtNachMin);
    struct { uint32_t magic, size; uint8_t val[ALT]; } b;
    if (prefs_.getBytesLength(nvs::CONFIG) != sizeof b || prefs_.getBytes(nvs::CONFIG, &b, sizeof b) != sizeof b || b.magic != MAGIC || b.size != ALT) return false;
    c = sauna::Config();
    memcpy(static_cast<void*>(&c), b.val, ALT);
    return true;
  }
  void saveConfig(const sauna::Config& c) override { saveBlob(nvs::CONFIG, MAGIC, c); }
  bool loadEta(sauna::EtaModel& m) override { return loadBlob(nvs::ETA, ETA_MAGIC, m); }   // gelernte Aufheizzeiten (eta.h)
  void saveEta(const sauna::EtaModel& m) override { saveBlob(nvs::ETA, ETA_MAGIC, m); }
  bool loadModellAktiv() override { return prefs_.getBool(nvs::MODELL_AKTIV, false); }
  void saveModellAktiv(bool v) override { prefs_.putBool(nvs::MODELL_AKTIV, v); }
  // Laufendes Programm (Übernahme nach einem Neustart bei laufender Leistungseinheit)
  bool loadProgram(sauna::ProgramMemo& m) override { return loadBlob(nvs::PROGRAMM, PROG_MAGIC, m); }
  void saveProgram(const sauna::ProgramMemo& m) override { saveBlob(nvs::PROGRAMM, PROG_MAGIC, m); }
  bool loadZeitStart(sauna::ZeitStart& z) override { return loadBlob(nvs::ZEITSTART, ZEIT_MAGIC, z); }
  void saveZeitStart(const sauna::ZeitStart& z) override { saveBlob(nvs::ZEITSTART, ZEIT_MAGIC, z); }
  uint8_t loadLetzterGang() override { return prefs_.getUChar(nvs::LETZTER_GANG, 2); }
  void saveLetzterGang(uint8_t g) override { prefs_.putUChar(nvs::LETZTER_GANG, g); }

 private:
  static constexpr uint32_t MAGIC = 0x53414E01;        // "SAN" + Version 1; bei Änderung von Config erhöhen
  static constexpr uint32_t ETA_MAGIC = 0x45544101;    // "ETA" + Version 1
  static constexpr uint32_t ZEIT_MAGIC = 0x5A454901;   // "ZEI" + Version 1
  static constexpr uint32_t PROG_MAGIC = 0x50524F01;   // "PRO" + Version 1
  template <class T> struct Blob { uint32_t magic; uint32_t size; T val; };   // Kennung, Größe, Struktur: vorhandene Daten bleiben lesbar
  template <class T> bool loadBlob(const char* key, uint32_t magic, T& out) {
    Blob<T> b;
    if (prefs_.getBytesLength(key) != sizeof b || prefs_.getBytes(key, &b, sizeof b) != sizeof b) return false;
    if (b.magic != magic || b.size != sizeof(T)) return false;
    out = b.val;
    return true;
  }
  template <class T> void saveBlob(const char* key, uint32_t magic, const T& v) { Blob<T> b; b.magic = magic; b.size = sizeof v; b.val = v; prefs_.putBytes(key, &b, sizeof b); }
  Preferences prefs_;
};

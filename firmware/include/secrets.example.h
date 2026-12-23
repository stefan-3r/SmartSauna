#pragma once
// Kopieren nach include/secrets.h (steht in .gitignore, nie committen).
#define WIFI_SSID "dein-wlan"
#define WIFI_PASSWORD "dein-wlan-passwort"
#define OTA_HOSTNAME "griffin" // erreichbar als griffin.local
#define OTA_PASSWORD "langes-zufaelliges-passwort"
// Optional: MQTT zu ioBroker (docs/de/mqtt.md). Ohne MQTT_HOST ist MQTT aus.
// #define MQTT_HOST     "mqtt-broker.local"
// #define MQTT_PORT     1883            // Standard 1883
// #define MQTT_USER     "mqtt-user"
// #define MQTT_PASSWORD "mqtt-passwort"
// #define MQTT_PREFIX   "sauna"         // Standard "sauna"
// Optional: eigener NTP-Server (Standard pool.ntp.org), z. B. der Router
// #define NTP_SERVER "192.0.2.1"

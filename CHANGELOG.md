# Changelog

Versions follow [Semantic Versioning](https://semver.org). German: [CHANGELOG.de.md](CHANGELOG.de.md)

## 0.8.0

### New Features 💫
* Display and web UI in English or German, chosen at build time (`lang = en` in `platformio.ini`, default German)
* Add your own language with a single text file in `firmware/lang/`, no code changes; the build checks length, placeholders and characters

### Other Changes ☀️
* Messages now look the same on display and web UI, are colored by kind (info, warning, fault) and no longer block taps
* README screenshots in English and German

## 0.7.0

### New Features 💫
* Child lock: 4-digit code before switching on, on display and web UI (under "System"); lock-out after 5 wrong attempts. MQTT is not affected
* Tapping the lock icon on the start page opens "System", where the child lock can be switched off
* Forgotten code: reset with `fw.py pinreset` over the network or USB
* Display: analog clock while the sauna is off (switch "Uhr bei aus" under "System", on by default)

### Other Changes ☀️
* Long lists show a scroll bar and keep their scroll position
* Info page shows how many commits the build is ahead of the release
* ioBroker script: `door_open` is logged to InfluxDB as a number (run the new script once)

## 0.6.0

### New Features 💫
* Display: heating glow, steam bubbles and confetti when the sauna is ready
* Display: "update running" screen during over-the-air updates
* Info page shows the version number
* ioBroker: script for the MQTT data points (`tools/iobroker/`): names, units, roles, a boolean `reachable` and InfluxDB logging of the heating curve if `influxdb.0` exists

### Other Changes ☀️
* Better "ready at" forecast for humid mode
* Input limits now match the power unit: from 40 °C and 20 % humidity

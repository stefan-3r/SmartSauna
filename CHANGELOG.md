# Changelog

Versions follow [Semantic Versioning](https://semver.org). German: [CHANGELOG.de.md](CHANGELOG.de.md)

## Unreleased

### New Features 💫
* Display and web UI in German or English, chosen at build time (`lang` in `platformio.ini`); further languages are a text file in `firmware/lang/`

### Other Changes ☀️
* Messages look the same on display and web UI and are colored by kind: info black, warning yellow, fault red
* Messages sit above the bottom button and no longer block taps
* A wrong child-lock code is shown as a yellow sign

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

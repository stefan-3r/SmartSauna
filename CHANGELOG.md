# Changelog

Versions follow [Semantic Versioning](https://semver.org). German: [CHANGELOG.de.md](CHANGELOG.de.md)

## 0.6.0

### New Features 💫
* Display: heating glow, steam bubbles and confetti when the sauna is ready
* Display: "update running" screen during over-the-air updates
* Info page shows the version number
* ioBroker: script for the MQTT data points (`tools/iobroker/`): names, units, roles, a boolean `reachable` and InfluxDB logging of the heating curve if `influxdb.0` exists

### Other Changes ☀️
* Better "ready at" forecast for humid mode
* Input limits now match the power unit: from 40 °C and 20 % humidity

# Safety

🇩🇪 [Deutsche Version](SAFETY.de.md)

**Read this before you build or use anything from this repository.**

1. **400 V.** A Harvia heater's power unit (LE) switches mains power and contains the over-temperature protection. Do not open it, do not modify it. Work only on the low-voltage bus connector of the hand control (about 13 V), with the main switch off while plugging or unplugging.
2. **No safety device.** This controller is never the only protection. The heater's own limiter stays in charge. A failing ESP32, Wi-Fi, a bug or a wrong setting can leave the heater switched on until its own timer ends. Never leave a sauna in operation unattended, never leave things on the heater, keep the manual main switch within reach.
3. **Write mode is off by default.** In the default build the controller only listens. To let it start/stop the heater you must enable it in `firmware/platformio.ini` (`[write_mode]`) yourself. You do this at your own risk.
4. **Limits in the firmware** (author's installation): target temperature 40–110 °C, humidity 20–100 %, duration 1–240 min; actions are retried at most 3 times (switch-off commands without limit). Any foreign telegram on the bus ends the session immediately. These limits are not a guarantee.
5. **Unattended start (timer start, remote start via MQTT/web)** is a feature, not a recommendation. Check what your insurer and the heater's manual say. Door sensor, water level and bus status are checked by the firmware, but only if the sensors work.
6. **Network.** The web UI and MQTT have no user login (anyone in your LAN can operate the heater); OTA update and developer routes are password protected. Do not expose the device to the internet. Use a separate network for IoT devices.
7. **Mains-side work** (power supply, wiring) only by qualified persons.
8. **No warranty, no liability.** The licenses disclaim all warranties and liability to the extent permitted by law. You are responsible for your installation.

Details on firmware behaviour (German): [docs/de/sicherheit.md](docs/de/sicherheit.md). Report security problems privately via GitHub instead of a public issue: [Report a vulnerability](https://github.com/stefan-3r/SmartSauna/security/advisories/new) (Security tab).

# SmartSauna

🇩🇪 [Deutsche Version](README.de.md)

[![CI](https://github.com/stefan-3r/SmartSauna/actions/workflows/ci.yml/badge.svg)](https://github.com/stefan-3r/SmartSauna/actions/workflows/ci.yml) [![License: PolyForm Noncommercial](https://img.shields.io/badge/license-PolyForm%20Noncommercial-blue)](LICENSE)

![SmartSauna: the finished device on the sauna wall](docs/img/social-smartsauna.png)
*The finished device (3D render of the printed case with the display UI).*

An ESP32 replacement for the hand control ("Griffin") of Harvia Combi sauna heaters. It might also work on non-Combi heaters (without steam generator) that use the same control, but this is untested. It talks to the heater's power unit over the 4-wire RS-485 bus, shows everything on a 3.5" touch display and offers a web UI and MQTT for smart-home systems. Local only, no cloud. The bus protocol was reverse-engineered; it is documented here.

**A drop-in replacement for the Griffin:** the SmartSauna hand control hangs exactly where the Griffin hangs (same wall-mounting dimensions and cable pass-through) and plugs into the power unit with the same RJ10 connector. Unlike the Griffin it offers smart-home integration to observe and control the heater. The only addition is a 5 V supply at the hand control.

> **Not affiliated with Harvia.** "Harvia" and "Griffin" are trademarks of their owners and are used only to say what this project is compatible with. This is a hobby project, shared as-is.

## Benefits over the original control
- **One-tap programs:** "Hot" and "Humid" with stored temperature, humidity and run time, which you can change; plus a free start for a single session
- **Timed start:** you enter when the sauna should be ready; the controller works out the start time from the heat-up times it has learned
- **Smart home:** monitoring and control via MQTT (e.g. ioBroker), heating-curve logging, notification when ready
- **Web UI:** the same interface on phone and tablet in your home network
- **Languages:** English or German, chosen at build time (`lang = en` in `firmware/platformio.ini`, default German); [add your own](firmware/lang/README.md)
- **Child lock:** 4-digit code before switching on, with a lock-out against guessing
- **At a glance:** touch display with current values, remaining time, "ready at" and warnings (water empty, door open)
- **Local and open to inspect:** no cloud, updates over Wi-Fi, source code, PCB and case available

Controlling the heater requires write mode to be enabled (see below). Door display and the related functions need a door sensor.

**Status:** runs daily on the author's sauna (one Harvia Combi with Griffin control). Everything else is untested. Optional parts (reed door contact, heaters without steam generator) are marked as untested. Implemented with the help of Claude Code, see [How it was made](#how-it-was-made).

> ⚠️ **Safety.** The power unit switches 400 V and contains the over-temperature protection. You work only on the low-voltage bus connector of the hand control, never inside the power unit. This project is **not** a safety device. Read [SAFETY.md](SAFETY.md) before building. Controlling the heater (write mode) is **off by default** and must be enabled consciously, see `[write_mode]` in [firmware/platformio.ini](firmware/platformio.ini).

## Pictures
![Display UI](docs/img/ui-display.png)
*Display UI (rendered from the real firmware code).*

![Display UI without steam generator](docs/img/ui-display-ohne-verdampfer.png)
*Variant for heaters without steam generator (`-DHAS_STEAMER=0`).*

<img src="docs/img/platine-v0.6-vorne.png" width="420" alt="SmartSauna PCB v0.6, component side (KiCad render)"> <img src="docs/img/platine-v0.6-hinten.png" width="420" alt="SmartSauna PCB v0.6, solder side (KiCad render)">

*PCB v0.6, 80 × 95 mm, through-hole only: component side and solder side (KiCad render). **v0.6 is untested** (the author has not had it made and does not plan to); tested are v0.5 and the haptic feedback on v0.5 ([test status and changes, German](docs/de/platine.md#revisionen)).*

<img src="docs/img/gehaeuse-front-vorne.png" width="420" alt="Enclosure front panel, outside"> <img src="docs/img/gehaeuse-front-hinten.png" width="420" alt="Enclosure front panel, inside"> <img src="docs/img/gehaeuse-korpus-aussen.png" width="420" alt="Enclosure body, outside"> <img src="docs/img/gehaeuse-korpus-innen.png" width="420" alt="Enclosure body, inside">

*The two printed parts: front (from the front and from behind) and body (from outside and inside).*

## What you need
- A Harvia Combi heater with Griffin control (4-wire modular-plug bus) and the means to unplug the original hand control
- The PCB in [hardware/schaltplan/pcb](hardware/schaltplan/pcb) (KiCad), ~25 through-hole parts, D1 mini32, Waveshare 3.5" RPi LCD (F), 5 V DIN-rail supply (HDR-15-5)
- 3D-printed case ([hardware/gehaeuse](hardware/gehaeuse))

Step-by-step (German): **[docs/de/bauanleitung.md](docs/de/bauanleitung.md)**. More (German): [overview](docs/de/uebersicht.md), [bus protocol](docs/de/protokoll.md), [MQTT](docs/de/mqtt.md), [architecture](docs/de/architektur.md), [PCB](docs/de/platine.md), [case](docs/de/gehaeuse.md), [UI](docs/de/ui.md), [safety details](docs/de/sicherheit.md).

## Quick start (firmware)
```
cp firmware/include/secrets.example.h firmware/include/secrets.h     # enter Wi-Fi, OTA password, optional MQTT
python3 -I firmware/scripts/fw.py test                               # host tests
python3 -I firmware/scripts/fw.py build --env d1mini32_display       # build
python3 -I firmware/scripts/fw.py usb --env d1mini32_display         # first flash via USB, later OTA
```
Options (build flags in `[sauna_options]` of [firmware/platformio.ini](firmware/platformio.ini), see [firmware/include/config.h](firmware/include/config.h)): reed door contact (untested), NTP server, Wi-Fi/MQTT in `secrets.h`. Heaters without steam generator: `-DHAS_STEAMER=0` (single "Start" program, no humidity; tested in the host test suite and simulator, not on a real heater). No ready-made binaries are provided (Wi-Fi and OTA passwords are compiled in); you build it yourself with PlatformIO.

Heaters without fan or light: `-DHAS_FAN=0`, `-DHAS_LIGHT=0` (same level of testing).

## Contributing, support, spare PCBs
Pull requests are welcome, see [CONTRIBUTING.md](CONTRIBUTING.md). This is a spare-time project: **no support, no response time**. Issues may stay unanswered.
Two spare bare PCBs (copper as v0.5.1) are for sale privately in the [ioBroker forum marketplace](https://forum.iobroker.net/topic/86134/biete-platinen-f%C3%BCr-smartsauna-f%C3%BCr-harvia); contact me there by forum chat. No address in public threads, please.

## How it was made
This project was implemented with the help of [Claude Code](https://claude.com/claude-code) (an AI coding assistant by Anthropic): firmware, tools, documentation and the PCB generator were written together with it. The author directs the work, reviews the results and tests them on the real heater.

## License
Code: [PolyForm Noncommercial 1.0.0](LICENSE). Hardware, documentation, 3D models: [CC BY-NC-SA 4.0](LICENSE-HARDWARE-DOCS). Non-commercial use only; please credit "Stefan3R / SmartSauna". Note: these licenses forbid commercial use, so this is source-available, not "Open Source" in the sense of the Open Source Definition. Third-party components: [NOTICE](NOTICE).

# Victron Cerbo GX Matter over Thread

[![License: Apache 2.0](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)
[![Release](https://img.shields.io/github/v/release/automatous-io/victron-cerbo-gx-matter-thread)](../../releases/latest)
![Last Commit](https://img.shields.io/github/last-commit/automatous-io/victron-cerbo-gx-matter-thread)
[![Downloads](https://img.shields.io/github/downloads/automatous-io/victron-cerbo-gx-matter-thread/total)](../../releases)
[![Stars](https://img.shields.io/github/stars/automatous-io/victron-cerbo-gx-matter-thread?style=social)](../../stargazers)
[![Buy Me a Coffee](https://img.shields.io/badge/Buy_Me_a_Coffee-support-FFDD00?logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/automatous.io)

Open source Matter over Thread bridge that puts a [Victron Cerbo GX](https://www.victronenergy.com/communication-centres/cerbo-gx) into Apple Home. Solar, battery, and total power show up in the Energy section, and the MultiPlus and the two Cerbo relays become switches. It runs on one [Seeed Studio XIAO ESP32-C6](https://www.seeedstudio.com/Seeed-Studio-XIAO-ESP32C6-p-5884.html) and reads the Cerbo over the MQTT service that is already on it.

<p align="center">
  <img src="docs/images/apple-home-tiles.png" alt="The Battery Charge, Charger, Inverter, Relay 1, and Relay 2 tiles in Apple Home" width="380">
  <img src="docs/images/apple-home-energy.png" alt="Apple Home's Energy section with Battery at -107 W, Solar at 0 W, and Total use at 107 W, and the Charger and Inverter tiles below" width="520">
  <br>
  <em>At night: no sun, and the battery is powering everything.</em>
</p>

Flash the board, type in the Cerbo's address and VRM Portal ID, scan the code, done. No Home Assistant, no Node-RED, no cloud.

> ✅ **Nothing to install on the Cerbo**: The only change is turning on its built-in MQTT service. The bridge writes to the Cerbo only when you operate a switch in Home. Unplug the board and the Cerbo is as it was.

> ⚠️ **Disclaimer**: This firmware uses Matter test credentials (vendor ID `0xFFF1`, product ID `0x801F`) and is not CSA-certified. Apple Home will warn about an uncertified accessory during pairing. That warning is expected. The switches control a real inverter/charger and real relays: know what is connected to them before you tap. You assume all responsibility for any damage, data loss, or device failure. This project is not affiliated with Victron Energy.

## Contents

- [What Apple Home shows](#what-apple-home-shows)
- [Status](#status)
- [Quick start](#quick-start)
- [Features](#features)
- [Compatibility](#compatibility)
- [Documentation](#documentation)
- [Repository layout](#repository-layout)
- [Why?](#why)
- [About](#about)
- [Credits](#credits)
- [Other projects from Automatous](#other-projects-from-automatous)
- [Related projects](#related-projects)
- [License](#license)

## What Apple Home shows

In the Energy section, live watts:

| Name | What it means |
|---|---|
| Solar | What the panels are producing right now |
| Battery | Power into the battery (positive, charging) or out of it (negative, powering the loads) |
| Total use | Everything the system is using right now, 12 V and AC, including conversion losses |
| All Home | The total Home calculates. It follows Total use |

As tiles:

| Tile | What it shows | What a tap does |
|---|---|---|
| Battery Charge | How full the battery is, as the brightness of a light. Open it for the color: green charging from solar, blue from shore power, white full, red not charging | Nothing, it flips back |
| Inverter | Watts used by the AC outlets | Turns the whole MultiPlus fully off or on |
| Charger | Shore power coming in | Turns only the shore charger off or on |
| Relay 1, Relay 2 | Whether the relay is on | Switches the relay, if its function on the Cerbo is Manual |

<p align="center">
  <img src="docs/images/apple-home-battery-colors.png" alt="Battery Charge opened in Apple Home four times: green, blue, white, and red, each filled to the battery percentage" width="640">
  <br>
  <em>Battery Charge, opened: charging from solar, charging from shore power, full, not charging.</em>
</p>

The same system on the Cerbo's screen, on an evening with little switched on:

<p align="center">
  <img src="docs/images/cerbo-overview.png" alt="The Cerbo GX overview with solar at 0 W, the battery at 91% and -40 W, and AC loads at 14 W" width="560">
</p>

**Total use = Solar + shore power - Battery**. With 134 W of solar and 88 W going into the battery, the system is using 46 W. More examples, and why the battery is a light, are in [APPLE-HOME.md](docs/APPLE-HOME.md).

> ⚠️ Do not power the board from an AC outlet that the MultiPlus feeds. Switching the Inverter off would switch the bridge off too, and Home could not switch it back on.

## Status

Current version: v0.2.0 (beta).

| | |
|---|---|
| ✅ Works | Pairing over BLE, solar, battery, and total power in Apple Home's Energy section, battery percentage as a tile, inverter and charger switches, both relays, setup from a web page over USB, automatic device discovery, running without Home Assistant |
| 🔬 Not tested yet | Runs of several days, other Victron equipment, border routers and ecosystems other than Apple's, Matter OTA |
| ⚠️ Known limits | 12 V battery banks, single-phase MultiPlus, one solar charger, one battery monitor. The MQTT connection to the Cerbo is unencrypted and has no password ([MQTT.md](docs/MQTT.md#security)). |

It has been running in one van since December 2026, on a **Cerbo-S GX with Venus OS v3.86**. The Cerbo-S GX is the lower cost Cerbo GX, [without the BMS-Can port and the tank and temperature inputs](https://www.victronenergy.com/live/venus-os:start). The bridge uses none of those. If you try it on other equipment, an [issue with what you see](../../issues/new) helps more than anything else. Contributions of any kind are welcome: [CONTRIBUTING.md](docs/CONTRIBUTING.md).

## Quick start

<p align="center">
  <img src="docs/images/xiao-esp32c6.png" alt="Seeed Studio XIAO ESP32-C6" width="220">
  <br>
  <em>Seeed Studio XIAO ESP32-C6. <a href="docs/HARDWARE.md#the-board">Picture credit</a></em>
</p>

1. Turn on MQTT on the Cerbo: Settings, Integrations, MQTT Access. On the classic interface: Settings, Services, MQTT.
2. Download the latest firmware from [Releases](../../releases/latest), or [build it yourself](docs/BUILDING.md).
3. Flash the board over USB-C with [ESPConnect](https://thelastoutpostworkshop.github.io/ESPConnect/) in the browser, or with esptool. See [FLASHING.md](docs/FLASHING.md).
4. Open the [setup page](https://automatous-io.github.io/victron-cerbo-gx-matter-thread/) in Chrome or Edge and type in the Cerbo's address and VRM Portal ID. See [SETUP.md](docs/SETUP.md).
5. Scan the code on the same page with the Home app. See [COMMISSIONING.md](docs/COMMISSIONING.md).

## Features

- Matter over Thread: native in Apple Home, local, no cloud, no app, no WiFi on the board
- One board bridges the battery monitor, solar charger, MultiPlus, and relays as separate devices with their real model, serial number, and firmware version read from the Cerbo
- Live power in the Energy section, including a calculated total for the whole system, and a [kWh history](docs/APPLE-HOME.md#electricity-usage) for battery, solar, and total
- Finds the Victron devices by itself: the setup is an address and an ID, no device numbers
- Setup from a [web page](https://automatous-io.github.io/victron-cerbo-gx-matter-thread/) over USB. Nothing is typed into the firmware, and what you enter goes only to the board. The page also works offline, as a download
- Sends a keepalive to the Cerbo, so readings keep coming with nothing else connected
- The Cerbo stays the source of truth: tiles follow changes made on its screen, and a switch that the Cerbo does not confirm goes back
- Careful with writes: only a tap in Home causes one, and it is refused when the state is unknown, the MultiPlus is not adjustable, or a relay belongs to another function
- Re-pairing from the setup page keeps the setup, the energy total, and the device details
- Matter OTA requestor and A/B app partitions are in place (not tested yet, see [UPDATING.md](docs/UPDATING.md))

## Compatibility

| Component | Status |
|---|---|
| Seeed Studio XIAO ESP32-C6 | ✅ Tested |
| Cerbo-S GX with Venus OS v3.86 | ✅ Tested |
| Cerbo GX, and other GX devices | ⏳ Should work, not tested |
| Other Venus OS versions | ⏳ Should work, not tested |
| BMV-712 Smart | ✅ Tested |
| SmartSolar MPPT 150/35 | ✅ Tested |
| MultiPlus Compact 12/2000/80-50 120V | ✅ Tested |
| Apple Home on iOS 27, with a HomePod as home hub and Thread border router | ✅ Tested |
| Other battery monitors, solar chargers, and single-phase VE.Bus inverter/chargers on 12 V | ⏳ Should work, not tested |
| Google Home, Alexa, SmartThings, Home Assistant | ⏳ Not tested |
| 24 V and 48 V banks, three-phase systems, several solar chargers | ❌ Not supported yet ([ROADMAP.md](docs/ROADMAP.md)) |

The bridge reaches the Cerbo through the Thread border router, which has to translate to IPv4 (NAT64). Apple's does this automatically.

## Documentation

- [Flashing Guide](docs/FLASHING.md) — flashing over USB-C from the browser
- [Setup Guide](docs/SETUP.md) — telling the bridge which Cerbo to use
- [Commissioning Guide](docs/COMMISSIONING.md) — pairing with Apple Home, and pairing again
- [Updating Guide](docs/UPDATING.md) — updates that keep pairing and setup
- [Apple Home](docs/APPLE-HOME.md) — what every number and tile means, and why it looks the way it does
- [MQTT & Safety](docs/MQTT.md) — what is read, what is written, and when
- [Hardware Notes](docs/HARDWARE.md) — board, antenna, Thread, power
- [Building from Source](docs/BUILDING.md) — dev container, tests, release images
- [Troubleshooting](docs/TROUBLESHOOTING.md) — common issues and getting logs
- [Roadmap](docs/ROADMAP.md) — known limitations and planned work
- [Contributing](docs/CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](CHANGELOG.md) — release history by version

## Repository layout

```
├── setup.html           # Setup page: address, VRM Portal ID, pairing code. Published on GitHub Pages
├── firmware/            # Self-contained ESP-IDF project
│   ├── main/            # Firmware: MQTT session, sensors, switches, Matter bridge
│   ├── tests/           # Tests that run on the computer, no board needed
│   ├── partitions.csv   # A/B OTA layout, 4 MB flash
│   └── sdkconfig.defaults
├── scripts/             # Release image builder
├── docs/                # Guides and images
├── .github/             # Release and setup page workflows
└── .devcontainer/       # Pinned build environment (ESP-IDF v6.0.2, ESP-Matter v1.6.1)
```

## Why?

A Cerbo already knows everything about the power in a Victron system, and it has a good screen for it. What it does not have is a place in Apple Home, next to the locks, lights, and sensors. The usual way there is a computer that runs all the time with Home Assistant or Homebridge on it, or Node-RED on the Cerbo itself.

An ESP32-C6 costs a few dollars and has a Thread radio. It can do this one job alone: read the Cerbo, show it in Home, and pass a tap back. One place to look at and control the system, and nothing else to keep running.

## About

This project comes from the same hands as the [Shelly Gen4 Matter over Thread firmware](https://github.com/automatous-io/shelly-1-gen4-matter-thread), the [Shelly Gen4 ESPHome port](https://github.com/automatous-io/shelly-gen4-esphome), and the [T1N Smart Lock](https://github.com/automatous-io/t1n-smart-lock). If this firmware is useful to you, a ⭐ helps other people find it, and a [coffee](https://buymeacoffee.com/automatous.io) helps keep it developed.

## Credits

This project stands on the Victron integration for Home Assistant by [tomer-w](https://github.com/tomer-w): [ha-victron-mqtt](https://github.com/tomer-w/ha-victron-mqtt) and the [victron_mqtt](https://github.com/tomer-w/victron_mqtt) library behind it, now also part of Home Assistant itself as [Victron GX](https://www.home-assistant.io/integrations/victron_gx/). It ran in the test van first. Seeing the Cerbo's devices and readings there is how this project found out what was possible, its source showed which MQTT topics carry them, and the timing of the bridge's keepalive follows it. Early versions of this firmware even relied on its keepalive. If you use Home Assistant, use that: it covers far more Victron equipment than this bridge does.

Also:

- [Victron Energy](https://github.com/victronenergy), for documenting this in the open: [dbus-flashmq](https://github.com/victronenergy/dbus-flashmq) (the MQTT service and its keepalive), [dbus_modbustcp](https://github.com/victronenergy/dbus_modbustcp) (the meaning of the mode and relay values), and [dbus-systemcalc-py](https://github.com/victronenergy/dbus-systemcalc-py) (how the relays and the active battery monitor work).
- [homebridge-shelly-matter](https://github.com/keremerkan/homebridge-shelly-matter), [homebridge-span-matter](https://github.com/splusq/homebridge-span-matter), and the testers in [homebridge#4034](https://github.com/homebridge/homebridge/issues/4034), for working out what Apple Home's Energy section does with Matter devices.
- [Espressif](https://github.com/espressif/esp-matter), whose ESP-Matter examples this firmware is based on.

## Other projects from Automatous

| Project | What it is |
|---|---|
| [Shelly Gen4 Matter over Thread](https://github.com/automatous-io/shelly-1-gen4-matter-thread) | The first third-party open source Matter over Thread firmware for Shelly Gen4 devices |
| [Shelly Gen4 ESPHome](https://github.com/automatous-io/shelly-gen4-esphome) | ESPHome for Shelly Gen4 devices |
| [XIAO Soil Moisture Sensor](https://github.com/automatous-io/xiao-soil-moisture-sensor-matter-thread) | Open source Matter over Thread firmware for the Seeed Studio XIAO Soil Moisture Sensor |
| [T1N Smart Lock](https://github.com/automatous-io/t1n-smart-lock) | Open source Matter over Thread smart lock for the factory central locking on a 2005 Dodge Sprinter 2500 |

## Related projects

| Project | What it is |
|---|---|
| [ha-victron-mqtt](https://github.com/tomer-w/ha-victron-mqtt) | Victron GX integration for Home Assistant over MQTT |
| [Venus OS](https://github.com/victronenergy/venus) | The operating system of the Cerbo GX |

## License

[Apache 2.0](LICENSE). Portions derived from [Espressif esp-matter](https://github.com/espressif/esp-matter) examples, see [NOTICE](NOTICE). Victron Energy, Cerbo GX, MultiPlus, SmartSolar, and VRM are names of Victron Energy B.V.

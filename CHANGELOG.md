**[README](README.md)** > **Changelog** · [Report an issue](../../issues/new)

# Changelog

All notable changes to this firmware. Versions follow [semver](https://semver.org/); the Matter software version integer for each release is noted since OTA uses it.

## v0.2.0 - Battery Charge shows charging

*Software version `200`*

- **Added:** Battery Charge has a color: green when charging from solar, blue from shore power, white when full, red when not charging. Home shows it after opening the tile. The percentage stays as it was
- **Changed:** Battery Charge is now a color light. No need to pair again

## v0.1.2 - New product ID

*Software version `102` · tested with a Cerbo-S GX on Venus OS v3.86*

- **Changed:** the Matter product ID is now `0x801F`. It was `0x8000`, the ESP-Matter default, which other devices use too. Matter matches updates by this number, so an image meant for another device could have been offered to the bridge
- **Changed:** the pairing QR code, because it contains the product ID. The manual code is still `3497-011-2332`. [Pair again](docs/COMMISSIONING.md#pairing-again) after this update; the setup, energy total, and device details stay
- **Added:** the pairing code on the setup page
- **Added:** the [setup page](https://automatous-io.github.io/victron-cerbo-gx-matter-thread/) opens from a link. `setup.html` is still part of each release, for use without internet
- **Changed:** the setup page has a new layout. It shows how far the connection gets (board, Thread, Cerbo), the firmware version, and links to the repo and its issues
- **Changed:** the flashing guide uses [ESPConnect](docs/FLASHING.md#flash-with-espconnect), with esptool as the command line option
- **Fixed:** solar readings up to 3000 W are accepted. Above 1000 W, Solar and Total use went blank
- **Fixed:** Total use works without a solar charger or a MultiPlus. Without a MultiPlus, Inverter and Charger show off instead of on
- **Added:** a merged image for new boards, and tests that run with one command
- **Changed:** the source is reorganized, with a license header in every file, and the switches are live in a plain `idf.py build`
- **Changed:** names that assumed a van. Van total is now Total use, Van Battery is now Battery Charge, and the bridge is Victron Power. Readings and switches are unchanged

## v0.1.1 - Pairing reset that keeps the setup

*Software version `101`*

- **Added:** `gx-setup unpair` and a Reset pairing button on the setup page. It clears only the pairing and the Thread network; the setup, energy total, and device details stay. Before this, pairing again meant erasing everything the board had saved
- **Fixed:** the maker name is AUTOMATOUS.IO

## v0.1.0 - Real device details

*Software version `100`*

- **Added:** the model, serial number, and firmware version of each Victron device, read from the Cerbo and kept on the board
- **Changed:** version numbers start again at 0.1.0, as a beta

## Before v0.1.0

Sixteen builds on one board in December 2026, numbered v1 to v16. The short version:

- **v1 to v6:** reading the battery monitor and solar charger over MQTT, through the NAT64 of the Thread border router. The XIAO's antenna switch got set properly, and power readings needed a wider range than first assumed. A battery level on a light and then on an outlet was the first thing Home showed
- **v7 to v9:** real switches for the inverter, charger, and relays, with the Cerbo as the source of truth
- **v10 to v14:** the layout Home has today. A bridge instead of a single accessory made everything show up in the Energy section, and the battery percentage went from a humidity sensor to a light
- **v15:** a built-in keepalive. Until then the bridge relied on the one from the [Home Assistant integration](https://github.com/tomer-w/ha-victron-mqtt)
- **v16:** the setup page. Until then the Cerbo's address and ID were compiled in

## Related documentation

- [README](README.md) — project overview and quick start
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

**[README](../README.md)** > **Updating Guide** · [Report an issue](../../../issues/new)

# Updating Guide

## USB update

1. Plug the board into the computer.
2. Open [ESPConnect](https://thelastoutpostworkshop.github.io/ESPConnect/), click **Connect**, and select the board.
3. Go to **Flash Tools** and find **Flash Firmware**.
4. Select `automatous-io-cerbo-gx-bridge-vX.Y.Z-update.bin` and set **Flash offset** to `0x20000`.
5. Leave **Erase entire flash before writing** unchecked.
6. Click **Flash Firmware**, confirm with **Flash**, and wait for it to finish.
7. Click **Disconnect**, then unplug the board and plug it back in.

On the command line, see [Flash with esptool](FLASHING.md#flash-with-esptool).

This writes only the app. Pairing, the Cerbo's address, the energy total, and the device details stay.

Do not erase the flash, and do not use the image without `-update` in its name. Both clear everything, and the board has to be [set up](SETUP.md) and [paired](COMMISSIONING.md) again. If that happens, remove the old bridge from Home first.

## When to pair again

Home keeps what the bridge said about itself at pairing. When a release changes the product ID, the maker, or the list of devices, it is best to [pair again](COMMISSIONING.md#pairing-again) after the update. The [changelog](../CHANGELOG.md) says so for each release that needs it.

## Matter OTA

The firmware has a Matter OTA requestor and two app partitions, so an update over Thread is possible in principle. It has not been tested, and releases do not include an `.ota` image yet. Apple Home has no way to load a custom image, so this would need another provider, such as Home Assistant's Matter Server.

Matter matches an update to a device by vendor and product ID. That is why this bridge has a separate product ID: with a shared one, an image meant for another device could be offered to it.

| Project | Vendor ID | Product ID |
|---|---|---|
| Shelly Gen4 Matter over Thread | `0xFFF1` | `0x8001` to `0x8006` |
| XIAO Soil Moisture Sensor | `0xFFF1` | `0x8010` |
| Victron Cerbo GX Matter over Thread | `0xFFF1` | `0x801F` |

`0x8000` is the default of the ESP-Matter SDK. Any device whose firmware never set a number uses it.

## Version numbering

Versions are semver and surface in Matter as both a text and an integer: major × 10000 + minor × 100 + patch, so 200 for v0.2.0. Controllers use the integer to decide whether an image is newer, and releases always increment it.

## Related documentation

- [README](../README.md) — project overview and quick start
- [Flashing Guide](FLASHING.md) — flashing over USB-C from the browser
- [Setup Guide](SETUP.md) — telling the bridge which Cerbo to use
- [Commissioning Guide](COMMISSIONING.md) — pairing with Apple Home, and pairing again
- [Apple Home](APPLE-HOME.md) — what every number and tile means, and why it looks the way it does
- [MQTT & Safety](MQTT.md) — what is read, what is written, and when
- [Hardware Notes](HARDWARE.md) — board, antenna, Thread, power
- [Building from Source](BUILDING.md) — dev container, tests, release images
- [Troubleshooting](TROUBLESHOOTING.md) — common issues and getting logs
- [Roadmap](ROADMAP.md) — known limitations and planned work
- [Contributing](CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](../CHANGELOG.md) — release history by version

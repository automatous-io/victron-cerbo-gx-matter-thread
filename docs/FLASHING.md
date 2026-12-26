**[README](../README.md)** > **Flashing Guide** · [Report an issue](../../../issues/new)

# Flashing Guide

The XIAO ESP32-C6 has native USB-C with a built-in bootloader. Flashing needs no UART adapter and no soldering. Use [ESPConnect](#flash-with-espconnect) in the browser, or [esptool](#flash-with-esptool) on the command line.

## What you need

You need a [Seeed Studio XIAO ESP32-C6](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/), a USB-C data cable (not a charge-only cable), and a release image from [Releases](../../../releases/latest) or a build you made per [BUILDING.md](BUILDING.md).

Each release has two images:

| File | Address | Use it for |
|---|---|---|
| `automatous-io-cerbo-gx-bridge-vX.Y.Z.bin` | `0x0` | A new board. Contains everything, and clears whatever the board has saved |
| `automatous-io-cerbo-gx-bridge-vX.Y.Z-update.bin` | `0x20000` | A board that already runs this firmware. Keeps pairing and setup, see [UPDATING.md](UPDATING.md) |

## Flash with ESPConnect

ESPConnect is a browser-based ESP32 flashing tool built on Web Serial. No installation required. It works in Chrome, Edge, or any Chromium-based browser on macOS, Windows, and Linux.

### New board

1. Plug the board into the computer.
2. Open [ESPConnect](https://thelastoutpostworkshop.github.io/ESPConnect/) and click **Connect**.
3. Select the board, usually "USB JTAG/serial debug unit". If it is not listed, hold the BOOT button while plugging it in.
4. Go to **Flash Tools** and find **Flash Firmware**.
5. Select `automatous-io-cerbo-gx-bridge-vX.Y.Z.bin` and set **Flash offset** to `0x0`.
6. Check **Erase entire flash before writing**.
7. Click **Flash Firmware**, confirm with **Flash**, and wait for it to finish.
8. Click **Disconnect**, then unplug the board and plug it back in.

Next: [SETUP.md](SETUP.md).

### Update

Same steps, with two differences: select the file ending in `-update.bin`, and set **Flash offset** to `0x20000`.

> ⚠️ Leave **Erase entire flash before writing** unchecked for an update. Erasing clears the pairing and the setup.

> 💡 If ESPConnect does not work on your computer, Espressif's [esptool-js](https://espressif.github.io/esptool-js/) does the same job. The address field is called **Flash Address** and the button **Program**.

## Flash with esptool

Requires [esptool](https://github.com/espressif/esptool) (`pip install esptool`). Add `--port <PORT>` if more than one serial device is connected.

New board:

```sh
esptool --chip esp32c6 erase-flash
esptool --chip esp32c6 write-flash 0x0 automatous-io-cerbo-gx-bridge-vX.Y.Z.bin
```

Update, keeping pairing and setup:

```sh
esptool --chip esp32c6 write-flash 0x20000 automatous-io-cerbo-gx-bridge-vX.Y.Z-update.bin
```

These are the esptool v5 names. On v4 the commands are `erase_flash` and `write_flash`.

## Flash from source

With a local ESP-IDF and ESP-Matter install:

```sh
cd firmware
idf.py build flash monitor
```

Building in the dev container instead? The container cannot reach USB on macOS or Windows; [BUILDING.md](BUILDING.md#flashing-what-you-built) covers building in the container and flashing from the host.

## Related documentation

- [README](../README.md) — project overview and quick start
- [Setup Guide](SETUP.md) — telling the bridge which Cerbo to use
- [Commissioning Guide](COMMISSIONING.md) — pairing with Apple Home, and pairing again
- [Updating Guide](UPDATING.md) — updates that keep pairing and setup
- [Apple Home](APPLE-HOME.md) — what every number and tile means, and why it looks the way it does
- [MQTT & Safety](MQTT.md) — what is read, what is written, and when
- [Hardware Notes](HARDWARE.md) — board, antenna, Thread, power
- [Building from Source](BUILDING.md) — dev container, tests, release images
- [Troubleshooting](TROUBLESHOOTING.md) — common issues and getting logs
- [Roadmap](ROADMAP.md) — known limitations and planned work
- [Contributing](CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](../CHANGELOG.md) — release history by version

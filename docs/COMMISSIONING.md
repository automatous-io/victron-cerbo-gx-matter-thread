**[README](../README.md)** > **Commissioning Guide** · [Report an issue](../../../issues/new)

# Commissioning Guide

## Requirements

You need an Apple home hub that is also a Thread border router, such as a HomePod (2nd gen), a HomePod mini, or an Apple TV 4K with Thread. The hub, the iPhone, and the Cerbo have to be on the same network. Keep them all on the current software: Home's Energy section and the way it lists bridged devices changed during iOS 27, and hubs on different versions give inconsistent results.

> ⚠️ **Test credentials**: This device uses VID `0xFFF1` / PID `0x801F` and is not CSA-certified. Home warns about an uncertified accessory. That is part of the flow.

## Apple Home

1. Plug the board in close to the iPhone. Pairing is open for 15 minutes after it starts.
2. In the Home app, tap the plus button, then Add Accessory, and scan this code. It is also step 3 on the [setup page](https://automatous-io.github.io/victron-cerbo-gx-matter-thread/).

<p align="center">
  <img src="images/matter-pairing-code.png" alt="Matter pairing code for the Cerbo GX Bridge, manual code 3497-011-2332" width="240">
</p>

3. Without a camera, tap More Options and type `3497-011-2332`.
4. When Home says the accessory is not certified, tap Add Anyway.
5. Home then goes through the devices behind the bridge one by one. The names come from the bridge, so you can keep them.

The code is the same on every board with this firmware. That is safe as long as you pair it yourself: a paired board does not accept anyone else until you open it up in Home.

Give it a minute. Readings start when the board has joined Thread and reached the Cerbo. If they do not, see [TROUBLESHOOTING.md](TROUBLESHOOTING.md).

## Other ecosystems

The bridge has only been paired with Apple Home. It uses standard Matter device types, so others may show the switches and the power readings, but nobody has tried. Two things to know if you do. The border router has to offer NAT64, which translates between Thread and the Cerbo's IPv4 address. Home Assistant needs **Enable test-net DCL usage** turned on in its Matter Server before it accepts test credentials. [Report the result](../../../issues) and the compatibility table can record it.

## Pairing again

Needed after some updates (the [changelog](../CHANGELOG.md) says so), or when Home keeps showing old names or details. Home remembers what the bridge said about itself when it was paired.

1. Remove the bridge in the Home app.
2. Open the [setup page](https://automatous-io.github.io/victron-cerbo-gx-matter-thread/), connect to the board, and press **Reset pairing**, near the bottom.
3. Scan the code again within 15 minutes.

The Cerbo's address, the VRM Portal ID, the Total use kWh, and the device details stay on the board. Rooms and automations have to be set up again in Home, because the devices get new identities.

## Related documentation

- [README](../README.md) — project overview and quick start
- [Flashing Guide](FLASHING.md) — flashing over USB-C from the browser
- [Setup Guide](SETUP.md) — telling the bridge which Cerbo to use
- [Updating Guide](UPDATING.md) — updates that keep pairing and setup
- [Apple Home](APPLE-HOME.md) — what every number and tile means, and why it looks the way it does
- [MQTT & Safety](MQTT.md) — what is read, what is written, and when
- [Hardware Notes](HARDWARE.md) — board, antenna, Thread, power
- [Building from Source](BUILDING.md) — dev container, tests, release images
- [Troubleshooting](TROUBLESHOOTING.md) — common issues and getting logs
- [Roadmap](ROADMAP.md) — known limitations and planned work
- [Contributing](CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](../CHANGELOG.md) — release history by version

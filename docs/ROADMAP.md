**[README](../README.md)** > **Roadmap** · [Report an issue](../../../issues/new)

# Roadmap

What is planned and what is known to be missing. This is a spare-time project; the order may change, and there are no dates.

## Next

- **Cerbo alarm as a sensor** (`platform/0/Notifications/NumberOfActiveAlarms`), so that Home can send a notification when the Cerbo raises one.
- **Shore power connected or not** (`vebus/<n>/Ac/ActiveIn/Connected`), also as a sensor, for notifications and automations.

## Later

- **Tank levels.** Home has no tank tile, so they would need the same trick as Battery Charge. The Cerbo-S GX this is tested on has no tank inputs, so this needs another GX device or a separate tank sensor to test.
- **Temperatures**: the MultiPlus and any temperature sensors on the Cerbo. The Cerbo-S GX has no temperature inputs either.
- **Several solar chargers**, added up. Today only the one with the lowest number counts.
- **24 V and 48 V banks, and three-phase systems.** Mostly a matter of ranges and of somebody who can test it.
- **A password and the encrypted MQTT port**, for a Cerbo whose security profile is Weak or Secured.
- **Matter OTA.** The firmware has the receiving side. Nobody has tested it, and there is no `.ota` image yet ([UPDATING.md](UPDATING.md#matter-ota)).

## Not tested yet

- The kWh history over a sunny day. Matter counts produced energy separately from used energy, and how Home draws that for Solar has not been seen yet.
- Runs of several days, and what happens when the home hub or the Cerbo restarts in between.
- Any border router or ecosystem other than Apple's.
- Any Victron equipment outside the [compatibility table](../README.md#compatibility).

A [report](../../../issues/new) on any of these is worth more than code.

## Considered

- Time to go and today's solar yield. The Cerbo has both, but Home is not known to have a place for them.
- Matter's solar and battery device types. They are the right ones, and Home shows them as "Not Supported" today ([APPLE-HOME.md](APPLE-HOME.md#why-it-looks-this-way)).

## Watching

- Apple Home support for solar and battery device types, and for a battery tile that shows its percentage. When that arrives, Battery Charge can stop pretending to be a light.
- The firmware version of bridged devices, which Home does not show. The bridge reports it as text but not as the optional number, which might be what Home looks for.

## Related documentation

- [README](../README.md) — project overview and quick start
- [Flashing Guide](FLASHING.md) — flashing over USB-C from the browser
- [Setup Guide](SETUP.md) — telling the bridge which Cerbo to use
- [Commissioning Guide](COMMISSIONING.md) — pairing with Apple Home, and pairing again
- [Updating Guide](UPDATING.md) — updates that keep pairing and setup
- [Apple Home](APPLE-HOME.md) — what every number and tile means, and why it looks the way it does
- [MQTT & Safety](MQTT.md) — what is read, what is written, and when
- [Hardware Notes](HARDWARE.md) — board, antenna, Thread, power
- [Building from Source](BUILDING.md) — dev container, tests, release images
- [Troubleshooting](TROUBLESHOOTING.md) — common issues and getting logs
- [Contributing](CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](../CHANGELOG.md) — release history by version

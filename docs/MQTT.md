**[README](../README.md)** > **MQTT & Safety** · [Report an issue](../../../issues/new)

# MQTT & Safety

The bridge is an ordinary client of the MQTT service on the Cerbo ([dbus-flashmq](https://github.com/victronenergy/dbus-flashmq)), on port 1883. This page lists everything it reads and everything it sends. `<id>` is the VRM Portal ID and `<n>` the number of the device on that Cerbo.

## What it reads

Readings, under `N/<id>/`:

| Topic | Used for |
|---|---|
| `battery/<n>/Dc/0/Power`, `Dc/0/Voltage` | Battery |
| `battery/<n>/Soc` | Battery Charge |
| `solarcharger/<n>/State`, `vebus/<n>/State` | Battery Charge, to see when the battery is full |
| `battery/<n>/History/ChargedEnergy`, `DischargedEnergy` | Battery, lifetime kWh |
| `solarcharger/<n>/Yield/Power`, `Yield/User` | Solar, live and lifetime |
| `vebus/<n>/Ac/Out/L1/P` | Inverter, AC output |
| `vebus/<n>/Ac/ActiveIn/L1/P` | Charger, shore power |
| `vebus/<n>/Mode`, `ModeIsAdjustable` | Inverter and Charger switches |
| `system/0/Relay/0/State`, `Relay/1/State` | Relay 1 and Relay 2 |
| `settings/0/Settings/Relay/Function`, `Relay/1/Function` | Whether a relay may be switched |

Finding the devices: `battery/+/ProductId`, `solarcharger/+/ProductId`, `vebus/+/ProductId`, `system/0/ActiveBatteryService`, and `system/0/VebusInstance`.

Device details: the product name, serial number, and firmware version of each device, and the model, serial number, and Venus OS version of the Cerbo.

A reading is used only if it is a complete number in a plausible range. It is dropped when nothing has refreshed it for 400 seconds, and all of them are dropped at once when the connection is lost. Home then shows no value instead of an old one.

## Keepalive

The Cerbo stops publishing 60 seconds after the last client asked it to continue, and otherwise sends only changes. The bridge asks by itself:

| When | Topic | Payload |
|---|---|---|
| On connecting, then every 3 minutes | `R/<id>/keepalive` | Empty: send every value once |
| Every 30 seconds in between | `R/<id>/keepalive` | `{"keepalive-options":["suppress-republish"]}`: just carry on |

This changes nothing on the Cerbo, and other clients such as Home Assistant can keep sending theirs. The rhythm is the one used by the [Home Assistant integration](https://github.com/tomer-w/ha-victron-mqtt).

## What it writes

Only these, and only when somebody operates a switch in Home:

| Switch | Topic | Value |
|---|---|---|
| Inverter | `W/<id>/vebus/<n>/Mode` | Off: 4 (off). On: 3 (on) |
| Charger | `W/<id>/vebus/<n>/Mode` | Off: 2 (inverter only). On: 3 (on). With the inverter off: 4 (off) and 1 (charger only) |
| Relay 1 | `W/<id>/system/0/Relay/0/State` | 0 or 1 |
| Relay 2 | `W/<id>/system/0/Relay/1/State` | 0 or 1 |

The values come from Victron's [register list](https://github.com/victronenergy/dbus_modbustcp/blob/master/attributes.csv).

## Safety rules

- The Cerbo is the source of truth. Tiles follow what it reports, including changes made on its screen.
- Starting up, reconnecting, and syncing never write anything.
- A command is refused when the Cerbo is not currently reporting the value, or when it says the MultiPlus mode is not adjustable.
- A relay is switched only if its function on the Cerbo is Manual. The Cerbo would accept the write either way and move the contact, even if an alarm or generator function controls the relay.
- Without a clear choice of MultiPlus, the Inverter and Charger switches send nothing.
- A command that could not be sent within 3 seconds is dropped, so it does not arrive late.
- If the Cerbo does not confirm a change within 10 seconds, the tile goes back.

Any change that adds a write, or makes one happen without a tap, goes against the design of this project.

## Security

MQTT on port 1883 is unencrypted and has no password. Anyone on the same network can read the same values and send the same commands, with or without this bridge. Use it on a network where you trust every device, and keep guests on a separate one.

The bridge has no way to enter a password or use the encrypted port 8883 yet ([ROADMAP.md](ROADMAP.md)).

The Cerbo's address and the VRM Portal ID are kept on the board without encryption, so whoever holds the board can read them. The log shows only the last 4 characters of the ID, and no serial numbers. It does show the Cerbo's address, so look through a log before you post it.

## Related documentation

- [README](../README.md) — project overview and quick start
- [Flashing Guide](FLASHING.md) — flashing over USB-C from the browser
- [Setup Guide](SETUP.md) — telling the bridge which Cerbo to use
- [Commissioning Guide](COMMISSIONING.md) — pairing with Apple Home, and pairing again
- [Updating Guide](UPDATING.md) — updates that keep pairing and setup
- [Apple Home](APPLE-HOME.md) — what every number and tile means, and why it looks the way it does
- [Hardware Notes](HARDWARE.md) — board, antenna, Thread, power
- [Building from Source](BUILDING.md) — dev container, tests, release images
- [Troubleshooting](TROUBLESHOOTING.md) — common issues and getting logs
- [Roadmap](ROADMAP.md) — known limitations and planned work
- [Contributing](CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](../CHANGELOG.md) — release history by version

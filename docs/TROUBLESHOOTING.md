**[README](../README.md)** > **Troubleshooting** · [Report an issue](../../../issues/new)

# Troubleshooting

Start with the setup page. Plug the board into a computer, open the [setup page](https://automatous-io.github.io/victron-cerbo-gx-matter-thread/) in Chrome or Edge, and press **Connect**. It says in plain words whether the board has settings, whether it reaches the Cerbo, and which devices it found.

## Setup

**"Cerbo not reachable."** Check the address, and that MQTT is on. The Local network security profile has to be Unsecured, because the bridge cannot enter a password. [SETUP.md](SETUP.md#on-the-cerbo) shows where all of these are. If the Cerbo's address changed, reserve it in the router and save the new one.

**"The Cerbo does not answer to this VRM Portal ID."** The ID has 12 characters and is [in the VRM menu](SETUP.md#on-the-cerbo) of the Cerbo. The number in the web address of the VRM portal is a different one.

**"Not detected."** That is fine for a solar charger or MultiPlus you do not have ([SETUP.md](SETUP.md#which-devices-it-picks)). With several battery monitors or inverters and none selected on the Cerbo, the bridge picks none on purpose ([SETUP.md](SETUP.md#which-devices-it-picks)).

**The board is not in the list, or the port is in use.** Close ESPConnect and any serial monitor. Use a data-capable USB-C cable. The page needs Chrome or Edge; Safari and Firefox cannot talk to USB serial devices this way.

## Pairing

**Home does not find the accessory.** Pairing is open for 15 minutes after the board starts, and only if it is not paired already. Unplug it, plug it back in, and try again close to the iPhone. If it was paired before, reset the pairing on the setup page first ([COMMISSIONING.md](COMMISSIONING.md#pairing-again)).

**Home says the accessory is not certified.** That is expected. Tap Add Anyway.

**Old names or details stay.** Home keeps what the bridge said at pairing. [Pair again](COMMISSIONING.md#pairing-again).

## In Home

**Everything says "No Response".** The board has no power or no Thread connection. If the inverter is off, check that the board, the home hub, and the router are not on an AC outlet that it feeds.

**The Energy section shows no values.** The board is connected to Home but has nothing from the Cerbo. The setup page tells you why.

**Solar, Battery, and Total use are missing, but the switches are there.** Update the iPhone and the home hubs. Bridged devices are reported to be listed individually only from iOS 27.3.

**A switch goes back by itself.** The Cerbo did not confirm the change, or the bridge refused it: the state was not known yet, or the Cerbo says the mode is not adjustable. The log names the reason.

**A relay does not switch.** Its function on the Cerbo has to be [Manual](SETUP.md#on-the-cerbo). Relay 1 is set to Alarm relay out of the box.

**Charger shows 0 W.** It shows shore power only. Solar charging is under Solar.

**Battery Charge flips back when tapped.** It is a display, not a light.

**Battery Charge is red.** The battery is not charging. The loads come first: with 10 W of solar and 30 W of loads, nothing is left for the battery.

**Battery Charge has no color.** Open the tile, Home does not show the color on the outside. If it has none there either, restart the board. If that does not help, [pair again](COMMISSIONING.md#pairing-again).

**An alarm sounded when switching the Inverter.** This happened once in the test van: the MultiPlus reported a low battery voltage while it was switching off and on, although the battery was well charged. It cleared by itself and did not come back in a later test. If yours keeps reporting it, look at the battery and its cables, not at the bridge.

## Getting logs

The setup page has a **Board log** section with a button to save it. In a terminal on macOS:

```sh
cat /dev/cu.usbmodem*
```

The log shows the Thread connection and signal strength every 30 seconds, the connection to the Cerbo, readings, and every switch command with its result. It contains the Cerbo's local address, so remove that before you post it. The VRM Portal ID is shortened to its last 4 characters, and serial numbers are left out.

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
- [Roadmap](ROADMAP.md) — known limitations and planned work
- [Contributing](CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](../CHANGELOG.md) — release history by version

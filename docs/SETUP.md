**[README](../README.md)** > **Setup Guide** · [Report an issue](../../../issues/new)

# Setup Guide

The bridge needs to know two things: the Cerbo's address and its VRM Portal ID. You type them in once, on a web page that talks to the board over USB. Everything else, such as the numbers of the battery monitor, solar charger, and MultiPlus, it finds by itself.

## On the Cerbo

The menus differ between the two interfaces of Venus OS. The pictures show the new one, on a Cerbo-S GX with Venus OS v3.86.

| What | New interface | Classic interface |
|---|---|---|
| Turn on MQTT | Settings, Integrations, MQTT Access | Settings, Services, MQTT |
| Security profile | Settings, General, Access & Security | Settings, General |
| Address | Settings, Connectivity | Settings, Ethernet or WiFi |
| VRM Portal ID | Settings, VRM | Settings, VRM online portal |
| Relay function | Settings, Integrations, Relays | Settings, Relay |

1. Turn on MQTT.

<p align="center">
  <img src="images/cerbo-mqtt-access.png" alt="The Integrations menu of a Cerbo GX with MQTT Access turned on, near the bottom under Server Applications" width="560">
</p>

2. Check the Local network security profile. The bridge connects without a password. With Weak or Secured, the Cerbo asks for one and the bridge cannot connect. It has to be Unsecured. Read [what that means](MQTT.md#security) first.

<p align="center">
  <img src="images/cerbo-security-profile.png" alt="The Access and Security menu with the Local network security profile set to Unsecured" width="560">
</p>

3. Note the address. Reserve it in your router so that it stays the same.

<p align="center">
  <img src="images/cerbo-address.png" alt="The Connectivity menu, where the address is shown next to Ethernet or Wi-Fi. It is covered in this picture" width="560">
</p>

4. Note the VRM Portal ID. It has 12 characters, 0-9 and a-f. The number in the web address of the VRM portal is something else.

<p align="center">
  <img src="images/cerbo-vrm-portal-id.png" alt="The VRM menu, where the VRM Portal ID is in the second row. It is covered in this picture" width="560">
</p>

5. If you want to switch a relay from Home, set its function to Manual.

<p align="center">
  <img src="images/cerbo-relays.png" alt="The Relays menu with the function of Relay 1 and Relay 2 set to Manual" width="560">
</p>

The Cerbo does not need a VRM account or an internet connection for this. The ID is part of every MQTT topic it publishes.

## With the setup page

1. Plug the board into the computer. Close ESPConnect and any serial monitor.
2. Open the [setup page](https://automatous-io.github.io/victron-cerbo-gx-matter-thread/) in Chrome or Edge. What you type goes over the cable to the board and nowhere else. Without internet, download `setup.html` from [Releases](../../../releases/latest) beforehand and open the file. It is the same page.

<p align="center">
  <img src="images/setup-page.png" alt="The setup page before connecting, with the Connect button, the fields for the address and VRM Portal ID, and the pairing code" width="560">
</p>

3. Press **Connect** and pick the board.
4. Type the address and the ID, then press **Save**.
5. The page tells you when the bridge has reached the Cerbo and what it found there. A board that is not paired yet has no Thread network, so it cannot check until step 3 on the page is done: [pair it](COMMISSIONING.md) and look again.

At the top of the page, Board, Thread, and Cerbo GX light up as each part connects.

The settings are kept on the board, in flash and unencrypted. They survive power cuts, updates, and pairing again. New settings are used at once, without a restart.

## Without the page

The same thing from a terminal on macOS or Linux, with your values and port:

```sh
echo 'gx-setup host=192.168.1.20 id=0123456789ab' > /dev/cu.usbmodem2101
```

| Line | What it does |
|---|---|
| `gx-setup host=… id=…` | Saves the settings. Either one may be left out once both are known |
| `gx-setup` | Prints what is saved, with only the last 4 characters of the ID |
| `gx-setup unpair` | Makes the board ready to pair again ([COMMISSIONING.md](COMMISSIONING.md#pairing-again)) |

## Which devices it picks

| Device | Choice |
|---|---|
| Battery monitor | The one selected on the Cerbo, or the only one there |
| MultiPlus | The one the Cerbo uses for its overview, or the only one there |
| Solar charger | The one with the lowest device number |

With several battery monitors or inverters and no choice made on the Cerbo, the bridge picks none. A guess could show the wrong battery or switch the wrong inverter. With several solar chargers, Solar and Total use read too low, because only one is counted.

A system without a solar charger or without a MultiPlus works too. The setup page says "Not detected", and Total use counts the missing one as 0 W. Without a MultiPlus, Inverter and Charger stay off and do nothing. A battery monitor is needed: without one there is no Battery, Battery Charge, or Total use.

## Related documentation

- [README](../README.md) — project overview and quick start
- [Flashing Guide](FLASHING.md) — flashing over USB-C from the browser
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

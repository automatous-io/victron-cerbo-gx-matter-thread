**[README](../README.md)** > **Hardware Notes** · [Report an issue](../../../issues/new)

# Hardware Notes

## The board

<p align="center">
  <img src="images/xiao-esp32c6.png" alt="Seeed Studio XIAO ESP32-C6, seen from above" width="240">
  <br>
  <em>Picture: Seeed Studio, from the <a href="https://docs.zephyrproject.org/latest/boards/seeed/xiao_esp32c6/doc/index.html">Zephyr Project</a></em>
</p>

A [Seeed Studio XIAO ESP32-C6](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/), and nothing else. It is a thumbnail-sized board with an ESP32-C6, 4 MB of flash, USB-C, and an 802.15.4 radio for Thread. There is nothing to solder and nothing to wire to the Cerbo: the two talk over the network.

The firmware does not use the board's LED or buttons. Everything it has to say goes to the [log](TROUBLESHOOTING.md#getting-logs). The BOOT button only matters when the board does not show up for flashing.

Other ESP32-C6 boards with 4 MB of flash will probably run it too, with one thing to check: the antenna switch below is specific to the XIAO.

## Antenna

The XIAO routes its radio through a switch that has to be powered and pointed at an antenna:

| GPIO | Function | Set to |
|---|---|---|
| 3 | RF switch enable | Low, enabled |
| 14 | Antenna select | Low, the built-in antenna. High is the external U.FL connector |

The firmware does this before the radio starts ([antenna.cpp](../firmware/main/antenna.cpp)). To use an external antenna, change the level of GPIO14 there and build it yourself. Without one attached, leave it as it is.

## Thread

The bridge is a Thread router, not a sleepy device, so it also extends the mesh for whatever is near it. The log prints the signal strength of nearby Thread devices every 30 seconds.

## Power

Any USB-C supply that is always on works. In a 12 V system, such as a van, boat, or cabin, a 12 V USB adapter does the job.

> ⚠️ Do not use an AC outlet that the MultiPlus feeds. Switching the Inverter off in Home would switch the bridge off too, and Home could not switch it back on. The same goes for the home hub, the router, and anything else between your phone and the Cerbo.

After a power cut, the readings come back by themselves.

## Why no WiFi

The ESP32-C6 has WiFi, but only one radio for everything. Espressif lists WiFi together with a Thread router as [unstable](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c6/api-guides/coexist.html), so the firmware leaves WiFi out. The way to the Cerbo is Thread to the border router, which translates to IPv4 (NAT64), and from there over your normal network. It also means there is no WiFi password to type in or to change later.

## Related documentation

- [README](../README.md) — project overview and quick start
- [Flashing Guide](FLASHING.md) — flashing over USB-C from the browser
- [Setup Guide](SETUP.md) — telling the bridge which Cerbo to use
- [Commissioning Guide](COMMISSIONING.md) — pairing with Apple Home, and pairing again
- [Updating Guide](UPDATING.md) — updates that keep pairing and setup
- [Apple Home](APPLE-HOME.md) — what every number and tile means, and why it looks the way it does
- [MQTT & Safety](MQTT.md) — what is read, what is written, and when
- [Building from Source](BUILDING.md) — dev container, tests, release images
- [Troubleshooting](TROUBLESHOOTING.md) — common issues and getting logs
- [Roadmap](ROADMAP.md) — known limitations and planned work
- [Contributing](CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](../CHANGELOG.md) — release history by version

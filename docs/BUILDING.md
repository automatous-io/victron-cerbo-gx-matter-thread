**[README](../README.md)** > **Building from Source** · [Report an issue](../../../issues/new)

# Building from Source

## Dev container

The repo ships a [dev container](../.devcontainer/) pinned to ESP-IDF v6.0.2 and ESP-Matter release/v1.6.1 (commit `29adc7a0`), the exact environment releases are built with. Open the repo folder in VS Code with the Dev Containers extension (or any devcontainer-compatible tool), accept "Reopen in Container," and build from the container terminal:

```sh
cd firmware
. $IDF_PATH/export.sh
. $ESP_MATTER_PATH/export.sh
idf.py build
```

Building the container takes a while the first time and about 11 GB of disk. The first firmware build downloads the managed components per [dependencies.lock](../firmware/dependencies.lock), so everyone resolves identical versions. A full build needs a few GB of memory. On a small machine, put `taskset -c 0-5` in front of `idf.py` to use fewer cores.

## Flashing what you built

The container cannot see USB on macOS or Windows without going through a few hoops. The normal workflow is to build inside and flash from the host. The build output sits in the bind-mounted workspace, visible to both:

```sh
# in the container, from firmware/
python3 ../scripts/make-release-bin.py
```

Then flash the files in `releases/` with ESPConnect or esptool, as in [FLASHING.md](FLASHING.md).

## Tests

```sh
firmware/tests/run.sh
```

Runs on the computer in a few seconds, without a board. The parts that decide something (which readings to believe, when a switch may write, how the typed-in setup is read, how devices are found) have no ESP-IDF dependency, and the tests compile the same files the firmware does.

| Test | What it covers |
|---|---|
| `readings_test` | Parsing, ranges, expiry, Total use, energy counting, keepalive timing |
| `control_test` | Inverter and charger modes, refusals, confirmation, and timeouts |
| `setup_test` | The typed-in setup and finding the devices |
| `details_test` | Models, serial numbers, and firmware versions |
| `setup_page_test` | The script in `setup.html` against the firmware's parser |

They need the managed components, which the first firmware build downloads.

## Manual toolchain

Without the container, install [ESP-IDF v6.0.2](https://docs.espressif.com/projects/esp-idf/en/v6.0.2/esp32c6/get-started/index.html) and ESP-Matter at the commit above; the [Dockerfile](../.devcontainer/Dockerfile) lists every step. The target (`esp32c6`) and all project settings come from [sdkconfig.defaults](../firmware/sdkconfig.defaults). Other versions may work but are unsupported; the combination of Matter and OpenThread is sensitive to toolchain drift.

## What's where

| File in `firmware/main` | What it does |
|---|---|
| `app_main.cpp` | Starts everything |
| `gx_setup` | The Cerbo's address and VRM Portal ID, typed in over USB |
| `gx_link.cpp` | Finds the way to the Cerbo through the Thread border router and keeps the session alive |
| `gx_mqtt.cpp` | The MQTT session, and the only place that publishes |
| `gx_discovery.h`, `gx_readings.h`, `gx_details.h`, `gx_keepalive.h`, `gx_control.h` | The decisions, tested on the computer |
| `matter_bridge.cpp` | The Matter bridge and the details of each device behind it |
| `power_sensors.cpp` | Solar, Battery, and Total use |
| `power_controls.cpp` | Inverter, Charger, and the relays |
| `battery_tile.cpp` | Battery Charge |
| `board_info` | The maker, model, and serial number of the bridge |

The device identity uses test credentials. The example DAC provider only embeds keys for PIDs `0x8000` through `0x801F`, and this project uses `0x801F`. A PID outside that range needs a factory partition from ESP-Matter's `mfg_tool`. If you build a different firmware from this one, give it another number ([why](UPDATING.md#matter-ota)). The pairing QR code contains the number, so it changes with it. Run `idf.py fullclean` after changing the number: an incremental build keeps the certificate of the old one, and the release script refuses to package that.

## Test builds

Under `idf.py menuconfig`, the Cerbo GX Bridge Configuration menu has one option, "Send switch commands to the Cerbo". With it off, a tap in Home is logged with what it would send, nothing is sent, and the tile returns to its real state. Use this when working on the switches. The release script refuses to package such a build.

## Release builds

A release consists of the merged image for new boards, flashable at `0x0`, and the app alone for updates, flashable at `0x20000`:

```sh
idf.py build
python3 ../scripts/make-release-bin.py
# -> releases/automatous-io-cerbo-gx-bridge-vX.Y.Z.bin
# -> releases/automatous-io-cerbo-gx-bridge-vX.Y.Z-update.bin
```

The script verifies that `PROJECT_VER` and `PROJECT_VER_NUMBER` in [CMakeLists.txt](../firmware/CMakeLists.txt) agree with each other and with the version compiled into the binary, and refuses a stale build rather than packaging it under the wrong version. `setup.html` shows the version too, and `setup_page_test` fails if it is not the same.

Naming and the release process are in [CONTRIBUTING.md](CONTRIBUTING.md).

Publishing a release on GitHub also updates the [setup page](https://automatous-io.github.io/victron-cerbo-gx-matter-thread/), with the `setup.html` of that release ([pages.yml](../.github/workflows/pages.yml)). This needs GitHub Pages turned on once, under Settings, Pages, Source: GitHub Actions.

## Related documentation

- [README](../README.md) — project overview and quick start
- [Flashing Guide](FLASHING.md) — flashing over USB-C from the browser
- [Setup Guide](SETUP.md) — telling the bridge which Cerbo to use
- [Commissioning Guide](COMMISSIONING.md) — pairing with Apple Home, and pairing again
- [Updating Guide](UPDATING.md) — updates that keep pairing and setup
- [Apple Home](APPLE-HOME.md) — what every number and tile means, and why it looks the way it does
- [MQTT & Safety](MQTT.md) — what is read, what is written, and when
- [Hardware Notes](HARDWARE.md) — board, antenna, Thread, power
- [Troubleshooting](TROUBLESHOOTING.md) — common issues and getting logs
- [Roadmap](ROADMAP.md) — known limitations and planned work
- [Contributing](CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](../CHANGELOG.md) — release history by version

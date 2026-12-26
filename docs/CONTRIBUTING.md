**[README](../README.md)** > **Contributing** · [Report an issue](../../../issues/new)

# Contributing

Field reports, docs fixes, and firmware PRs are all welcome. This is a small repo with one firmware for one job, and there is no heavy process.

The most useful contribution needs no code: what happened with your Victron equipment. Open an [issue](../../../issues/new) with your GX device and Venus OS version, battery monitor, solar charger, inverter/charger, home hub, and iOS version, and say what Home shows. If you attach a log, remove the Cerbo's address first ([TROUBLESHOOTING.md](TROUBLESHOOTING.md#getting-logs)).

For code, build in the [dev container](BUILDING.md), run `firmware/tests/run.sh`, and note what was tested on a real board. Work on the switches with a [test build](BUILDING.md#test-builds) first. The [safety rules](MQTT.md#safety-rules) are not negotiable: nothing is written to the Cerbo unless somebody operates a switch.

Commits follow [Conventional Commits](https://www.conventionalcommits.org/) with a lowercase imperative subject, using `feat`, `fix`, `docs`, `chore`, and `build`. Branches are named `type/short-kebab-description`. Releases are tagged `vX.Y.Z`, with assets built by the script in `scripts/` ([BUILDING.md](BUILDING.md#release-builds)) and a matching [CHANGELOG.md](../CHANGELOG.md) entry.

Contributions are accepted under [Apache 2.0](../LICENSE).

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
- [Roadmap](ROADMAP.md) — known limitations and planned work
- [Changelog](../CHANGELOG.md) — release history by version

# Security Policy

This is open source firmware for personal use on hardware you own. It is not a
certified Matter product and ships on shared test credentials, and it talks to
the Cerbo over an unencrypted MQTT connection without a password. See
[MQTT & Safety](docs/MQTT.md#security) for what that means.

## Reporting

For a functional bug, including a switch that does something unexpected, open a
normal issue. For something genuinely exploitable, an attacker-reachable flaw, a
credential or key exposure, or a commissioning or OTA weakness, use GitHub's
[private vulnerability reporting](https://github.com/automatous-io/victron-cerbo-gx-matter-thread/security/advisories/new)
on this repository so it can be triaged before disclosure.

Do not post your VRM Portal ID or the address of your Cerbo in an issue.

## How issues are handled

Fixes and disclosure happen in the open: a public issue, a pull request, and a
note in CHANGELOG.md and the release notes. Severity is assessed by the
maintainer. A formal advisory or CVE is reserved for vulnerabilities that are
remotely exploitable or expose credentials or keys. Reliability bugs are fixed
and documented as normal issues, not advisories.

## Supported versions

The latest released version receives fixes. Older versions do not.

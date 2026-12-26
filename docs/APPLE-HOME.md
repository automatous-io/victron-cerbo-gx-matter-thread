**[README](../README.md)** > **Apple Home** · [Report an issue](../../../issues/new)

# Apple Home

What every number and tile means, and why it looks the way it does.

## Energy section

<p align="center">
  <img src="images/apple-home-energy-total.png" alt="The Energy page in Apple Home with All Home at 107 W" width="420">
  <br>
  <img src="images/apple-home-energy.png" alt="The list behind All Home, with Battery at -107 W, Solar at 0 W, and Total use at 107 W" width="620">
</p>

Tapping All Home opens the list. All of these are live power in watts.

| Name | What it means | Where it comes from |
|---|---|---|
| Solar | What the panels are producing right now | Solar charger |
| Battery | Power into the battery (positive, charging) or out of it (negative, powering the loads) | Battery monitor |
| Total use | Everything the system is using right now, 12 V and AC, including conversion losses | Calculated by the bridge |
| All Home | The total Home calculates. It follows Total use | Apple Home |

**Total use = Solar + shore power - Battery**

| Situation | Solar | Shore | Battery | Total use |
|---|---|---|---|---|
| Sunny day, measured | 134 W | 0 W | +88 W | 46 W |
| Night, measured | 0 W | 0 W | -107 W | 107 W |
| Plugged in, example | 0 W | 900 W | +600 W | 300 W |

The Cerbo's screen shows the same readings, here at another time the same evening. Total use is not on it, because the bridge calculates that:

<p align="center">
  <img src="images/cerbo-brief.png" alt="The Cerbo GX start page with the battery at 91%, 13.27 V, and -40 W, solar at 0 W, and AC loads at 14 W" width="560">
</p>

The three readings arrive at slightly different moments, so Total use can jump briefly when something large switches on. It is never shown below 0. A system without a solar charger or MultiPlus counts it as 0 W.

## Electricity usage

<p align="center">
  <img src="images/apple-home-usages.png" alt="The Usages card in Apple Home's Energy section, showing Battery" width="230">
  <img src="images/apple-home-electricity-usage.png" alt="The Electricity Usage page with a menu to choose Battery, Solar, or Van total, above a chart for the week" width="480">
</p>

Home also keeps a kWh history, under Usages on the Energy page. Tap the card, and the menu at the top switches between Battery, Solar, and Total use. It comes from the lifetime kWh that the bridge reports: charged and discharged for the battery, produced for solar, and used for Total use. The card appears some time after pairing, and the history starts there.

Battery can go below zero. That is a day on which more came out of it than went in.

## Tiles

<p align="center">
  <img src="images/apple-home-tiles.png" alt="The Battery Charge, Charger, Inverter, Relay 1, and Relay 2 tiles in Apple Home" width="480">
</p>

| Tile | What it shows | What a tap does |
|---|---|---|
| Battery Charge | How full the battery is, as the brightness of a light. Open it to see whether it is charging, by color. Off until the first reading arrives | Nothing, it flips back |
| Inverter | Watts used by the AC outlets. Already part of Total use, so do not add it | Turns the whole MultiPlus fully off or on |
| Charger | Shore power coming in. 0 W when not plugged in. Solar charging is not included | Turns only the shore charger off or on |
| Relay 1, Relay 2 | Whether the relay is on | Switches the relay, only if its function on the Cerbo is Manual |

Battery and Battery Charge are two different things: Battery is how fast it is filling or draining, and Battery Charge is how full it is and whether it is charging.

The color of Battery Charge shows after opening the tile. On the outside, Home shows the same white tile for every color.

| Color | Meaning |
|---|---|
| Green | Charging from solar |
| Blue | Charging from shore power |
| White | Full: a charger is in float or storage and the battery is not feeding the loads. Also when the battery power is unknown |
| Red | Not charging |

<p align="center">
  <img src="images/apple-home-battery-colors.png" alt="Battery Charge opened in Apple Home four times: green, blue, white, and red, each filled to the battery percentage" width="640">
  <br>
  <em>Battery Charge, opened: charging from solar, charging from shore power, full, not charging.</em>
</p>

Charging starts at 10 W into the battery and ends below 5 W. With both solar and shore power, the one that gives more after the AC loads counts. A change has to last 10 seconds, so a cloud or a short load does not change the color. Charging from anything else, such as an alternator, shows as green.

Home also shows a Battery Level in the details of Solar, Battery, and Total use. That is the same battery. It can be one percent lower than the tile, because the two are rounded differently.

Home treats the four switches as outlets and Battery Charge as a light. Siri and Home commands that cover all outlets include the inverter, and "turn off the lights" includes Battery Charge, which ignores it. Check scenes and automations that address a whole room.

## Device details

| | Bridge | Devices behind it |
|---|---|---|
| Manufacturer | AUTOMATOUS.IO | Victron Energy |
| Model | Matter Bridge for Cerbo GX | Read from the Cerbo, for example SmartSolar Charger MPPT 150/35 |
| Serial number | `CGX-` and the last 6 characters of the board's MAC address | Read from the Cerbo |
| Hardware | Seeed XIAO ESP32-C6 | Not given |
| Firmware | The version of this firmware | Read from the Cerbo |

Inverter and Charger are the same MultiPlus, Battery and Battery Charge the same battery monitor, and the relays belong to the Cerbo, so those share their details. Total use is calculated by the bridge and says so. Matter allows 32 characters for a model, so a long name loses its end.

Two things Home does differently. For Solar, Battery, and Total use it shows the details of the bridge, although the bridge reports separate details for each of them. It also shows no firmware version for the switches, although they report one. The bridge can change neither as far as is known.

The switches and Battery Charge show the Victron device behind them:

| | | |
|---|---|---|
| <img src="images/apple-home-details-inverter.png" alt="Inverter details: Victron Energy, MultiPlus Compact 12/2000/80-50" width="260"> | <img src="images/apple-home-details-charger.png" alt="Charger details: Victron Energy, MultiPlus Compact 12/2000/80-50" width="260"> | <img src="images/apple-home-details-battery-charge.png" alt="Battery Charge details: Victron Energy, BMV-712 Smart" width="260"> |
| <img src="images/apple-home-details-relay-1.png" alt="Relay 1 details: Victron Energy, Cerbo-S GX" width="260"> | <img src="images/apple-home-details-relay-2.png" alt="Relay 2 details: Victron Energy, Cerbo-S GX" width="260"> | |

Solar, Battery, and Total use show the bridge:

| | | |
|---|---|---|
| <img src="images/apple-home-details-solar.png" alt="Solar details: AUTOMATOUS.IO, Matter Bridge for Cerbo GX, firmware 0.1.2" width="260"> | <img src="images/apple-home-details-battery.png" alt="Battery details: AUTOMATOUS.IO, Matter Bridge for Cerbo GX, firmware 0.1.2" width="260"> | <img src="images/apple-home-details-total-use.png" alt="Total use details: AUTOMATOUS.IO, Matter Bridge for Cerbo GX, firmware 0.1.2" width="260"> |

The serial numbers are covered in these pictures.

## Why it looks this way

Matter has device types for solar power and battery storage. On iOS 27 Home shows them as "Not Supported" ([tests in homebridge#4034](https://github.com/homebridge/homebridge/issues/4034)). What does work took fourteen versions to find:

- **Solar and Battery are plain electrical sensors.** Home lists them in the Energy section, with their names and live watts, and without a tile.
- **Total use is an electrical meter.** Home uses it for All Home instead of adding everything up, which would count the same power twice.
- **The board is a bridge.** As a single accessory with several parts, Home showed only the switches in the Energy section. As a bridge, everything is listed by name. Bridged devices are reported to be listed individually only from [iOS 27.3](https://github.com/keremerkan/homebridge-shelly-matter).
- **Battery Charge is a light.** Home has no battery tile. A light's brightness is a percentage on the home screen, and its color shows whether and how the battery is charging. It stays on when not charging, because Home hides the percentage of a light that is off.
- **Solar is positive.** Matter counts produced power as negative, and Home then shows "-135 W". The bridge reports it as positive because that is how people read it. All Home follows Total use either way.

## Related documentation

- [README](../README.md) — project overview and quick start
- [Flashing Guide](FLASHING.md) — flashing over USB-C from the browser
- [Setup Guide](SETUP.md) — telling the bridge which Cerbo to use
- [Commissioning Guide](COMMISSIONING.md) — pairing with Apple Home, and pairing again
- [Updating Guide](UPDATING.md) — updates that keep pairing and setup
- [MQTT & Safety](MQTT.md) — what is read, what is written, and when
- [Hardware Notes](HARDWARE.md) — board, antenna, Thread, power
- [Building from Source](BUILDING.md) — dev container, tests, release images
- [Troubleshooting](TROUBLESHOOTING.md) — common issues and getting logs
- [Roadmap](ROADMAP.md) — known limitations and planned work
- [Contributing](CONTRIBUTING.md) — field reports, commit and release conventions
- [Changelog](../CHANGELOG.md) — release history by version

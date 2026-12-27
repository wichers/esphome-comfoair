# ComfoAir Unleashed

[![ESPHome checks](https://github.com/Juxi98/comfoair-unleashed/actions/workflows/esphome.yml/badge.svg?branch=main)](https://github.com/Juxi98/comfoair-unleashed/actions/workflows/esphome.yml)

**Read and control a Zehnder ComfoAir ventilation unit from Home Assistant.** An ESP32 on the
RS232 port of the unit reads the temperatures, fans, filter, faults and settings, and changes them. The
wall panel may stay connected.

ComfoAir Unleashed is an [ESPHome](https://esphome.io) component for the older units with an
RS232 port. It offers many values and settings, and a recorder that shows in plain words what the
unit says on its serial line.

> [!IMPORTANT]
> **Built on the work of [wichers](https://github.com/wichers):
> [wichers/esphome-comfoair](https://github.com/wichers/esphome-comfoair).**
> The component, its protocol code and the support for the different models come from wichers and
> the contributors there. ComfoAir Unleashed is based on version 1.1.0 of the original and its
> [pull request 112](https://github.com/wichers/esphome-comfoair/pull/112), has been modified since
> December 2026, and adds functions.
>
> **ComfoAir Unleashed is tested on a ComfoAir 160 only.** The other models of this series use
> the same protocol, so most of it should work there as well, but nobody has reported it yet.
> **[Please tell us how it works on yours](#supported-models).**

## Supported models

| Models | Status | Protocol and support |
| --- | --- | --- |
| Zehnder ComfoAir 160 | **Tested** | ComfoAir serial protocol, firmware v1.40, with a ComfoSense 67 connected |
| Zehnder ComfoAir 200, 350, 500, 550 | Should work, not tested | Same protocol. The original was tested on a [350](https://github.com/wichers/esphome-comfoair/blob/v1.1.0/doc/hardware.md) |
| Zehnder ComfoD 300, 350, 450, 550 | Should work, not tested | Same protocol, supported by the original |
| Zehnder WHR 930, WHR 950 | Should work, not tested | Same protocol, supported by the original. Old boards that send shorter answers are not supported |
| Zehnder ComfoAir G90-300 | Not compatible | RS485/ComfoControl Avignon protocol; see [gunzebe/zehnder-comfoair-ha](https://github.com/gunzebe/zehnder-comfoair-ha) for a Home Assistant/MQTT alternative with an RS485 mode |
| Zehnder ComfoAir E300, E400 | Not compatible | Modbus RTU/TCP; use [remmob/comfoair](https://github.com/remmob/comfoair) for Home Assistant support |
| Zehnder ComfoAir Q350, Q450, Q600 | Not compatible | CAN; not supported by this component |

The G90-300 can have a D-SUB socket that carries RS485 instead of RS232. A MAX3232 does not
work there. Some WHR 950 and ComfoAir 350 Luxe have an RS485 connection beside RS232. That one does not work
here either; use RS232.

**Wall panels.** A ComfoSense or CC-Ease can stay connected to the unit. This was tested with a
ComfoSense 67. The panel can also be connected [through the ESP](doc/recording.md#hear-the-wall-panel)
(`proxy_uart`); that was not tested here.

**Do you have another model?** Then your report is worth a lot, also if everything works. Install the YAML
[below](#2-software), which changes no setting by itself, press **Read all data** and paste the result into
[this form](https://github.com/Juxi98/comfoair-unleashed/issues/new?template=unit.yml). Your model then goes into the
table.

## What is new compared with the original

| Function | Original 1.2.1 | ComfoAir Unleashed |
| --- | :---: | :---: |
| Temperatures, fans, bypass, filter, faults, operating hours | yes | yes |
| Climate entity for the level and the comfort temperature | yes | yes |
| Set the fan speed of each level | 15 to 95 % | 15 to 100 %, and 0 % for Absent |
| Set time delays, filter interval, frost protection level and installer options | only the unit size | yes |
| Fault history, software versions, self-test, reset of all settings | versions, only in the log | yes |
| Heat recovery efficiency in % | | yes |
| Boost ventilation, like the party timer of the wall panel | | yes |
| Run only the supply fan or only the exhaust fan | | yes |
| Switch both fans off with the climate entity | | yes |
| Start the commissioning (INIT), lock the wall panel | | yes |
| Accessories such as analog inputs and post-heating. **Not tested** | some values | values and settings |
| Send in the pauses of a ComfoSense, check a new level and new fan speeds, and send them again if they got lost | only reads them back | yes |
| Wall panel connected through the ESP (`proxy_uart`) | yes | yes, not tested here |
| Record and explain the messages on the serial line | | yes |
| [Description of every known message](doc/protocol.md) | most of them, in the program code | yes |

The [list of all options](doc/entities.md) says for each one whether it comes from the original or is new, and
whether it was tested.

**What it cannot do:** the weekly programs, the clock and switching a cooker hood stay in the panel. Home
Assistant can take over the weekly program with a schedule.

### What is tested

| Group | Functions |
| --- | --- |
| **Works on the tested unit** | temperatures, fans, level, fan speeds, boost, single fans, Off, comfort temperature, filter interval, frost protection level, unit size, bypass installed, faults, operating hours, versions, self-test, INIT, panel lock, recorder |
| **Included, not tried yet** | reset of the filter hours, of the faults and of all settings; weeks until the filter warning; some values of the display; most keys of a CC-Ease; `key_status`, `proxy_uart`, `tap_uart` |
| **Does not work there** | changing the left or right type, the RS232 mode "PC only": the unit ignores both |
| **Included, cannot be tested there** | 134 of the 245 options, for parts the tested unit does not have: preheater, post-heater, ground heat exchanger, enthalpy exchanger, analog inputs, radio, kitchen hood, cooling unit |

The project is young, its first version is from December 2026. The [release notes](RELEASE_NOTES.md#tested) say what
was tried with which version.

## How it works

The ESP asks the unit one question every 2 seconds, so a round through all values takes about half a minute. When
you change something, it sends the command, reads the setting back and then shows what the unit reports. After a new
level rpm and % of the fans follow within a few seconds. Everything stays in your own network, and the unit keeps
working by itself if the ESP is off.

## Installation

### 1. Hardware

You need an ESP32 board (an ESP32-S3 or ESP8266 works as well), a small RS232 adapter board with a MAX3232 chip
and pins for 3.3 V, GND, RX and TX (not a MAX485, and not a USB cable with an RS232 plug), and power for the ESP: a
USB power supply, or a step-down converter that makes 5 V from a 12 V terminal of the unit.

![Wiring: the RS232 output of the ComfoAir goes through the adapter to GPIO16 of the ESP32, GPIO17 goes through the adapter to the RS232 input, all grounds are connected, and a step-down converter makes 5 V for the ESP32 from the 12 V of the unit](doc/wiring.svg)

Units have up to three places for RS232. Use one that is free:

| | 9-pin socket (PC) | Terminals of the panel (KFB) | RJ45 socket |
| --- | :---: | :---: | :---: |
| RS232 out of the unit | 2 | 2 (TX) | 3 |
| RS232 into the unit | 3 | 1 (RX) | 2 |
| GND | 5 | GND | 8 |
| 12 V | | 12V | 1 |

- In the wiring diagram of the ComfoAir 160 the RJ45 socket is taken by the cable between the two boards of the
  unit. Leave it there. On other units leave pins 4 to 7 of the RJ45 socket open, they lead straight to the
  processor.
- Not every unit has the 9-pin socket, and on some it does not answer. The terminals work beside a wall panel, too.
- If no values arrive, two wires are often swapped: see [questions and answers](doc/questions.md#no-values-arrive-what-now).
- **Power from the unit:** the manual shows 12 V at several terminals, but
  [up to 38 V](doc/protocol.md#line-and-frames) were measured on other units. Measure first, and set the converter
  to 5 V before you connect the ESP. Do not use it and USB at the same time. If the unit reports the fault A5
  afterwards, use a USB power supply.

> [!CAUTION]
> There is mains voltage inside the unit. Pull the plug before you open it. Never connect the RS232 wires or the
> 12 V directly to the ESP, they can destroy it.

### 2. Software

Create a device in the ESPHome Device Builder, open its YAML with **Edit** and add this at the end:

```yaml
substitutions:
  comfoair_rx: GPIO16
  comfoair_tx: GPIO17

packages:
  level:
    url: https://github.com/Juxi98/comfoair-unleashed
    ref: main
    files: [examples/easy.yaml]
```

These lines load the level **easy**. If your YAML already has `substitutions:` or `packages:`, write the lines below it
there, because each may be in the file only once.

Enter the pins you use. An ESP32-C3 or C6 needs others than GPIO16 and GPIO17, for example GPIO6 and GPIO7, and an
ESP32-WROVER for example GPIO25 and GPIO26. On an ESP8266 use `RX` and `TX`, and write `baud_rate: 0` under `logger:`.
This way needs ESPHome 2026.9.0 or newer. [Another way](doc/questions.md#can-i-have-every-line-in-my-own-file) keeps
every line in your own file.

Press **Install**, the first time over USB. About 15 seconds after the start the log shows the firmware of the
unit, for example `Firmware CA350`. The temperatures need about a minute. Home Assistant finds the device by itself;
add it under **Settings > Devices & services**. If "Connection to the unit" shows Connected, it works. If not, see
[questions and answers](doc/questions.md#no-values-arrive-what-now).

For each part, such as a preheater, there are two lines: "installed", and what it does now, such as "is heating". Both
are only displays, and they show Off (the bypass: Closed) for a part your unit does not have.

> [!WARNING]
> **Do you have a stove or open fireplace that takes its air from the room?** Then leave "Fans" (`balance_select`, from
> the level advanced on) disabled, do not add `climate_fan_presets`, and never set only `supply_air_level_absent` to
> 0 %: running only the exhaust fan can draw smoke into the room. In frost the unit can also stop the supply
> fan by itself. This project is not a safety device. Ask a professional which one your stove
> needs, and read [boost ventilation and single fans](doc/controls.md#boost-ventilation-and-single-fans).

### 3. Choose a level

Each level contains everything of the one before. Write its name into the line `files:`, for example
`examples/advanced.yaml`, and install again.

| Level | For whom | What it adds | Can something be changed by accident? |
| --- | --- | --- | --- |
| [easy](examples/easy.yaml) | everybody who starts | temperatures, fans, filter, faults, which parts are installed and active | no, only the level and the comfort temperature |
| [advanced](examples/advanced.yaml) | users of the wall panel | boost, single fans, delays, INIT, self-test, reset of the filter hours and faults | hardly: all controls except the boost and the two resets are disabled at first |
| [installer](examples/installer.yaml) | installers | what the panel hides behind a code: fan speeds, installed parts, frost protection, analog inputs, last faults, reset of all settings | only what you enable, but that can switch off parts of the unit |
| [developer](examples/developer.yaml) | people who want to find out more | [recorder](#the-recorder), keys, panel lock, values nobody understands yet | the same. Keys can change settings, too |

**Your installer has adjusted the unit to your home, above all the fan speeds. Write down the old values before you
change one.** Settings are disabled in Home Assistant until you enable them at the device there. An ESP8266 has little
memory, so use an ESP32 for installer and developer.

Without Home Assistant, use [`mqtt:`](https://esphome.io/components/mqtt/) in place of `api:`, or add a web page with
[`web_server:`](https://esphome.io/components/web_server/). This was not tried here. If you keep `api:` without Home
Assistant, write `reboot_timeout: 0s` below it: otherwise ESPHome restarts the ESP every 15 minutes.

## Choose your values

There are **245**, see [the list](doc/entities.md). You can add single ones to a level, or change what it brings. Write
`comfoair:` once at the end of your YAML, and below it for example:

```yaml
comfoair:
  filter_hours: # one more value
    name: Filter hours
  outside_air_temperature: # another name
    name: Garden
  read_all_data: !remove # leave it out
```

The list by group: [temperatures](doc/entities.md#temperatures), [fans and level](doc/entities.md#fans-and-level),
[filter, faults, connection](doc/entities.md#filter-faults-and-connection),
[bypass and frost protection](doc/entities.md#bypass-and-frost-protection),
[preheater](doc/entities.md#preheater), [operating hours](doc/entities.md#operating-hours),
[about the unit](doc/entities.md#about-the-unit), [fan speeds](doc/entities.md#settings-fan-speeds),
[times and comfort temperature](doc/entities.md#settings-times-and-comfort-temperature),
[installer settings](doc/entities.md#settings-for-installers), [keys](doc/entities.md#keys-and-operation),
[accessories](doc/accessories.md).

## Control the unit

One entity is always there: the **climate entity**. In Home Assistant it looks like a thermostat. With it
you choose the level and the comfort temperature.

- The fan mode **Quiet** is the level **Absent** of the panel. The fans can still run slowly there.
- **Auto** hands the choice to sensors that are connected to the unit. Without sensors the tested unit
  goes to Absent. It is not the AUTO key of a ComfoSense.
- The temperature shown is that of the supply air.

These lines below `comfoair:` change it:

```yaml
comfoair:
  climate_temperature_source: return_air # show the air that comes from the rooms
  climate_absent_fan_mode: "Absent" # another name for Quiet
  climate_off_mode: true # a mode Off that stops both fans
  climate_auto_fan_mode: false # leave out Auto
```

In automations use `ventilation_level`, the level as a number: Auto = -1, Absent = 0, Low = 1,
Medium = 2, High = 3. Only the level developer brings it, otherwise [add it](#choose-your-values). If the serial
connection fails, the filter and the fault keep their last value, so check first that `connected` is on.

Boost ventilation, single fans, Off, keys, panel lock and installer settings are explained in
[controls](doc/controls.md). Which menu of the wall panel is which option here is listed in
[ComfoSense panel in Home Assistant](doc/comfosense.md).

## The recorder

The recorder shows the messages on the serial line and says what they mean. Use it to see what your unit
supports, to look for unknown messages, or to help with a problem. Every level has the first option, developer has all.
How to use it: [recording](doc/recording.md).

| Option | What it does |
| --- | --- |
| `read_all_data` | button: asks the unit once for everything it is known to report. The questions change nothing |
| `frame_log` | select: writes every message into the log, or only those that changed |
| `frame_catalogue` | button: lists every kind of message seen since the start |

> [!NOTE]
> Before you post a recording, remove the lines of the messages `3E`, `40` and `E6`: they contain the
> address of your radio network.

## Update and switch

The log of the ESP names the version that runs on it, for example `Component version: 1.0.0 (ComfoAir Unleashed)`.
The option `component_version` shows it in Home Assistant. On `main`, changes made since the last version show the
same number.

- **Update:** press **Install** again. With `ref: main` ESPHome takes the newest version. It looks for
  one once a day at most; `refresh: 0s` below `url:` makes it look every time. To stay on one state, use
  the tag of a [published version](https://github.com/Juxi98/comfoair-unleashed/releases) or a commit as `ref`,
  together with `refresh: never`.
- **You use the original already?** Change `url` and `ref` below `external_components:` to the ones above, delete the
  line `refresh: never` and the block `project:` if you have them, and install. The names of the options stay the
  same, so your entities stay as they are.
  [What is different then, and how to load a level](doc/questions.md#i-use-the-original-what-changes)

What changed is in the [changelog](CHANGELOG.md).

[wichers/lovelace-comfoair](https://github.com/wichers/lovelace-comfoair) shows the unit as a picture, and
[mweimerskirch/lovelace-hacomfoairmqtt](https://github.com/mweimerskirch/lovelace-hacomfoairmqtt) lets you
choose the entities yourself. Neither is part of this project.

## ESPHome versions and tests

The automated tests run with ESPHome 2026.8.1, 2026.10.0, 2026.11.0 and 2026.12.2 and build firmware
for ESP32-S3 and ESP32 with ESP-IDF, ESP32 with Arduino, and ESP8266. The tested unit runs with
2026.12.2. Other versions may work as well.

The serial port must be a UART of its own at 9600 baud, 8 data bits, no parity, 1 stop bit; ESPHome checks
this before it compiles. The [tests](tests/README.md) run the real component against a simulated unit.

## Documentation

| Page | Content |
| --- | --- |
| [Questions and answers](doc/questions.md) | no values, names, temperatures, own YAML, switching from the original |
| [All values and settings](doc/entities.md) | every option with a short explanation, and whether it was tested |
| [Controls](doc/controls.md) | climate entity, boost ventilation, single fans, keys, panel lock, installer settings, communication status |
| [ComfoSense panel in Home Assistant](doc/comfosense.md) | the menus and parameters of the panel, fault codes, maintenance, unit size, heat recovery |
| [Accessories](doc/accessories.md) | analog inputs, radio input, ground heat exchanger, post-heating, kitchen hood, enthalpy exchanger. Not tested on a unit that has them |
| [Recording](doc/recording.md) | the recorder in detail |
| [Protocol](doc/protocol.md) | every known message, with sources |
| [Open points](doc/open-points.md) | what the unit may still be able to do |
| [Contributing](CONTRIBUTING.md), [tests](tests/README.md) | for developers |

**Something does not work?** Please [write an issue here](https://github.com/Juxi98/comfoair-unleashed/issues/new/choose),
not to wichers. Remove passwords and keys from what you post.

## Credits

**The original component is by [wichers](https://github.com/wichers) and
[its contributors](https://github.com/wichers/esphome-comfoair/graphs/contributors). Without
[wichers/esphome-comfoair](https://github.com/wichers/esphome-comfoair) there would be no ComfoAir
Unleashed.** If it helps you, please [buy wichers a coffee](https://www.buymeacoffee.com/wichers).

The parts of the original that are still in use, above all the message table, receiving, sending and the wall panel
behind the ESP, were mainly written by Sven Arends, bruvv, Sławek Piotrowski, parsley, Georges Toth and wichers. Every
change of the original up to version 1.1.0 and pull request 112 is in the history of this repository, under the name
of its author.

The sources of the protocol description are named [there](doc/protocol.md#sources). Thanks to everybody
who published captures and descriptions.

Copyright (C) 2019-2026 wichers and the contributors of esphome-comfoair, changes since December 2026
copyright (C) 2026 Juxi98. ComfoAir Unleashed is a modified version under the same license as the original:
[GPL-3.0](LICENSE). It comes without any warranty and without liability, as far as the law allows, see
sections 15 and 16 of the license.

This project is not connected with Zehnder. ComfoAir and ComfoSense are names of Zehnder products.

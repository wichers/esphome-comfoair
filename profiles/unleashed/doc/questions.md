# Questions and answers

## No values arrive. What now?

Check in this order:

1. Swap the two data wires between the adapter and the ESP. The names on the adapters differ, so this is
   easy to get wrong. Still nothing? Swap them back, and swap the two RS232 wires between the unit and the
   adapter. An adapter with a 9-pin plug may need this.
2. Is the ground of the unit, of the adapter and of the ESP connected?
3. Are the pins in the YAML the ones you used? On an ESP8266, is `baud_rate: 0` written under `logger:`?
4. Does the adapter have a MAX3232 chip and is it connected to 3.3 V?
5. Try another [connection of the unit](../REFERENCE.md#1-hardware). In a cable of the type T568B, pin 1 of the RJ45
   socket is white-orange, 2 orange, 3 white-green and 8 brown. With T568A the colours are different.
6. Is your unit in the list of [supported models](../REFERENCE.md#supported-models)? Units with RS485, Modbus or CAN
   do not answer.

If the unit has reported the fault A5 since you connected the ESP, do not power the adapter or the ESP from
the unit. Some units [did not like that](protocol.md#line-and-frames).

## Why do I not see the settings in Home Assistant?

The level easy has none. In the [other levels](../REFERENCE.md#3-choose-a-level) most of them are disabled at first:
open the device in Home Assistant, choose the entity there and enable it.

## Can I have every line in my own file?

Yes. Write this in place of the lines of the README, and below `comfoair:` the options you want. You can copy them from
the files in [examples](../examples). This also works with ESPHome versions before 2026.9.0.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/wichers/esphome-comfoair
      ref: YOUR_REVIEWED_COMMIT
      path: profiles/unleashed/components
    components: [comfoair]

uart:
  - id: uart_bus
    rx_pin: GPIO16
    tx_pin: GPIO17
    baud_rate: 9600

comfoair:
  name: Ventilation
  uart_id: uart_bus
  connected:
    name: Connection to the unit
```

To change to a level later, delete the blocks `external_components:` and `uart:` first. If `external_components:`
stays, ESPHome keeps using the component from there and does not tell you. Your block `comfoair:` can stay.

## Why does ESPHome not find the component?

If it says `Could not find __init__.py file for component comfoair`, a folder with the name `components` lies beside
the folder of your YAML files, and ESPHome looks there first. Give it another name, or
[write every line into your own file](#can-i-have-every-line-in-my-own-file).

## Can I switch the fans off?

Yes. Add `climate_off_mode: true` below `comfoair:`. The climate entity then has a mode Off that stops both fans.
Do not leave the unit off for long: the user manual warns of damp and mould. Read
[how it works](controls.md#off) first.

## Is there a card for the dashboard?

[wichers/lovelace-comfoair](https://github.com/wichers/lovelace-comfoair) shows the unit as a picture, and
[mweimerskirch/lovelace-hacomfoairmqtt](https://github.com/mweimerskirch/lovelace-hacomfoairmqtt) lets you
choose the entities yourself. Neither is part of this project.

## Why can I not choose a lower level?

If a 3-position switch is wired to the unit, Home Assistant can only choose levels at or above the position of the
switch, so leave it at 1. Two owners reported this:
[one](https://community.home-assistant.io/t/173243/639), [two](https://github.com/devsnek/hass-comfoair/issues/11).

## Why does the temperature change only once a minute?

The unit sends temperatures in steps of 0.5 °C, so they would jump back and forth. The ESP therefore sends the mean of
one minute. `filters:` of your own replace it; for every single reading, add `filters: []` to the sensor. After a
restart of the ESP it takes a minute until the first value arrives.

## Why is the heat recovery unknown?

It is not calculated while the bypass is open, while the unit reports frost protection, while a fan stands
still, and while inside and outside differ by less than 5 °C. The result would be wrong then. See
[heat recovery efficiency](comfosense.md#heat-recovery-efficiency).

## How do I notice a loose cable?

The ESP stays online in Home Assistant even if the cable to the unit is loose. Look at "Connection to the unit"
(`connected`). It goes off when the unit has not answered for 90 seconds. The temperatures become unknown then, but the
filter and the fault keep their last value. Let automations check `connected` first.

## Does the weekly program of the wall panel still work?

Yes, the panel goes on as before. At its next switching time it overrides the level that Home Assistant has set.
If you want Home Assistant to take over, delete the program in the panel, see
[AUTO, manual and temporary manual](comfosense.md#auto-manual-and-temporary-manual).

## Can I use it without Home Assistant?

Use [`mqtt:`](https://esphome.io/components/mqtt/) in place of `api:`, or add a web page with
[`web_server:`](https://esphome.io/components/web_server/). This was not tried here. If you keep `api:` without Home
Assistant, write `reboot_timeout: 0s` below it: otherwise ESPHome restarts the ESP every 15 minutes.

## I use the original. What changes?

The names of the options are the same, and every option of version 1.2.1 of the original exists here as well. This is
different:

- The climate entity shows the supply air instead of the return air. To get the return air back, add
  `climate_temperature_source: return_air`.
- The four air temperatures are sent once a minute, as a mean. To get every reading, add `filters: []`.
- `frost_protection_level` shows another text than the original up to version 1.2.1, for example
  `NominalProtection` where that shows `Economy`, and `filter_status` shows `H2O` where that shows `Unknown`.
  Change automations that compare them.
- Each fan level must be faster than the one below it. If you wrote a `min_value` for a fan speed yourself, it must be
  at least 16 for Low, 17 for Medium and 18 for High.
- If you come from version 1.0.0 of the original: the lowest fan mode is called Quiet now, not Off.

To load a [level](../REFERENCE.md#3-choose-a-level), delete your block `external_components:` and the UART of the unit (one
for the wall panel stays), and add the lines of the README with your pins. Keep your block `comfoair:`. Its names win,
so your entities and their history stay. Without it every entity gets a new name.

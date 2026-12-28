# Accessories

A ComfoAir can have more than fans and a bypass: sensors at its analog inputs, a ground heat
exchanger, a post-heater, a cooling unit. All values and settings the unit offers for them can be
used here; most are new in ComfoAir Unleashed.

> [!IMPORTANT]
> **Nobody has tried ComfoAir Unleashed on a real accessory yet.** The new options were built from the Zehnder
> manuals and the descriptions of the messages. The tested ComfoAir 160 has none of these
> parts. All that could be tested there is that it answers when the ESP asks for their values. If you have one of them, please
> [tell us what works](https://github.com/wichers/esphome-comfoair/issues/new?template=unit.yml).

You only need this page if your unit has such a part. Of the [levels](../REFERENCE.md#3-choose-a-level), easy shows
which parts are installed and active, installer has the settings and most readings, developer the rest except
`rf_address` and `rf_device_id`. The [preheater](entities.md#preheater) and the
[cooling unit](entities.md#accessories-ground-heat-exchanger-heating-cooling) have no section here; these links lead to
their options.

## Good to know before you change something

- The unit keeps the settings after a power cut.
- Write down the old value first. Then you can go back.
- The unit does not check the values itself, as far as is known. So the ESP refuses values outside the limits
  in the tables below.
- About 2 seconds after a change the ESP asks the unit whether it has taken the value, and then shows
  what the unit says.
- All settings are disabled in Home Assistant until you enable them there.
- Do not change settings for parts your unit does not have.
- **On a ComfoAir 160 do not change** `ewt_low_temperature`, `ewt_high_temperature`, `ewt_speed_up`,
  `kitchen_hood_speed_up` and `postheating_target_temperature`. The ESP sends these five together, and that unit
  reports one byte more than described, so it may expect them in another order.

## Analog inputs

A sensor or a control with an output of 0 to 10 V can ask the unit for more air, for example a CO2
or a humidity sensor. A ComfoAir 160 has two inputs, A1 and A2, on its connector board. A
ComfoAir 180 has none. Larger units can have four.

The connector board also carries mains voltage. Leave the wiring to a professional.

```yaml
comfoair:
  analog_input_1_enabled:
    name: Analog input 1
  analog_input_1:
    name: Analog input 1 value
```

For the other inputs write 2, 3 or 4 instead of 1.

| Option | What it does | Values | Menu |
| --- | --- | --- | --- |
| `analog_input_1_enabled` | switches the input on | on, off (factory setting) | P810, P820 |
| `analog_input_1_mode` | Control or Regulate | Control (factory setting), Regulate | P811, P821 |
| `analog_input_1_setpoint` | the wanted value, for Regulate | 0 to 100 % (factory setting 50) | P812, P822 |
| `analog_input_1_minimum` | lower limit | 0 to 99 % (factory setting 0) | P813, P823 |
| `analog_input_1_maximum` | upper limit | 0 to 100 % (factory setting 100) | P814, P824 |
| `analog_input_1_direction` | Positive or Negative | Positive (factory setting), Negative | P815, P825 |
| `analog_input_1` | value now | 0 to 100 % | P816, P826 |
| `analog_input_1_voltage` | voltage now | 0 to 10 V | |
| `analog_input_1_supply_demand`, `analog_input_1_exhaust_demand` | how much supply and exhaust air the input asks for | % | |
| `priority_select` | **Analog inputs**: the highest demand counts, including the inputs. **Weekly program**: the inputs are ignored | | P58 |

What the manuals do **not** say:

- What exactly the difference between Control and Regulate is. Probably Control turns the signal
  directly into a fan speed, and Regulate changes the fans until the signal reaches the setpoint.
- Which direction Positive is. Probably more signal means more air.
- Whether the limits apply to the signal or to the fan speed.

The ESP cannot set the value of an input. If you want Home Assistant to decide about the air, just
change the fan level.

## Radio input

A radio sensor, for example for CO2, has the same settings as an analog input. The options are
`rf_input_enabled`, `rf_input_mode`, `rf_input_direction`, `rf_input_minimum`,
`rf_input_maximum` and `rf_input_setpoint` (P850 to P855). Where the unit sends the value of the
sensor (P856) is not known.

`rf_module_present` shows whether the unit reports a radio module, and `rf_learning_mode` whether
it is waiting for a new remote control. `rf_address` and `rf_device_id` identify the radio network
of your house: do not post them in public. The tested unit reports no module, although its ComfoSense
panel has a radio.

## Ground heat exchanger (EWT)

Air from a pipe in the ground is warmer than outside in winter and cooler in summer. The unit uses it below and
above a certain outside temperature.

| Option | What it does | Values | Menu |
| --- | --- | --- | --- |
| `ewt_select` | says whether there is one | Absent, Regulated, Unregulated, Unregulated (ComfoAir 180) | P60 |
| `ewt_low_temperature` | use it when it is colder outside | 0 to 15 °C | P62 |
| `ewt_high_temperature` | use it when it is warmer outside | 10 to 25 °C | P63 |
| `ewt_speed_up` | more supply air while it is used | 0 to 99 % | P61 |
| `ewt_temperature` | temperature behind it | °C | P49 |
| `p92_active` | it is used now | | P92 |

The limits are those of the ComfoAir 350, from [a page of Zehnder](protocol.md#sources). It calls 1 (Regulated) ComfoFond-L
and 2 (Unregulated) ComfoFond-CF.

The sources do not agree about "Unregulated": some say 2, others and the manuals of the
ComfoAir 180 say 3. So `ewt_select` has both: **Unregulated** writes 2, **Unregulated (ComfoAir
180)** writes 3. Look at what your unit shows before you change it, and stay with that one.

## Post-heating

| Option | What it does | Values | Menu |
| --- | --- | --- | --- |
| `postheating_installed` | says whether there is one | on, off | P55 |
| `postheating_pwm_mode` | it is controlled by a PWM signal | on, off | P55 |
| `postheating_speed_up` | more air while it heats | on, off | |
| `postheating_target_temperature` | wanted temperature | 5 to 40 °C | P64 |
| `postheating_power`, `postheating_power_i` | power now, and a value of its control | no unit known | |
| `reheating_temperature` | temperature behind it | °C | P40 |
| `p93_active` | it heats now | | P93 |

## Kitchen hood

| Option | What it does | Values | Menu |
| --- | --- | --- | --- |
| `kitchen_hood_installed` | says whether there is one | on, off | P53 |
| `kitchen_hood_speed_up` | more air while the hood runs | 0 to 99 % | P29 |
| `extractor_hood_switch_off_delay` | how long the fans keep running after the hood | 0 to 180 min | P20 |
| `kitchen_hood_switch_input`, `kitchen_hood_temperature`, `p96_active` | its switch, its temperature, it runs now | | |

For P29 the page of Zehnder about the ComfoAir 350 names 1 to 99 %, and 10 % as the factory setting.

## Enthalpy exchanger

It also gives back moisture. `enthalpy_select` (P59) says whether there is one, and whether it has a sensor. Do not
choose "Present without sensor" if it has one: that switches off the protection against too much humidity. With a
sensor you can see `enthalpy_temperature`, `enthalpy_humidity`, `enthalpy_coefficient` (up to 70 %) and
`enthalpy_timer`. What the last two mean exactly is not described anywhere.

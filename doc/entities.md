# All values and settings

The four [levels](../README.md#3-choose-a-level) bring most of these options. You can add any other: write
`comfoair:` at the end of your YAML file, and the option below it, with two spaces at the start and a name:

```yaml
comfoair:
  filter_hours:
    name: Filter hours
```

The line `comfoair:` may be in your file only once, and each option only once. Otherwise ESPHome
shows an error. If the level has the option already, what you write wins. Then press **Install** again.

There are 245 options
for values and settings: 93 come from [the original by wichers](https://github.com/wichers/esphome-comfoair),
152 are new. There are also [nine options](#options-without-a-value-of-their-own) that change how the rest works.

The climate entity is always there. With it you choose the fan level and the comfort temperature. What you
can adjust on it: [controls](controls.md).

**Most settings are disabled in Home Assistant at first**, for example `supply_air_level_low` and
`comfort_temperature_number`. Open the device there, choose the entity and enable it. If you want a
setting to be enabled at once, add `disabled_by_default: false` to it. Measured values, the climate entity,
`boost_ventilation` and `balance_select` are enabled. The levels disable `balance_select`, too.

## The words used here

| Word | Meaning |
| --- | --- |
| Outside air (T1) | comes from outside into the unit |
| Supply air (T2) | goes from the unit into the rooms |
| Return air (T3) | comes from the rooms back to the unit |
| Exhaust air (T4) | leaves the house |
| Heat exchanger | passes the heat of the return air on to the supply air |
| Bypass | a flap that leads the air past the heat exchanger, for example on cool summer nights |
| Comfort temperature | the room temperature you want. The unit does not heat with it, it decides with it when to open the bypass |
| Frost protection | keeps ice out of the heat exchanger. Without a preheater the unit slows down the supply fan for this |
| Absent, Low, Medium, High | the four levels of the unit: A, 1, 2 and 3 at the panel |
| Boost ventilation | both fans at High for a set time, then back |

## What does "Tested" mean?

All tests were made on one unit: a ComfoAir 160 without accessories, with a ComfoSense 67 wall panel,
in winter. Not everything could be tested there, see the [release notes](../RELEASE_NOTES.md#tested).

| In the list | Meaning |
| --- | --- |
| **yes** | was used on this unit and works |
| yes, only ... so far | the value arrives, but it has never been different on this unit yet |
| not yet | could be tested on this unit, but nobody has done it yet |
| no such part | this unit does not have the part, or nothing is connected. So it cannot be tested here |

You have a unit with one of these parts? Please
[tell us what works](https://github.com/Juxi98/comfoair-unleashed/issues/new?template=unit.yml).

What the unit may be able to do beyond this list: [open points](open-points.md).

## Temperatures

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `outside_air_temperature` | outside air, before the unit (T1), °C | original | **yes** |
| `supply_air_temperature` | supply air: goes into the rooms (T2), °C | original | **yes** |
| `return_air_temperature` | return air: comes from the rooms (T3), °C | original | **yes** |
| `exhaust_air_temperature` | exhaust air: leaves the house (T4), °C | original | **yes** |
| `heat_recovery_efficiency` | how much heat the unit gets back, %. [Calculated](comfosense.md#heat-recovery-efficiency) from the temperatures | **new** | **yes** |
| `supply_air_efficiency` | the same, measured on the supply side, % | **new** | **yes** |
| `ewt_temperature` | behind a ground heat exchanger, °C | original | no such part |
| `reheating_temperature` | behind a post-heater, °C | original | no such part |
| `kitchen_hood_temperature` | kitchen hood, °C | original | no such part |
| `enthalpy_temperature` | sensor of an enthalpy exchanger, °C | original | no such part |

The two values in % can change every few seconds if you have a wall panel. This
[example](comfosense.md#heat-recovery-efficiency) smooths them with `filters`.

## Fans and level

You choose the fan level itself with the climate entity. There the level Absent has the name **Quiet**.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `ventilation_level` | level now: -1 Auto, 0 Absent, 1 Low, 2 Medium, 3 High | original | **yes** |
| `intake_fan_speed`, `exhaust_fan_speed` | speed of the supply fan and of the exhaust fan, % | original | **yes** |
| `intake_fan_speed_rpm`, `exhaust_fan_speed_rpm` | the same in turns per minute | original | **yes** |
| `supply_air_level`, `return_air_level` | speed the unit wants for the supply fan and for the exhaust fan, % | original | **yes** |
| `supply_fan_active` | the supply fan runs | original | **yes** |
| `boost_ventilation` | switch: both fans at High for a set time. [How it works](controls.md#boost-ventilation-and-single-fans) | **new** | **yes**. It also ended a boost started with the party timer of a ComfoSense |
| `boost_ventilation_active` | a boost runs, also one started at the panel | **new** | **yes**, both kinds |
| `running_level` | level that really runs, also during a boost: 0 Absent, 1 Low, 2 Medium, 3 High. Taken from the display | **new** | **yes**, 0 and 1 so far |
| `balance_select` | both fans, supply only or exhaust only. **Read the [warning](controls.md#boost-ventilation-and-single-fans) first** | **new** | **yes** |

## Filter, faults and connection

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `filter_status` | filter as text: Ok, Full or H2O. Nobody knows what H2O means exactly | original | **yes**, only Ok so far |
| `filter_status_full` | the filter is full | original | **yes**, only off so far |
| `filter_hours` | hours the filter has been in use | original | **yes** |
| `filter_weeks_remaining` | weeks until the filter warning, calculated from the hours and the interval | **new** | not yet |
| `filter_reset` | button: set the filter hours to 0 after you have changed the filter | original | not yet |
| `error_status` | fault now as text, "None" if there is none. [What the codes mean](comfosense.md#fault-codes) | original | **yes**, only None so far |
| `error_active` | there is a fault now | **new** | **yes**, only off so far |
| `last_error`, `second_last_error`, `third_last_error` | the last three faults | **new** | **yes**. The second and third: only None so far |
| `error_reset` | button: reset the faults | original | only sent so far, there was no fault to reset |
| `connected` | the unit answers | original | **yes** |
| `response_age` | seconds since the last answer. Sends a value every second, so [slow it down](controls.md#communication-status) | original | **yes** |

## Bypass and frost protection

The bypass is a flap that leads the air past the heat exchanger, for example on cool summer nights.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `bypass_valve` | position of the bypass, % | original | **yes**, only closed so far |
| `bypass_valve_open` | the bypass is open | original | **yes**, only closed so far |
| `bypass_step` | position of the bypass from a second message: 0 closed, 100 open | original | **yes**, only 0 and 1 so far |
| `bypass_factor`, `bypass_correction` | values of the bypass control. Their meaning is not known | original | **yes**, only 0 so far |
| `motor_current_bypass` | current of the motor of the bypass: only a number, not in ampere | original | **yes** |
| `summer_mode` | the unit is in summer mode | original | **yes**, only off so far |
| `frost_protection_active` | frost protection runs, if the unit reports it | original | the value arrives. Not known yet: does it go on in frost? See [open points](open-points.md#questions-and-how-to-settle-them) |
| `frost_symbol_active` | the snowflake is on in the display of a CC-Ease. Whether the unit sends it without a CC-Ease is not known | **new** | **yes**, only off so far |
| `frost_protection_level` | frost protection level as text: `GuaranteedProtection`, `HighProtection`, `NominalProtection` or `Economy` | original | **yes** |
| `frost_protection_minutes` | minutes with frost. Stays 0 on a ComfoAir 160 | original | **yes**, only 0 so far |

## Preheater

A heater in front of the unit that keeps it free of ice.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `preheating_active` | the preheater heats now | original | **yes**, only off so far. The tested unit has no preheater |
| `preheating_state`, `preheating_valve` | its valve is open, as on/off and as text | original | **yes**, only closed so far. The tested unit has no preheater |
| `motor_current_preheating` | current of the motor of its valve: only a number, not in ampere | original | **yes**. The tested unit has no preheater, but the number changed in a self-test: it also has a second flap |
| `preheating_history` | a temperature for each of the last eight times it ran, the oldest first | **new** | no such part |

## Operating hours

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `level0_hours`, `level1_hours`, `level2_hours`, `level3_hours` | hours the unit ran at Absent, Low, Medium and High | original | **yes** |
| `bypass_open_hours` | hours the bypass was open | original | **yes**, only 0 so far |
| `preheating_hours` | hours the preheater ran | original | **yes**, only 0 so far. The tested unit has no preheater |
| `frost_protection_hours` | hours the unit counts as frost protection. On the tested unit these were the hours with outside air below about 0 °C, and [the fans mostly ran as usual](protocol.md#frost-protection) | original | **yes** |

## About the unit

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `type`, `size` | left or right version of the unit; size: Large or Small | original | **yes** |
| `firmware_version`, `bootloader_version`, `connector_board_version` | software versions | **new** | **yes** |
| `component_version` | version of ComfoAir Unleashed on the ESP | original | **yes** |
| `cc_ease_version` | software version of a CC-Ease, a simpler wall panel of Zehnder | **new** | no such part |
| `cc_luxe_version` | software version of a CC-Luxe panel | **new** | no such part |
| `bypass_present` | the unit has a bypass | original | **yes** |
| `options_present` | the unit has a fireplace, a kitchen hood or a post-heater | original | no such part |
| `preheating_present`, `enthalpy_present`, `ewt_present`, `fireplace_present`, `kitchen_hood_present`, `postheating_present`, `postheating_pwm_mode_present` | the unit has this part | original | no such part |
| `init_mode_active` | the commissioning (INIT) runs | **new** | **yes** |
| `outside_air_sensor_present`, `supply_air_sensor_present`, `return_air_sensor_present`, `exhaust_air_sensor_present` | the unit has this temperature sensor | **new** | **yes** |
| `ewt_sensor_present`, `reheating_sensor_present`, `kitchen_hood_sensor_present` | the same for the sensors of accessories | **new** | no such part |
| `postheating_speed_up_present` | the unit gives more air while the post-heater runs | **new** | no such part |

## Switches connected to the unit

They show whether the switch is on.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `l1_switch_input`, `l2_switch_input` | step switch | **new** | no such part |
| `bathroom_switch_input`, `bathroom_switch_2_input` | bathroom switches | **new** | no such part |
| `kitchen_hood_switch_input` | kitchen hood | **new** | no such part |
| `external_filter_input` | external filter | **new** | no such part |
| `heat_recovery_input` | input "heat recovery". The sources do not agree what it does | **new** | no such part |

## What a CC-Ease panel shows

The unit sends this display even if there is only a ComfoSense or no panel.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `auto_mode_active` | AUTO is on in the display. Always off with a ComfoSense, because that panel runs its program itself | **new** | not yet |
| `sensor_demand_active` | the level was changed by a sensor ("A" behind the level) | **new** | no such part |
| `time_delay_active` | the level was changed by a delay or a boost ("t" behind the level) | **new** | not yet |
| `internal_filter_full`, `external_filter_full` | which filter is full: the one in the unit or an external one | **new** | not yet |

## Settings: fan speeds

`supply_...` is the fan that blows air into the rooms. `return_...` is the fan that takes the air out of the rooms (exhaust fan). Absent must be the slowest level, High the fastest, otherwise the number jumps back. So start with High to raise the speeds, and with Absent to lower them. Only whole percentages are possible. The original allows 15 to 95 % for every level. The wider limits in this list are **new**.

**Do you have a stove or an open fireplace? Then never set only the supply air to 0 %.** The unit could draw smoke into the room.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `supply_air_level_absent`, `return_air_level_absent` | Absent: 0 %, or 15 to 97 %. 0 % stops that fan. 1 to 14 % is not possible, the unit does not allow it. If you enter such a value, it jumps back | original | **yes** |
| `supply_air_level_low`, `return_air_level_low` | Low: 16 to 98 % | original | **yes** |
| `supply_air_level_medium`, `return_air_level_medium` | Medium: 17 to 99 % | original | **yes** |
| `supply_air_level_high`, `return_air_level_high` | High: 18 to 100 % | original | **yes** |
| `sync_fan_levels` | button: send these eight values to the unit again | original | **yes** |

## Settings: times and comfort temperature

The comfort temperature does not heat. The unit uses it to decide when it opens the bypass.

Options that end in `_minutes` or `_weeks` only show the value. The others can also change it.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `comfort_temperature_number` | comfort temperature, 12 to 28 °C | **new** | **yes** |
| `boost_ventilation_time` | how long a boost lasts, 0 to 120 minutes | **new** | **yes** |
| `boost_ventilation_minutes` | the same, only shown | original | **yes** |
| `filter_warning_interval` | filter warning after 10 to 26 weeks | **new** | **yes** |
| `filter_warning_weeks` | the same, only shown | original | **yes** |
| `bathroom_switch_on_delay`, `bathroom_switch_on_delay_minutes` | the fans start 0 to 15 minutes after the bathroom switch is switched on | **new** / original | no such part |
| `bathroom_switch_off_delay`, `bathroom_switch_off_delay_minutes` | the fans keep running for 0 to 120 minutes after the bathroom switch is switched off | **new** / original | no such part |
| `l1_switch_off_delay`, `l1_switch_off_delay_minutes` | the same for step switch L1, 0 to 120 minutes | **new** / original | no such part |
| `extractor_hood_switch_off_delay`, `extractor_hood_switch_off_delay_minutes` | the same for the kitchen hood, 0 to 180 minutes | **new** / original | no such part |
| `rf_high_time_short`, `rf_high_time_short_minutes` | wireless remote control: short time at High, 1 to 20 minutes | **new** / original | no such part |
| `rf_high_time_long`, `rf_high_time_long_minutes` | wireless remote control: long time at High, 1 to 120 minutes | **new** / original | no such part |

## Settings for installers

These tell the unit what is built in and how it protects itself. A wrong value can switch off parts of the unit, for example the frost protection. Only change them if you know what they do.

`fireplace_installed` does not protect you from smoke.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `frost_protection_select` | frost protection level: Guaranteed, High, Nominal, Economy | **new** | **yes** |
| `size_select` | size of the unit. **Changing it puts the eight fan speeds back to factory values**, see [unit size](comfosense.md#unit-size) | original | **yes** |
| `type_select` | left or right version of the unit | **new** | shown. This unit confirms a change but keeps its type |
| `bypass_installed` | switch: a bypass is installed | **new** | **yes** |
| `self_test` | button: start the self-test. Both fans run at full speed and the flaps move | **new** | **yes** |
| `settings_reset` | button: reset **all** settings of the unit | **new** | not yet |
| `settings_reset_password` | text field: the button above then only works [after the password](controls.md#reset-of-all-settings) | **new** | the field empties itself: **yes**. With the button: not yet |
| `preheating_installed`, `fireplace_installed`, `kitchen_hood_installed`, `postheating_installed`, `postheating_pwm_mode` | switches: this part is installed | **new** | no such part |
| `priority_select` | priority (P58). Analog inputs: the analog inputs count. Weekly program: the unit ignores them | **new** | no such part |
| `enthalpy_select` | enthalpy exchanger: Absent, Present, Present without sensor | **new** | no such part |
| `ewt_select` | ground heat exchanger: Absent, Regulated, Unregulated, Unregulated (ComfoAir 180). [Which one?](accessories.md#ground-heat-exchanger-ewt) | **new** | no such part |

## What is active now

The numbers P10 to P97 are the ones in the P menus of the wall panel. Manuals and other programs do not agree
about all of them.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `p10_active` | the fans keep running after the kitchen hood | original | no such part |
| `p11_active`, `p12_active` | bathroom switch: waits before the start; keeps running | original | no such part |
| `p13_active` | the fans keep running after step switch L1 | original | no such part |
| `p14_active` | filter warning | original | **yes**, only off so far |
| `p15_active`, `p16_active` | wireless remote control: short time, long time at High | original | no such part |
| `p17_active` | boost, says openHAB. More likely something else, perhaps the summer mode | original | stayed off during a boost. Use `boost_ventilation_active` |
| `p18_active` | not known | original | **yes**, only off so far |
| `p19_active` | more air for the kitchen hood (P29) | original | no such part |
| `p90_active` | fireplace | original | no such part |
| `p91_active` | bypass | original | **yes**, only off so far |
| `p92_active` | ground heat exchanger | original | no such part |
| `p93_active` | post-heater | original | no such part |
| `p94_active` | control by an analog input | original | no such part |
| `p95_active` | frost protection | original | **yes**, only off so far |
| `p96_active` | kitchen hood | original | no such part |
| `p97_active` | enthalpy exchanger | original | no such part |

## Keys and operation

**Read the [warnings](controls.md#keys-init-and-panel-lock) first.** These options do what a person can do at a
CC-Ease panel, or lock the panel. They are hidden in Home Assistant until you enable them.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `fan_key`, `mode_key`, `clock_key`, `temperature_key`, `plus_key`, `minus_key` | button: press this key once. `hold_time` changes how long | **new** | the fan and mode keys were used on this unit by the other functions. The rest not yet |
| `weekly_program_keys` | button: fan and clock together, opens the weekly program in the unit | **new** | not yet |
| `init_mode` | switch: start and end the commissioning (INIT) | **new** | **yes** |
| `rs232_mode_select` | who controls the unit: Panel, PC only, PC master (locks the wall panel), PC log mode. `modes` chooses which ones are offered | **new** | Panel and PC master: yes. PC only: the unit ignored it. PC log mode: not yet |

## Accessories: analog inputs and radio input

Write 1, 2, 3 or 4 instead of `N`. What they mean: [accessories](accessories.md#analog-inputs).
**Not tested with a real sensor.**

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `analog_input_N_voltage` | voltage now, 0 to 10 V | **new** | no such part |
| `analog_input_N` | value now, % | **new** | no such part |
| `analog_input_N_supply_demand`, `analog_input_N_exhaust_demand` | how much air the input asks for, % | **new** | no such part |
| `analog_input_N_enabled`, `rf_input_enabled` | switches the input on | **new** | no such part |
| `analog_input_N_mode`, `rf_input_mode` | Control or Regulate | **new** | no such part |
| `analog_input_N_direction`, `rf_input_direction` | Positive or Negative | **new** | no such part |
| `analog_input_N_minimum`, `rf_input_minimum` | lower limit, 0 to 99 % | **new** | no such part |
| `analog_input_N_maximum`, `rf_input_maximum` | upper limit, 0 to 100 % | **new** | no such part |
| `analog_input_N_setpoint`, `rf_input_setpoint` | wanted value, 0 to 100 % | **new** | no such part |
| `rf_module_present` | the unit has a radio module | **new** | **yes**, only off so far |
| `rf_learning_mode` | the unit waits for a new remote control | **new** | no such part |
| `rf_address`, `rf_device_id` | address of the radio network and number of the unit in it. **Do not post the address in public** | **new** | no such part |
| `key_status` | key that is pressed now, as the unit reports it. The ESP asks only every few seconds, so it misses most presses | **new** | not yet |

## Accessories: ground heat exchanger, heating, cooling

What they mean: [accessories](accessories.md). **Not tested on a unit that has them.** A cooling unit has only values,
no settings. Without one, its numbers are unknown.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `ewt_low_temperature`, `ewt_high_temperature` | use the ground heat exchanger below 0 to 15 °C, above 10 to 25 °C | **new** | no such part |
| `ewt_speed_up` | more supply air meanwhile, 0 to 99 % | **new** | no such part |
| `kitchen_hood_speed_up` | more air while the kitchen hood runs, 0 to 99 % | **new** | no such part |
| `postheating_target_temperature` | wanted temperature of the post-heater, 5 to 40 °C | **new** | no such part |
| `postheating_speed_up` | switch: more air while the post-heater runs | **new** | no such part |
| `postheating_power`, `postheating_power_i` | power of the post-heater, and a value of its control | **new** | no such part |
| `enthalpy_humidity` | sensor of the enthalpy exchanger, % | **new** | no such part |
| `enthalpy_coefficient`, `enthalpy_timer` | further values of the enthalpy exchanger, % and minutes | **new** | no such part |
| `cooling_status` | status of the cooling unit, a number from 0 to 40. Its meaning is not known | **new** | no such part |
| `cooling_evaporator_temperature`, `cooling_condenser_temperature`, `cooling_outlet_temperature` | temperatures of the cooling unit, °C. No source describes them, so they are read like all others | **new** | no such part |
| `cooling_fan_speed_up` | more air for the cooling unit, % | **new** | no such part |
| `cooling_faults`, `cooling_version` | faults and software version of the cooling unit, "Not installed" without one | **new** | no such part |

## What a wall panel or a radio part sends

The ESP only listens. `panel_...` needs [`proxy_uart` or `tap_uart`](recording.md#hear-the-wall-panel): without it the
ESP does not hear the panel.

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `panel_room_temperature` | temperature at a CC-Ease, °C | **new** | no such part |
| `panel_clock`, `panel_version` | clock and software version of a CC-Ease | **new** | no such part |
| `panel_key` | last key pressed at a CC-Ease, and how long | **new** | no such part |
| `rf_telegram` | last message of a radio remote control or sensor | **new** | no such part |
| `combiflow_exhaust_level`, `combiflow_filter_full` | exhaust fan in % and filter, as the unit tells a Zehnder Combiflow | **new** | no such part |

## Options without a value of their own

They do not appear in Home Assistant themselves and are not counted above. They change how the
rest works. More about them: [controls](controls.md), [recorder](recording.md).

| Option | What it does | From | Tested |
| --- | --- | --- | --- |
| `climate_off_mode: true` | the climate entity can switch both fans off | **new** | **yes** |
| `climate_absent_fan_mode` | another name for Quiet | **new** | **yes** |
| `climate_auto_fan_mode: false` | the climate entity does not offer Auto. [What Auto does](controls.md) | **new** | **yes** |
| `climate_fan_presets` | choose both fans or only one with the climate entity. **Read the [warning](controls.md#boost-ventilation-and-single-fans) first** | **new** | it presses the same keys as `balance_select`, which is tested |
| `climate_temperature_source` | which temperature the climate entity shows: supply air or return air | original | **yes**, with supply air |
| `efficiency_min_temperature_difference` | below this difference between inside and outside the two values in % are not calculated. Normally 5 °C | **new** | **yes** |
| `communication_timeout` | after this time without an answer `connected` goes off. Normally 90 seconds | original | **yes**, with 90 seconds |
| `proxy_uart` | the wall panel is connected through the ESP | original | not yet |
| `tap_uart` | the recorder also listens to the wall panel | **new** | not yet |

## What no level contains

- `bathroom_switch_on_delay_minutes`, `bathroom_switch_off_delay_minutes`, `l1_switch_off_delay_minutes`,
  `extractor_hood_switch_off_delay_minutes`, `boost_ventilation_minutes`, `rf_high_time_short_minutes`,
  `rf_high_time_long_minutes`, `filter_warning_weeks`: the settings show the same.
- `postheating_pwm_mode_present`, `postheating_speed_up_present`, `frost_protection_level`: here, too, the
  settings show the same.
- `comfort_temperature_number`: the climate entity has it.
- `error_active`, `options_present`: they only sum up other displays.
- `sync_fan_levels`: a changed fan speed is sent and checked without it.
- `rf_address`, `rf_device_id`: they are private, and would be in every history and log.
- `panel_room_temperature`, `panel_clock`, `panel_version`, `panel_key`, `proxy_uart`, `tap_uart`: they need
  [more wiring](recording.md#hear-the-wall-panel).
- `climate_off_mode`, `climate_fan_presets`: they cannot be disabled in Home Assistant. Read about
  [Off](controls.md) and the [warning](controls.md#boost-ventilation-and-single-fans) before you add them.
- `climate_absent_fan_mode`, `climate_auto_fan_mode`, `climate_temperature_source`,
  `efficiency_min_temperature_difference`, `communication_timeout`: the normal values are right for most homes.

## For experts: the recorder

How to use it: [recorder](recording.md).

| Option | What it is | From | Tested |
| --- | --- | --- | --- |
| `read_all_data` | button: ask the unit for everything once | **new** | **yes** |
| `frame_log` | log no messages, changed messages or all | **new** | **yes** |
| `frame_catalogue` | button: list every message seen | **new** | **yes** |
| `changed_frame` | the last message that was new or changed | **new** | **yes** |
| `panel_display` | what a CC-Ease panel would show | **new** | **yes** |

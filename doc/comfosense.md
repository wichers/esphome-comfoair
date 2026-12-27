# ComfoSense panel in Home Assistant

This page maps the menus of the ComfoSense wall panel (CS 67) and the
installer parameters of the ComfoAir 160 to entities of this component. The
panel may stay connected: the unit accepts commands from both.

## What the unit stores, what the panel stores

The unit stores the fan levels, time delays, comfort temperature, installer
options, fault history and operating hours. The component reads and writes
these over RS232.

The panel keeps its weekly programs (PROG), its clock (CLOCK) and the cooker hood timer to itself; the serial
protocol has no command for them. How long the cooker hood timer runs is P20, see the table below. Build a weekly
program in Home Assistant instead, for example with a schedule helper and an automation that sets the climate fan
mode, and delete the one in the panel, see [below](#auto-manual-and-temporary-manual).

The party timer, the FAN menu (supply or exhaust fan off) and INIT (commissioning) have no command either, but
the unit takes them as [key presses](protocol.md#key-presses-37) of a CC-Ease: `boost_ventilation` and
`balance_select`, see [boost ventilation and single fans](controls.md#boost-ventilation-and-single-fans), and
`init_mode`, see [INIT](controls.md#keys-init-and-panel-lock). The ComfoSense 67 on the tested unit showed what the
ESP had started this way: the boost as TIMER, a stopped fan and INIT. Going by the manuals of the ComfoAir 160, the
unit counts the time of a boost, not the panel.

One fan can also be stopped without a key press: set its absent level to 0 % and select Absent. With
the supply fan stopped, every later Absent only extracts air, so do not do this
with a stove or open fireplace that takes its air from the room.

## AUTO, manual and temporary manual

The ComfoSense has three modes. It keeps them to itself: `3C` stays the same, so
neither the unit nor the ESP knows the mode or can change it.

| Mode | Starts | A level lasts |
| --- | --- | --- |
| AUTO | AUTO/MAN at the panel | until the next switching time of the panel's program |
| Manual | AUTO/MAN at the panel | until it is changed |
| Temporary manual (blinking arrow at MAN) | level key while in AUTO, or any level the ESP sends, also from permanent manual and without a program | until the next switching time |

- A day of the program runs from 3:00 to 2:59. A program has no real stop time:
  afterwards the unit goes on at the level of a longer program or at the default.
- Without entries in the program, a level sent by the ESP stays. So delete the panel's program
  when Home Assistant takes over.
- The panel's clock is not exact, so it can switch up to a minute early.

## Panel and ESP on the same line

Without `proxy_uart` the panel stays on the KFB terminals and the ESP on the RS232 port. Both reach the same
serial port of the unit; the ESP sends in the pauses of the panel.

## Mapping

| Panel / parameter | Meaning | Entity key | Type |
| --- | --- | --- | --- |
| Level buttons, AUTO | Ventilation level | climate fan mode | climate |
| COMF, P41 | Comfort temperature 12..28 °C (the climate entity offers up to 29 °C) | climate target, `comfort_temperature_number` | climate, number |
| P30..P33 | Exhaust air absent / low / medium / high | `return_air_level_absent` .. `_high` | number |
| P34..P37 | Supply air absent / low / medium / high | `supply_air_level_absent` .. `_high` | number |
| P20 | Kitchen hood switch-off delay 0..180 min. Not in the manuals of the ComfoAir 160 | `extractor_hood_switch_off_delay` | number |
| P21 | Bathroom switch on delay 0..15 min | `bathroom_switch_on_delay` | number |
| P22 | Bathroom switch off delay 0..120 min | `bathroom_switch_off_delay` | number |
| P23 | L1 switch-off delay 0..120 min. "Not available" in the manuals of the ComfoAir 160 | `l1_switch_off_delay` | number |
| P24 | Filter warning 10..26 weeks | `filter_warning_interval` | number |
| P25 | RF high time short 1..20 min | `rf_high_time_short` | number |
| P26 | RF high time long 1..120 min | `rf_high_time_long` | number |
| P27 | Boost ventilation 0..120 min | `boost_ventilation_time` | number |
| Party timer | Boost ventilation runs | `boost_ventilation_active` | binary sensor |
| | Boost ventilation on for the time of P27, off | `boost_ventilation` | switch |
| FAN | Both fans, supply only, exhaust only | `balance_select`, `climate_fan_presets` | select, climate presets |
| INIT | Commissioning on, off; it runs | `init_mode`, `init_mode_active` | switch, binary sensor |
| P50 | Fireplace control. When on, the fans cannot be switched off by hand, says the manual, so `balance_select` would have no effect. It is not a safety device for a stove | `fireplace_installed` | switch |
| P51 | Preheater present. The unit slows its supply fan down in frost without one, too | `preheating_installed` | switch |
| P52 | Frost protection: 0 guaranteed, 1 high, 2 nominal, 3 economy. A higher number switches the preheater on later. Without a preheater it probably moves the temperature at which [frost protection](protocol.md#frost-protection) starts. Changing it works on a ComfoAir 160 | `frost_protection_select`, `frost_protection_level` | select, text sensor |
| P56 | Unit size. In the manuals of the ComfoAir 160 the air volume of the home: nL normal (Small) or HL high (Large). Changing it also sets the fan speeds of all levels, see [unit size](#unit-size) | `size_select` | select |
| P58 | Priority. In the manuals the highest demand counts: 0 (Analog inputs) includes the analog inputs, 1 (Weekly program) ignores them | `priority_select` | select |
| P59 | Enthalpy exchanger | `enthalpy_select` | select |
| P60 | Ground heat exchanger (EWT) | `ewt_select` | select |
| P61 to P64, P29 | Ground heat exchanger, post-heating, kitchen hood | [accessories](accessories.md) | number |
| P810 to P826 | Analog inputs 1 and 2 | [accessories](accessories.md#analog-inputs) | number, switch, select, sensor |
| P850 to P855 | Radio input | [accessories](accessories.md#radio-input) | number, switch, select |
| P54 | Bypass present. Not in the manuals of the ComfoAir 160 | `bypass_installed` | switch |
| P53, P55 | Kitchen hood, post-heating, PWM, more air while it heats. Not in the manuals of the ComfoAir 160 | `kitchen_hood_installed`, `postheating_installed`, `postheating_pwm_mode`, `postheating_speed_up` | switch |
| P57 | Unit type left / right. The manual of the ComfoAir 160 only names the number, at the faults A7 and A8 | `type_select` | select |
| P70 | Software versions | `firmware_version`, `bootloader_version`, `connector_board_version`, `cc_ease_version` | text sensor |
| | Current fault | `error_status` | text sensor |
| P71..P73 | Last three faults | `last_error`, `second_last_error`, `third_last_error` | text sensor |
| P74 | Reset faults | `error_reset` | button |
| P75 | Reset all settings. Also sets the air volume to HL and signs off a preheater and radio switches | `settings_reset`, with a [password](controls.md#reset-of-all-settings) if you like | button |
| P76 | Self-test | `self_test` | button |
| P77 | Reset filter hours | `filter_reset` | button |
| STATE | Weeks until the filter warning (`filter_hours` counts the hours used); ground heat exchanger, preheater and frost protection on (1) or off (0) | `filter_weeks_remaining`, `filter_hours`, `p92_active`, `preheating_active`, `frost_protection_active` | sensor, binary sensor |
| P10 to P19, P90 to P97 | What is active now | [`p10_active` and so on](entities.md#what-is-active-now) | binary sensor |
| P38, P39, P45 to P48 | Exhaust and supply air now (%), temperatures T1 to T4 | `return_air_level`, `supply_air_level`, [temperatures](entities.md) | sensor |
| | Fan speeds, bypass, hours | [existing sensors](entities.md) | sensor |
| | Switching inputs | `l1_switch_input`, `l2_switch_input`, `bathroom_switch_input`, `bathroom_switch_2_input`, `kitchen_hood_switch_input`, `external_filter_input`, `heat_recovery_input` | binary sensor |

To see what the panel and the unit say to each other, see
[recording](recording.md). The options of a select can have
[names of your own](controls.md#names-of-your-own-for-selects).

### Fault codes

The codes use the panel's names. What the installer manuals of the ComfoAir 160 say about them:

| Code | Meaning |
| --- | --- |
| A1 to A4 | temperature sensor T1 to T4 defective, or once below -27 °C or above 127 °C. Then a reset of the faults is enough |
| A5 | motor of the bypass |
| A6 | motor of the preheater's valve (frost protection) |
| A7 | the preheater heats too little: T1 rose by less than 4 °C within 3 minutes |
| A8 | the preheater is too hot: T1 above 40 °C. Too little air, for example closed valves |
| E1, E2 | the exhaust fan, the supply fan does not turn |
| EA1 | the enthalpy sensor reports too much humidity |
| EA2 | no connection to the enthalpy sensor |
| COMM ERROR | only at the ComfoSense: it has heard nothing from the unit for more than 10 seconds |

## Looking after the unit

From the service plan of the ComfoAir 160, 180 and 200. Pull the mains plug before you open the unit.

| When | Who | What |
| --- | --- | --- |
| Every 3 months | you | check the filters in the unit and in the valves, clean the valves and the grille outside |
| After 6 months at the latest | you | replace all filters, then `filter_reset`. `filter_warning_interval` at 26 weeks is this limit, 16 is the factory value. The counter knows only time, not dirt |
| Every 24 months | a specialist | rinse the heat exchanger, clean the fans and the condensate tray, check the siphon, measure and adjust the air. Note your fan speeds before |

## Unit size

P56 (`size_select`) is not only a label. When it changes, the unit writes the factory
values into all eight fan speeds. **Your own values are gone then**, the unit does not
keep a set for each size. Tested on a ComfoAir 160, where nothing else changed that the
unit reports:

| Size | Absent | Low | Medium | High |
| --- | --- | --- | --- | --- |
| Small (nL) | 15 % | 35 % | 50 % | 70 % |
| Large (HL) | 15 % | 40 % | 70 % | 90 % |

So note your fan speeds before you change it, and set them again afterwards. The ESP takes them after about
5 seconds, when it has read the new ones.

## Heat recovery efficiency

`heat_recovery_efficiency` is calculated on the exhaust side:

    (T3 return - T4 exhaust) / (T3 return - T1 outside)

This is the better measure for units without a separate airflow measurement:
the supply fan warms the supply air, and the supply sensor sits behind it.
`supply_air_efficiency` gives the supply side,
`(T2 supply - T1 outside) / (T3 return - T1 outside)`, for comparison.

Both are unknown while the bypass is open, while the unit reports frost protection
in `E2`, while a fan stands still, and while return and outside air differ by less
than `efficiency_min_temperature_difference` (default 5 K), because small
differences make the ratio meaningless. It is [not
known](open-points.md#questions-and-how-to-settle-them) whether a ComfoAir 160
reports frost protection while it only slows the supply fan down; the values are
wrong then. Values are limited to 0..100 %.

A value is calculated for every temperature reply. The ESP also sees the unit's
replies to a connected panel, so with a panel this can be every one or two
seconds. Use a time-based filter: `throttle_average` ignores unknown values
and sends one value per period.

This example gives a very steady value:

```yaml
comfoair:
  heat_recovery_efficiency:
    name: Heat recovery efficiency
    filters:
      # One-minute mean, then a five-minute moving mean every minute.
      - throttle_average: 60s
      - sliding_window_moving_average:
          window_size: 5
          send_every: 1
```

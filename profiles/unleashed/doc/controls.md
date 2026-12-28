# Controls

The [levels](../REFERENCE.md#3-choose-a-level) contain most of the options on this page. The examples show what you can
write below `comfoair:` in your own YAML, to add an option or to change one.

## Climate entity

The climate entity shows what the unit reports, not what was sent. A command that is refused or gets lost
changes nothing in Home Assistant. The target is the comfort temperature: it decides when the bypass opens, it
does not heat.

The current temperature is the supply air (T2). `climate_temperature_source: return_air` shows the return air
(T3). If you have the sensor for it, too, the climate shows its smoothed value after the first minute, otherwise
the raw reading. If the unit reports no value, the temperature is unknown; it does not switch to the other one.

**Quiet** is the level **Absent**. The fans can still run there, so the mode stays **Fan only**. The fan mode
**Off** is rejected by ESPHome, use **Quiet**.

Three options under `comfoair` change this:

```yaml
comfoair:
  climate_absent_fan_mode: "Absent" # Absent as a fan mode with this name, instead of Quiet
  climate_off_mode: true # also offer climate mode Off
  climate_auto_fan_mode: false # leave out fan mode Auto (default: offered)
```

### Auto

Fan mode **Auto** leaves the level to sensors at the analog inputs. A ComfoAir 160 without such sensors goes to
Absent, so leave Auto out there. The AUTO/MAN key of a ComfoSense is something else: it works inside the panel and
does not reach the unit.

### Off

With `climate_off_mode`, mode **Off** sets both fan speeds of Absent to 0 % and selects Absent, so both fans stop.
**Fan only** or any fan mode starts both fans again, with the last speeds above 0 % that they had at Absent. If the ESP
has restarted meanwhile, it does not know them any more and takes 15 %. It restarts by itself when Home Assistant is
away for 15 minutes, unless you write `reboot_timeout: 0s` below `api:`.

A ComfoSense in automatic mode still changes the level at its next switching time. Do not leave the unit off for long:
the user manual warns of damp and mould in a home without ventilation.

The unit keeps the 0 % until you leave Off through the ESP. If somebody chooses another level at the panel and later
Absent, both fans stand still again, and the climate entity shows Off.

## Boost ventilation and single fans

The unit has no command for a boost or for running one fan only. A CC-Ease
reaches both with its keys, so the ESP sends the unit the same [key
presses](protocol.md#key-presses-37) and checks the result on the display the
unit sends back. On the tested ComfoAir 160 with a ComfoSense
67, switching a boost on and off and each option of `balance_select` worked, see
[what was measured](protocol.md#key-presses-37). On another unit try it with
someone at the unit first.

```yaml
comfoair:
  boost_ventilation: # switch
    name: Boost ventilation
  boost_ventilation_active: # binary sensor
    name: Boost ventilation active
  balance_select:
    name: Fans
    options: # names of your own, all optional; these are the defaults
      both: Supply and exhaust
      supply_only: Supply only
      exhaust_only: Exhaust only
  climate_fan_presets: # the same choice as presets of the climate entity
    both: Both fans
    supply_only: Supply only
    exhaust_only: Exhaust only
```

- **`climate_fan_presets`** offers the choice of the fans as presets of the
  climate entity, with or without `balance_select`. The names are free, except
  those of the standard presets of ESPHome such as Boost or Eco.
  `climate_fan_presets: {}` uses the default names of `balance_select`, not your
  own ones. While the unit's display is unknown or shows no fan, Home Assistant
  shows the preset `none`; `balance_select` then keeps its last option.
- **Boost ventilation** runs both fans at High for the time in
  `boost_ventilation_time` (P27). The unit keeps the level chosen before, so the
  climate entity does not show the boost. A boost started elsewhere, such as the
  party timer of a ComfoSense, shows up as well.
- To end a boost the component first chooses the level the unit has anyway. If the boost still runs 6 to 10
  seconds later, it presses the fan key once. At High, in Auto or while the level is unknown it presses the key at
  once. On another unit the key could not end a boost of the party timer or the bathroom switch. Then
  `boost_ventilation` stays on; end the boost at the panel.
- A level set by an automation during a boost may still end it, as choosing a level
  at the panel did. To keep the boost, let the automation wait before it sets the level, with the action
  `wait_template: "{{ not is_state('binary_sensor.boost_ventilation_active', 'on') }}"`
  (use the name of your entity; only the level developer brings it). A condition instead would leave the level change
  out for good. To start a boost at another level, set the level first.
- **Exhaust only** draws air into the house through every gap. Do not use it with
  a stove or open fireplace that takes its air from the room. On the ComfoAir 160
  **Supply only** is reached through Exhaust only and can stop there (lost key
  press, restart of the ESP), so leave `balance_select` and `climate_fan_presets`
  out in a house with such a stove.
- **Frost protection** has the same effect as Exhaust only, without any command: in
  frost the unit can slow down or stop the supply fan alone while the exhaust fan
  runs on. The tested unit did so, see
  [what was measured](protocol.md#frost-protection). The manual of the ComfoSense
  says that the supply fan cannot be switched on by hand then, so choosing another
  option would not help (not tested). Which safety device a stove
  needs next to the unit depends on the local rules; ask a stove professional.
- With one fan there is no heat recovery, and Supply only brings in unheated
  outdoor air. The selection stays until you change it, also at another level.
- A key is pressed only while the display shows a level, also with the "A" of a
  sensor behind it (seen in the manual only), not during
  commissioning or while it shows a text. No press is repeated that could change
  the level. If the display does not follow, a warning is logged and the entity
  keeps the state the unit shows. A unit that reads the fan key differently may
  change the level instead: check the fan mode of the climate entity at the
  first test.
- `boost_ventilation` cannot show "unknown": after a restart of the ESP it is off until
  the first display arrives. `boost_ventilation_active` is unknown until then,
  and again after 30 seconds without a display, so use that in automations. Give
  it no `filters:`; with them, ESPHome 2026.10.0 for example leaves it unknown
  when the display comes back.
- If no panel asks the unit for its display, the ESP does so every few seconds.

For tests from a lambda there are `press_key(key, hold)` with the keys of
`ComfoAirKey` and the hold time in steps of 16 ms, and `release_keys()`. They send without
any check. What the keys do is described in the
[protocol](protocol.md#key-presses-37).

## Keys, INIT and panel lock

These options do what a person can do at a CC-Ease panel, or change who controls the unit.
They are for people who know the installer manual, and they are disabled in Home Assistant
until you enable them.

> [!CAUTION]
> **Hardly tested.** On the tested ComfoAir 160 the fan and mode keys, `init_mode` and the modes
> Panel and PC master of `rs232_mode_select` worked. The other keys and `weekly_program_keys` were
> never pressed there. Stay at the unit when you try them.

```yaml
comfoair:
  temperature_key: # button, also fan_key, mode_key, clock_key, plus_key, minus_key
    name: Temperature key
    hold_time: 100ms # how long the key is held, 16 ms to 4080 ms; this is the default
  weekly_program_keys: # button: fan and clock together
    name: Weekly program
    hold_time: 3s # the default
  init_mode: # switch
    name: Commissioning (INIT)
  init_mode_active: # binary sensor
    name: Commissioning is running
  rs232_mode_select: # select: "PC master" locks the wall panel
    name: Control by
    modes: [panel, pc_master] # the modes to offer; without this line all four
    options: # their names, if you want others
      panel: Wall panel (normal)
      pc_master: PC master (panel locked)
  panel_display: # text sensor: shows what the keys do
    name: Panel display
```

**Keys**

- What a key does depends on what the display shows. In a menu, plus and minus **change
  settings of the unit**. Watch `panel_display` before each press.
- Never press the clock key in the menu P75: holding it there for 5 seconds resets **all**
  settings.
- A short press of the mode key changes which fans run: both, only exhaust, only supply. Do not press it if you have a
  stove or open fireplace that takes its air from the room. Holding it can clear the filter warning and set the filter
  hours to 0.
- A short press of the fan key ends a boost. On the ComfoAir 160 it also starts one if none runs.
- A press is dropped with a warning if the component is pressing keys itself, for example for
  `boost_ventilation`, or if the line is not free for 5 seconds.
- Presses are not repeated and not checked. If a menu stays open, boost ventilation, the
  choice of the fans and `init_mode` do not work until the display shows the level again.

**`init_mode`** starts the commissioning like INIT at a ComfoSense. An installer uses it to
measure and adjust the air of each level. According to the manual the flaps of the bypass and of
the frost protection stay closed meanwhile, so do not use it in frost. The unit ends it by itself after
about 30 minutes and then runs as before.

- The component holds the fan and the mode key together for 3.6 seconds, as the installer
  manual of the ComfoAir 160 describes it for a CC-Ease. The tested unit started and ended the
  commissioning within a second, beside a ComfoSense, and kept its level. If another unit takes the
  keys for two single presses, it can start a boost and set the filter hours to 0.
- The same keys start and end it. So the component first asks for the display, then presses
  once, and only starts it while the display shows a level and no boost runs. The switch
  changes when the display does. If that does not happen within 20 seconds, a warning is logged.

**`rs232_mode_select`** chooses who controls the unit. In "PC master" the wall panel cannot
change the level any more, but the ESP can. "Panel" is the normal state, in which both can.

- **The panel stays locked until you select Panel again.** If the ESP fails meanwhile, cut the
  power of the unit for a moment: other projects report that it then forgets the lock.
- The select shows what the unit reports. Beside a ComfoSense the unit does so all the time,
  otherwise only after a change. So after a restart of the ESP it can be unknown, and after a
  lost connection it shows Panel, until the unit reports its mode. If the panel is still locked
  then, select PC master and then Panel.
- The unit has four modes: `panel`, `pc_only`, `pc_master` and `pc_log`. The tested unit ignored "PC only"; PC
  log mode was not tried there ([what others report](protocol.md#writing)). Choose the ones to offer with
  `modes:`. `panel` must be one of them, because it is the way back.
- If something else sets a mode that you do not offer, the select keeps its last state.

## Reset of all settings

`settings_reset` sets everything in the unit back to the factory settings (P75). There is no way
back, except to enter every setting again. A password keeps you from pressing it by accident. In the level installer
the password is `reset all settings`. Better choose your own:

```yaml
comfoair:
  settings_reset: # button
    name: Reset all settings
  settings_reset_password: # text field
    name: Password for the reset
    password: !secret settings_reset_password # in secrets.yaml: settings_reset_password: "1234"
```

- Both are disabled in Home Assistant at first. Open the device there and enable the button and
  the text field.
- Enter the password in the text field, then press the button within a minute. It works once.
- Without the right password the button does nothing but write a warning to the log.
- The field is emptied a second after each entry. The ESP only compares the password and does not
  send it back, so it is not in the states and the history of Home Assistant.
- It is a guard against mistakes, not against people. It is readable in the YAML and in the
  firmware, Home Assistant can keep the entry in its list of events, and other ways to reset the
  unit, such as the wall panel or `reset_settings()` in a lambda, do not ask for it.

## Installer settings

The unit takes most settings only as a whole block. So the ESP sends the block it has read last, with one value
changed; the other values stay as they are. This is possible as soon as the unit has reported its settings, up to a
minute after the start.

- The limits of the fan speeds are in [the list](entities.md#settings-fan-speeds). A value that is not allowed is
  logged, and the number jumps back.
- `min_value` and `max_value` can make the range of a number smaller. There is no `initial_value`: the values come
  from the unit, not from the YAML.
- Fan speeds and unit size show a new value only when the unit has confirmed it.
- A command that cannot be sent within five seconds is dropped with a warning.
- Wait two minutes between two changes of the delays (P20 to P27), otherwise the first one
  [can get lost](open-points.md#questions-and-how-to-settle-them).
- If somebody changes a setting at the wall panel right before the ESP sends its block, the ESP writes the old value
  back. So change these settings in one place at a time.
- Do not use these settings in automations.

## When a command takes a moment or gets lost

Beside a ComfoSense without `proxy_uart` the ESP sends only in the short pauses of the panel, so a command can
take a moment. A level and the fan speeds are checked with the next answers and sent again up to three times. If
the unit does not take them, a warning is logged and the entity shows what the unit reports. Auto is not checked,
because the unit then reports the level it chose. The resets of the filter and of the faults are not sent again.
If somebody changes the level or a fan speed at the panel within about three seconds after a command from Home
Assistant, the ESP can take it for a lost command and send its own again. Press the key once more then.

## Names of your own for selects

`options:` gives the options of a select other names, for example in your language. Write the key, then
your name. What you leave out keeps its name.

| Select | Keys |
| --- | --- |
| `balance_select` | `both`, `supply_only`, `exhaust_only` |
| `frost_protection_select` | `guaranteed`, `high`, `nominal`, `economy` |
| `type_select` | `left`, `right` |
| `enthalpy_select` | `absent`, `present`, `present_without_sensor` |
| `ewt_select` | `absent`, `regulated`, `unregulated`, `unregulated_ca180` |
| `rs232_mode_select` | `panel`, `pc_only`, `pc_master`, `pc_log` |
| `priority_select` | `analog_inputs`, `weekly_program` |
| `analog_input_N_mode`, `rf_input_mode` | `control`, `regulate` |
| `analog_input_N_direction`, `rf_input_direction` | `positive`, `negative` |

## Communication status

Optional diagnostics:

```yaml
comfoair:
  connected:
    name: Ventilation communication
  response_age:
    name: Ventilation response age
  communication_timeout: 90s
```

Only a complete, valid answer that the component knows counts. The default of 90 seconds gives the unit
several rounds of questions; allow more time if a busy wall panel delays the ESP.

`response_age` sends a value every second, about 86 000 a day. In Home Assistant these
fill the database. If you only want to know whether the connection works, `connected` is
enough. Otherwise send it less often, as the level developer does:

```yaml
comfoair:
  response_age:
    name: Ventilation response age
    filters:
      - or:
          - throttle: 10min
          - delta: 5.0 # still every 5 seconds while no answer comes
```

After the timeout the ESP logs a warning and `connected` goes off. Measured numbers and the temperatures of the
climate entity become unknown. Over MQTT they arrive as `nan`, except the current temperature of the climate
entity: that one is not sent then and keeps its old value. Fan speeds, delays and installer settings cannot be
changed until the ESP has read them again. Texts and on/off values keep their last state, except the on/off
values read from the panel display, such as `boost_ventilation_active` and `init_mode_active`, which become
unknown, and `rs232_mode_select`, which goes back to Panel. So let automations check `connected` first.

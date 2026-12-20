# Controls and communication health

The climate entity displays values reported by the ventilation unit. Changing a
fan mode or comfort temperature sends a command and schedules a readback on the
next available two-second poll slot. Rejected, expired, or ignored commands do
not change the displayed device state. Filter/error resets are not retried
automatically.

Set `climate_temperature_source: supply_air` under `comfoair` to display the
supply-air temperature (T2, air entering the house) as the climate entity's
current temperature. The default, `return_air`, displays return-air temperature
(T3, air extracted from the house), a closer estimate of indoor temperature.
Neither option requires the corresponding standalone sensor. If the unit marks
the selected reading as absent, the current temperature is unknown; it does not
fall back to the other reading. The target remains the unit's comfort setpoint
for bypass and heat recovery, not a supply-air heating setpoint.

Climate fan **Quiet** means the unit's **Absent** ventilation level. Fans may
continue running at the configured absent percentages, so the climate mode stays
**Fan only**. If an automation used fan mode `off` for Absent in v1.0.0 or
earlier, change it to `quiet`. ESPHome validates climate calls against the
component’s advertised modes before forwarding them: `off` is not supported
and a normal call with fan mode `off` does not select Absent.

## Installer settings

Fan-percentage numbers and the unit-size select belong to the configuration
category and are disabled by default in Home Assistant. Enable them only when
needed. Examples omit the unit-size control entirely.

Changing one fan percentage preserves the seven other values read from the
device, including values whose number entities are not configured. Writes are
blocked until a complete valid ventilation response arrives. Controls accept
integer percentages from 15 to 95; optional UI min/max limits must stay inside
that range. `initial_value` is deliberately unsupported: firmware must not replace
installer calibration with YAML defaults. After a calibration write is sent,
wait for device readback before making another edit or pressing Sync. An edit
submitted before that readback is rejected; retry once the values update. An
in-flight ventilation read can also briefly block writes. Edits still waiting
in the proxy queue can be combined before transmission.
Sync resends the latest confirmed settings without replacing queued edits;
normal number changes do not need it.

Unit-size writes similarly require a status response. Both fan tuning and unit
size are shown as changed only after a device response confirms them. Queued
commands expire after five seconds and log a warning; the component then reads
the actual settings. Do not use these controls as part of routine automations.

## Communication status

Optional diagnostics under `comfoair`:

```yaml
connected:
  name: Ventilation communication
response_age:
  name: Ventilation response age
communication_timeout: 90s
```

Only a supported response with a valid frame and sufficient payload refreshes
communication health. Bytes, ACKs, unknown messages, and short responses do not.
Health is checked once per second. The default timeout allows several regular
poll cycles; allow additional time if a busy wall controller delays ESP polls.

On timeout the component raises a warning, reports `connected: false`, publishes
unknown (`NaN`) for numeric measurements and climate temperatures, and blocks
installer writes until their device baselines are received again. Binary/text
entities retain their last reported values: gate automations using them on
`connected`, particularly fault/filter/preheating automations. MQTT consumers
must treat non-finite numeric values as unavailable and also check connectivity.
ESP network availability alone does not establish ventilation-unit availability.

The two `motor_current_*` sensors are raw ADC counts, not amperes. Their entity
keys stay the same, but they have no current device class or physical unit.
No unverified ADC-to-current conversion is applied.

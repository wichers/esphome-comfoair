# ComfoAir

Development: the [Unleashed integration and model evidence](doc/integration-unleashed.md) are tracked in this repository. Existing configurations still use the same component.

## Supported models

This component implements the legacy ComfoAir serial protocol.

| Models | Status | Protocol and support |
| --- | --- | --- |
| Zehnder WHR 930, WHR 950 | Compatible | ComfoAir serial protocol |
| Zehnder ComfoAir 160, 200, 500, 550 | Compatible | ComfoAir serial protocol |
| Zehnder ComfoD 300, 350, 450, 550 | Compatible | ComfoAir serial protocol |
| Legacy RS232 models with a connected ComfoSense panel | Compatible with `proxy_uart` | Optional second UART forwards display traffic while this device polls the unit |
| Zehnder ComfoAir G90-300 | Not compatible | RS485/ComfoControl Avignon protocol; see [gunzebe/zehnder-comfoair-ha](https://github.com/gunzebe/zehnder-comfoair-ha) for a Home Assistant/MQTT alternative with an RS485 mode |
| Zehnder ComfoAir E300, E400 | Not compatible | Modbus RTU/TCP; use [remmob/comfoair](https://github.com/remmob/comfoair) for Home Assistant support |
| Zehnder ComfoAir Q350, Q450, Q600 | Not compatible | CAN; not supported by this component |

On the G90-300, a D-SUB connector can carry RS485 rather than standard RS232.
This component will not work with that interface through a MAX3232 or other
TTL-to-RS232 adapter. Do not assume the pinout from the connector shape; verify
the unit's A, B, and ground pins from its service documentation before using an
RS485 adapter.

For support with the E300 or E400, including RS485 adapters and gateways such
as the Elfin EW-11, see the [remmob/comfoair Home Assistant
integration](https://github.com/remmob/comfoair).

Port of the ComfoAir protocol to ESPHome.io firmware, which is supported by external_components.

The component schedules one request every two seconds. After the initial
version/status requests, the regular ten-slot sensor cycle takes roughly 20
seconds. While unit status is missing, an extra slot retries it without
replacing telemetry polls.

Ready-to-adapt MQTT/web-server examples are included for `esp32-s3-devkitc-1`
and `wemos_d1_mini32` boards. They intentionally leave the Home Assistant
native API disabled. Copy `secrets.example.yaml` to `secrets.yaml` and replace
every placeholder with installation-specific values. Generate an API encryption
key with `openssl rand -base64 32` when using the native API examples.

Installation examples target **v1.2.1**. Use them after that release is published;
for development use a local component source as shown in `tests/`. A tag selects
component source, not a universal firmware image: board, pins, flash/PSRAM and
credentials must match your hardware.

Add the following definition of `external_components` to your yaml configuration:

```
external_components:
  - source:
      type: git
      url: https://github.com/wichers/esphome-comfoair
      ref: v1.2.1
    refresh: never
    components: [comfoair]
```
and then use it:
```
uart:
  - id: uart_bus
    rx_pin: 3
    tx_pin: 1
    baud_rate: 9600
  # Optional: second UART for a ComfoSense / CCEase display
  # - id: uart_proxy
  #   rx_pin: 16
  #   tx_pin: 17
  #   baud_rate: 9600

comfoair:
  name: "ComfoAir 350"
  uart_id: uart_bus
  # Optional: proxy display traffic (requires uart_proxy above)
  # proxy_uart: uart_proxy
  type:
    name: "type"
  size:
    name: "size"
  intake_fan_speed:
    name: "intake_fan_speed"
  exhaust_fan_speed:
    name: "exhaust_fan_speed"
  intake_fan_speed_rpm:
    name: "intake_fan_speed_rpm"
  exhaust_fan_speed_rpm:
    name: "exhaust_fan_speed_rpm"
  ventilation_level:
    name: "ventilation_level"
  bypass_present:
    name: "bypass_present"
  bypass_valve:
    name: "bypass_valve"
  bypass_valve_open:
    name: "bypass_valve_open"
  # Valve position: ON only when the preheating valve is open.
  preheating_state:
    name: "preheating_state"
  # Heating activity: ON while preheating is active.
  preheating_active:
    name: "preheating_active"
  outside_air_temperature:
    name: "outside_air_temperature"
  supply_air_temperature:
    name: "supply_air_temperature"
  return_air_temperature:
    name: "return_air_temperature"
  exhaust_air_temperature:
    name: "exhaust_air_temperature"
  enthalpy_temperature:
    name: "enthalpy_temperature"
  ewt_temperature:
    name: "ewt_temperature"
  reheating_temperature:
    name: "reheating_temperature"
  kitchen_hood_temperature:
    name: "kitchen_hood_temperature"
  return_air_level:
    name: "return_air_level"
  supply_air_level:
    name: "supply_air_level"
  supply_fan_active:
    name: "supply_fan_active"
  filter_status:
    name: "filter_status"
  # Binary companion: ON when the filter is full, OFF when it is OK.
  filter_status_full:
    name: "filter_status_full"
  enthalpy_present:
    name: "enthalpy_present"
  ewt_present:
    name: "ewt_present"
  options_present:
    name: "options_present"
  fireplace_present:
    name: "fireplace_present"
  kitchen_hood_present:
    name: "kitchen_hood_present"
  postheating_present:
    name: "postheating_present"
  postheating_pwm_mode_present:
    name: "postheating_pwm_mode_present"
  preheating_present:
    name: "preheating_present"
  bypass_factor:
    name: "bypass_factor"
  bypass_step:
    name: "bypass_step"
  bypass_correction:
    name: "bypass_correction"
  bypass_open_hours:
    name: "bypass_open_hours"
  preheating_hours:
    name: "preheating_hours"
  level0_hours:
    name: "level0_hours"
  level1_hours:
    name: "level1_hours"
  level2_hours:
    name: "level2_hours"
  level3_hours:
    name: "level3_hours"
  preheating_valve:
    name: "preheating_valve"
  frost_protection_active:
    name: "frost_protection_active"
  frost_protection_hours:
    name: "frost_protection_hours"
  frost_protection_minutes:
    name: "frost_protection_minutes"
  frost_protection_level:
    name: "frost_protection_level"
  filter_hours:
    name: "filter_hours"
  motor_current_bypass:
    name: "motor_current_bypass"
  motor_current_preheating:
    name: "motor_current_preheating"
  summer_mode:
    name: "summer_mode"
  p10_active:
    name: "p10_active"
  p11_active:
    name: "p11_active"
  p12_active:
    name: "p12_active"
  p13_active:
    name: "p13_active"
  p14_active:
    name: "p14_active"
  p15_active:
    name: "p15_active"
  p16_active:
    name: "p16_active"
  p17_active:
    name: "p17_active"
  p18_active:
    name: "p18_active"
  p19_active:
    name: "p19_active"
  p90_active:
    name: "p90_active"
  p91_active:
    name: "p91_active"
  p92_active:
    name: "p92_active"
  p93_active:
    name: "p93_active"
  p94_active:
    name: "p94_active"
  p95_active:
    name: "p95_active"
  p96_active:
    name: "p96_active"
  p97_active:
    name: "p97_active"
  bathroom_switch_on_delay_minutes:
    name: "bathroom_switch_on_delay_minutes"
  bathroom_switch_off_delay_minutes:
    name: "bathroom_switch_off_delay_minutes"
  l1_switch_off_delay_minutes:
    name: "l1_switch_off_delay_minutes"
  boost_ventilation_minutes:
    name: "boost_ventilation_minutes"
  filter_warning_weeks:
    name: "filter_warning_weeks"
  rf_high_time_short_minutes:
    name: "rf_high_time_short_minutes"
  rf_high_time_long_minutes:
    name: "rf_high_time_long_minutes"
  extractor_hood_switch_off_delay_minutes:
    name: "extractor_hood_switch_off_delay_minutes"
```

The sensor defined here is a full list of sensors - if you remove a sensor from the yaml definition it will not be monitored.

The climate entity displays return-air temperature (T3) by default. Set
`climate_temperature_source: supply_air` under `comfoair` to display supply-air
temperature (T2) instead. See [controls](doc/controls.md) for details.

The climate fan mode **Quiet** selects **Absent**. Fans can still run at their
configured absent percentages. The climate mode is always **Fan only**, because
there is no HVAC Off setting. If upgrading from v1.0.0 or earlier, replace
fan mode `off` with `quiet` and HVAC mode `off` with `fan_only` in automations
and dashboards. Sending `off` is not a supported way to select Absent.

Installer-size and fan-tuning controls are opt-in. Read
[controls and communication health](doc/controls.md) before enabling them.
The examples include `connected` and `response_age` diagnostics; gate automations
on serial communication status rather than ESP network availability alone.

The following **optional read-only diagnostics** (inspired by
[Juxi98/comfoair-unleashed](https://github.com/Juxi98/comfoair-unleashed), GPL-3.0)
are available without changing the existing polling schedule or sending any
control commands:

```yaml
# Under comfoair:
bootloader_version:
  name: Unit bootloader
firmware_version:
  name: Unit firmware
connector_board_version:
  name: Connector board revision
cc_ease_version:
  name: CC-Ease revision
cc_luxe_version:
  name: CC-Luxe revision
last_error:
  name: Last stored fault
second_last_error:
  name: Second-last stored fault
third_last_error:
  name: Third-last stored fault
```

Unit revisions come from the existing boot-time replies; short replies may
report only the numeric revision. The two panel revision fields are reported
by the connector board (not by an active panel query); absent or unknown values
are shown as `Unknown`. These values are last-received information, not an
online/installed-panel assertion.

The history entries (P71–P73) are the last three fault slots in a single unit
reply, not events stored by ESPHome. They use the existing periodic fault query
when at least one of `error_status`, `filter_status`, or `filter_status_full`
is configured. If none are configured, history-only entities are passive and
will remain unknown until a valid fault reply is otherwise observed (e.g. via
the existing proxy). `None` means no error in the fields reported by that
reply; older units may not report the optional EA or higher A fault bytes.
Use `connected` and `response_age` to assess the transport: diagnostic
snapshots retain their last valid observations. New diagnostic snapshots are
published after serial forwarding and the existing display-ACK quiet window.
Sustained continuous panel/ESP traffic or an unfinished panel frame may
postpone publication indefinitely; pending snapshots are coalesced to the
latest valid reply, not replayed as a history of ESPHome events.

### Experimental heat-recovery temperature ratios (not yet verified on hardware)

These two optional observations are present in the merged source but remain
**experimental**. They have been tested with synthetic UART fixtures; the
WHR 930 direct-UART test left both unconfigured. Do not enable them on
a live unit until the
[physical promotion gates](doc/integration-unleashed.md#experimental-temperature-ratios)
have been met for that model and connection. Existing configurations remain
unchanged when neither entity is configured.

```yaml
# Under comfoair, for the experimental fake-UART review:
heat_recovery_efficiency:
  name: Exhaust-side temperature ratio
supply_air_efficiency:
  name: Supply-side temperature ratio
```

Despite the retained fork entity keys, these are **temperature ratios, not
thermal efficiency**. They are percentages calculated from the
presence-confirmed outside (T1), supply (T2), return (T3), and exhaust (T4)
temperatures. The exhaust-side ratio is `(T3 - T4) / (T3 - T1)`; the
supply-side ratio is `(T2 - T1) / (T3 - T1)`. Reporting requires a heating
difference of at least 5 °C, both fans confirmed running, a confirmed closed
bypass, inactive frost protection and preheating, and valid temperatures.
Every input must be independently refreshed within 30 seconds, or your
shorter communication timeout. A valid reply triggers evaluation; otherwise
the loop rechecks expiry roughly every second, so time-based invalidation
can lag the threshold by about one second in a normally running loop
(longer if a user callback blocks it). Unrelated valid replies do not
refresh the required inputs. Missing/implausible inputs or ratios outside
0–100% give an unknown value rather than being clipped.

The ratios are not a measured energy balance, heat output or rated
efficiency. Airflows, sensor calibration, postheaters, and duct losses can
affect them. They are passive diagnostics, not inputs to automatic control.
They do not add polls: keep at least one existing fan speed or RPM entity
and one existing valve/preheater or bypass motor-current entity configured
for the required periodic fan and valve replies. The temperature and
frost-status queries are already periodic.

The experiments deliberately re-evaluate stale inputs during proxy traffic.
ESPHome publishes after serial receive/forwarding but `on_value` automations
are synchronous and may explicitly request a write. **Only with a configured
proxy** are such ordinary user-requested controls deferred through the existing
queue during numeric publication. A direct UART has no such queue; ordinary
callback writes retain their existing direct behavior. Do not attach control
automations to these sensors.

To avoid losing a proxy reply while a user callback blocks the receive loop,
enabling either experimental ratio can change effective timeout behavior:

- If the callback itself overruns the existing 250 ms display-ACK quiet
  window, the quiet window is renewed after the callback returns.
- If an in-flight unit read has exceeded 500 ms after such a callback,
  already-buffered serial input gets at most one read opportunity per
  transaction before releasing its owner. No extra grace is given when no
  bytes have arrived, and repeated callbacks do not renew that grace.
- The existing 5 s queued-control expiry remains in effect.

These are deliberately bounded, opt-in changes, not established physical
UART timing guarantees. In particular, real UART buffering under a slow
callback still needs measurement. Keep the stable draft and production
device configuration separate.

To expose the installer-size select explicitly:

```yaml
# Under comfoair:
size_select:
  name: Unit size
```

It is disabled by default in Home Assistant. Enable it only when the correct
unit size is known. Fan-percentage controls likewise start from device readings;
the formerly ignored `initial_value` option is no longer accepted.

> **Note:** `ventilation_level` is numeric: Auto = -1, Absent = 0, Low = 1, Medium = 2, High = 3. Earlier versions reported 0 for both Auto and Absent. If an automation compares `ventilation_level` with 0 to detect Auto, change it to -1.

For visualization:
Checkout https://github.com/wichers/lovelace-comfoair and follow the instructions.

## Digital input readback (optional, unreleased)

If your existing unit traffic includes `0x04` (digital inputs), you may expose
its raw input flags without adding any UART requests:

```yaml
comfoair:
  # Existing UART configuration ...
  l1_switch_input:
    name: L1 input
  bathroom_switch_input:
    name: Bathroom switch input
  external_filter_input:
    name: External filter input
```

The other optional keys are `l2_switch_input`, `kitchen_hood_switch_input`,
`heat_recovery_input` and `bathroom_switch_2_input` (Luxe-specific). These bits
show the **unit's last reported electrical input states**, not accessory
installation, actual ventilation level or whether a filter needs replacement.
Short pulses between messages can be missed; do not treat these as safety
interlocks or use them to infer an installed accessory.

The stable driver does **not** schedule `0x03`. These entities stay unknown if
another controller or the unit does not supply a valid `0x04` response during
normal traffic. This limits the feature to existing traffic on supported
panel/PC or unsolicited-response installations, not typical direct UART.
Observations expire after `communication_timeout` without a new `0x04`; a busy
proxy delays publication until the existing bus is safe. Other valid replies
cannot refresh these flags. No settings or controls are changed.

The [actual WHR 930 input response](https://community.home-assistant.io/t/18473/57)
records all inputs inactive; active combinations and proxy callback timing
are synthetic tests, not physical hardware verification. See the
[feature evidence gates](doc/integration-unleashed.md#passive-digital-inputs).

## CC Ease display (optional, unreleased)

If your unit already sends CC Ease display frames, you can expose its last observed
display in Home Assistant. Add either or both entries to your existing `comfoair:` block:

```yaml
  cc_ease_display:
    name: CC Ease display
  cc_ease_display_raw:
    name: CC Ease display bytes
```

For example, the captured payload `820EE666075B000000E0` is rendered as
`Sun 14:47, level 2, AUTO, fan, house, supply air, exhaust air`. The raw
sensor always reports 20 uppercase hex characters, including the blinking colon
bit, and is preferable for troubleshooting an unfamiliar display.

These sensors **only observe** valid ten-byte `0x003C` frames received from
the unit. They do not request a refresh, simulate a key press, or alter existing
polling/ACK behaviour. A unit that never sends the frame produces no reading.
Values are the last observation, not a connection-health or fan-control signal.
With a proxy, publication waits until forwarding completes, the panel ACK
window ends, and no transaction or partial frame remains. Continuous traffic
can postpone updates indefinitely; only the latest valid frame is published.
The interpretation uses [Juxi98's segment decoder](https://github.com/Juxi98/comfoair-unleashed/blob/c681600136d811dbb25ab12f34dffe9f07569f42/components/comfoair/frames.h)
and ChristianGue's [CA350 Lux evidence](https://github.com/wichers/esphome-comfoair/issues/113).
Unknown digit patterns show `?`. The physical proxy path and the meaning of all
symbols have not been independently verified on a CA350 Lux; see the
[hardware notes](doc/hardware.md#cc-ease-on-comfoair-350-lux-not-yet-verified).

## Home Assistant release notifications

[Set up an update indicator](doc/update-notifications.md) for new GitHub releases
of this component. It does not install firmware. The optional version sensor
requires v1.2.1 or later; earlier versions can use a manual helper without reflashing.

## ESPHome compatibility and development

The [CI workflow](.github/workflows/esphome.yml) tests configurations and builds
firmware on ESPHome **2026.10.0**, **2026.11.0** and **2026.12.1**. Each version
builds five fixtures: ESP32-S3 (ESP-IDF), ESP32 (ESP-IDF), ESP32 (Arduino),
ESP8266, and a minimal configuration. The native protocol harness runs on
**2026.12.1**. The separate weekly latest-stable check runs the configuration
suite and builds only the ESP32-S3 fixture, not the full matrix. The matrix
shows what CI tests; it does not set a minimum ESPHome version. These are
software checks, not tests of a physical ventilation unit.

The component requires a dedicated bidirectional UART at **9600 baud, 8 data
bits, no parity, 1 stop bit (8N1)**. ESPHome validates these settings before
compilation. Previously, incorrect settings only produced a runtime warning;
configurations with wrong settings or missing RX/TX pins now fail validation.

`size_select` is optional. Omit it when no installer-size control is wanted;
existing explicitly named or ID-only selects remain supported.

See [test instructions](tests/README.md), [contribution instructions](CONTRIBUTING.md),
[release process](doc/releases.md), [changelog](CHANGELOG.md), and
[maintenance priorities](doc/maintenance.md). No physical device is required
for the configuration and native protocol tests.

## Support my work
Thank you for thinking about supporting my work.

<a href="https://www.buymeacoffee.com/wichers"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-orange.png" alt="Buy Me a Coffee" height="48"></a>

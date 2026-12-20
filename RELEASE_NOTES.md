# v1.2.0

The climate display can use supply-air temperature, and the component handles
missing status, unknown bypass position and fan calibration readback more reliably.

## Changes and migration

- **Optional supply-air temperature.** Set `climate_temperature_source: supply_air`
  under `comfoair` to display T2 on the climate entity. T3 (return air) remains
  the default. The comfort setpoint is unchanged; if the selected reading is
  absent, the climate temperature is unknown rather than using the other sensor.
- **Status recovery.** Missing unit status is retried after startup or a serial
  reconnect while regular telemetry continues. Installer-size changes remain
  blocked until valid status is received.
- **Unknown bypass.** The unit's `0xFF` sentinel no longer shows as 255% and
  open. The percentage is unknown and the open/closed state is invalidated.
- **Fan calibration.** Writes keep untouched values from the latest confirmed
  settings. After a write is sent, wait for a fresh readback before another
  edit or Sync. Edits still waiting in the proxy queue can be combined.

Other than the component tag, no YAML change is needed when upgrading from
v1.1.0 unless you want T2.
The [changelog](https://github.com/wichers/esphome-comfoair/blob/v1.2.0/CHANGELOG.md)
and [controls guide](https://github.com/wichers/esphome-comfoair/blob/v1.2.0/doc/controls.md)
cover configuration and earlier migrations.

## Validation and limits

Release CI validates configurations and builds ESP32-S3 (ESP-IDF), ESP32
(ESP-IDF and Arduino), ESP8266 and a minimal fixture against ESPHome 2026.10.0,
2026.11.0 and 2026.12.1. The native regression suite targets 2026.12.1 and uses
fake UARTs and a deterministic clock to check framing, decoders, proxy timing
and control readback under address and undefined-behavior sanitizers.

The CC Ease investigation adds a test-only characterization of synthetic
replies and ACK timing; it does not change proxy reply matching. This release
has no new physical-device validation. Wall-controller operation, physical
serial-disconnect recovery, installer writes and long-term operation remain
unverified for v1.2.0. See the [hardware evidence and capture checklist](https://github.com/wichers/esphome-comfoair/blob/v1.2.0/doc/hardware.md).

Install from `ref: v1.2.0` with `refresh: never`. Rebuild using your own board,
UART pins and secrets. No universal firmware binary is provided.
